#include "playback.h"
#include "mpvconfig.h"
#include <QDir>
#include <QEventLoop>
#include <QJsonArray>
#include <QSysInfo>
#include <QUrlQuery>
#include <QUuid>

namespace {
QString s(const char *text) { return QString::fromUtf8(text); }
QString uuid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString encoded(const QString &id) { return QString::fromLatin1(QUrl::toPercentEncoding(id)); }

QJsonArray list(std::initializer_list<const char *> items)
{
    QJsonArray a;
    for (const char *i : items)
        a.append(QString::fromLatin1(i));
    return a;
}

// Everything here is decoded by FFmpeg inside mpv, with hardware help when
// the machine has it.
const QJsonArray kVideo = list({"h264", "hevc", "av1", "vp9", "vp8", "mpeg2video", "mpeg4", "vc1", "msmpeg4v3", "theora"});
const QJsonArray kAudio = list({"aac", "ac3", "eac3", "dts", "truehd", "flac", "alac", "opus", "vorbis", "mp3", "mp2",
                                "pcm_s16le", "pcm_s24le", "pcm_bluray", "pcm_dvd", "wmav2", "wmapro"});
const QJsonArray kContainers = list({"mkv", "matroska", "webm", "mp4", "mov", "m4v", "ts", "mpegts", "m2ts", "avi",
                                     "wmv", "asf", "mpg", "mpeg", "ogm", "ogv", "flv"});
const QJsonArray kHlsContainers = list({"hls", "mpegts", "ts", "mp4", "fmp4"});
const QJsonArray kFeatures = list({"playback_plan_v3", "embedded_subtitles_v1", "subrip_sidecar_v1",
                                   "plan_source_duration_v1", "paused_timeout_v1", "multipart_item_timeline_v1"});
}

Playback::Playback(Api *api, QObject *parent) : QObject(parent), m_api(api)
{
    // The server drops a session that stays silent for 45 seconds.
    m_heartbeat.setInterval(10000);
    connect(&m_heartbeat, &QTimer::timeout, this, &Playback::report);
    m_soon.setSingleShot(true);
    m_soon.setInterval(400);
    connect(&m_soon, &QTimer::timeout, this, &Playback::report);
    connect(m_api, &Api::signedOut, this, [this] {
        if (m_active)
            leave({});
    });
}

void Playback::setPlayer(MpvItem *player)
{
    if (m_mpv == player)
        return;
    if (m_mpv)
        m_mpv->disconnect(this);
    m_mpv = player;
    if (player) {
        connect(player, &MpvItem::positionChanged, this, [this] {
            emit positionChanged();
            updateMarker();
        });
        connect(player, &MpvItem::durationChanged, this, &Playback::positionChanged);
        connect(player, &MpvItem::pausedChanged, this, [this] { m_soon.start(); });
        connect(player, &MpvItem::finished, this, &Playback::onFinished);
        connect(player, &MpvItem::failed, this, [this](const QString &why) {
            qWarning("mpv could not play the stream: %s", qPrintable(why));
            recover(s("decoder_error"));
        });
        connect(player, &MpvItem::fileLoaded, this, [this] {
            m_loading = false;
            applyTracks();
            emit changed();
            m_soon.start();
        });
    }
    emit playerChanged();
}

double Playback::duration() const
{
    if (m_sourceDuration > 0)
        return m_sourceDuration;
    return m_mpv ? m_mpv->duration() + m_offset : 0;
}

void Playback::reset()
{
    ++m_generation;
    m_heartbeat.stop();
    m_soon.stop();
    m_session.clear();
    m_attempt.clear();
    m_triedKeys.clear();
    m_failures = m_restarts = 0;
    m_sequence = 0;
    m_offset = m_sourceDuration = 0;
    m_pendingSeek = -1;
    m_replanning = m_finishing = false;
    m_error.clear();
    m_notice.clear();
    m_plan = m_watch = m_version = m_next = {};
    m_audio.clear();
    m_subs.clear();
    m_qualities.clear();
    m_audioIndex = m_subIndex = -1;
    m_marker.clear();
    emit markerChanged();
}

void Playback::play(const QString &contentId, bool fromStart, const QString &fileId)
{
    closeSession(false);
    if (m_mpv) {
        m_mpv->unload();
        // Delays make up for one file's faults. The speed carries on to the
        // next episode.
        m_mpv->resetDelays();
    }
    reset();
    m_active = m_loading = true;
    m_contentId = contentId;
    m_title.clear();
    m_subtitle.clear();
    m_artwork.clear();
    emit changed();

    const auto generation = m_generation;
    m_api->request("GET", s("/playback/capabilities"), {}, [=, this](const Api::Result &caps) {
        if (generation != m_generation)
            return;
        const auto c = caps.data.toObject();
        if (!caps.ok)
            return fail(caps.message);
        if (!c.value(s("allowed")).toBool() || !c.value(s("protocol_versions")).toArray().contains(3))
            return fail(tr("This server doesn't offer playback that Komegura understands."));
        m_installation = c.value(s("installation_id")).toString();
        QString path = s("/watch/") + encoded(contentId);
        if (!fileId.isEmpty())
            path += s("?file_id=") + encoded(fileId);
        m_api->request("GET", path, {}, [=, this](const Api::Result &w) {
            if (generation != m_generation)
                return;
            if (!w.ok)
                return fail(w.message);
            const auto watch = w.data.toObject();
            begin(watch, fileId);
            if (!m_error.isEmpty())
                return;
            // The saved position is named, because the server only fills it in
            // for titles that aren't marked as watched, and starts a rewatch over.
            const double saved = watch.value(s("user_data")).toObject().value(s("position_seconds")).toDouble();
            start(fromStart ? std::optional<double>(0) : saved > 0 ? std::optional<double>(saved) : std::nullopt);
        });
    });
}

void Playback::begin(const QJsonObject &watch, const QString &fileId)
{
    m_watch = watch;
    const auto versions = watch.value(s("versions")).toArray();
    if (versions.isEmpty())
        return fail(tr("There is no file to play for this title."));

    // Prefer the version asked for, then the one watched last.
    const QString last = watch.value(s("user_data")).toObject().value(s("last_file_id")).toString();
    m_version = versions.first().toObject();
    for (const QString &wanted : {last, fileId}) {
        for (const auto &v : versions) {
            if (!wanted.isEmpty() && v.toObject().value(s("file_id")).toString() == wanted)
                m_version = v.toObject();
        }
    }
    m_fileId = m_version.value(s("file_id")).toString();

    // Track choices carry over to the next episode, not to another title.
    const QString series = watch.value(s("series_id")).toString();
    if (series != m_seriesId || series.isEmpty()) {
        m_wantedSubLanguage.reset();
        m_wantedAudioLanguage.clear();
    }
    m_seriesId = series;
    m_season = watch.value(s("season_number")).toInt();
    m_episode = watch.value(s("episode_number")).toInt();
    const QString name = watch.value(s("title")).toString();
    if (series.isEmpty()) {
        m_title = name;
    } else {
        m_title = watch.value(s("series_title")).toString();
        m_subtitle = s("S%1 E%2  %3").arg(m_season).arg(m_episode).arg(name);
        findNext();
    }
    m_artwork = m_api->resolve(watch.value(s("poster_url")).toString()).toString();

    int i = 0;
    for (const auto &t : m_version.value(s("audio_tracks")).toArray()) {
        const auto o = t.toObject();
        QStringList bits;
        for (const char *key : {"embedded_title", "layout"}) {
            const QString v = o.value(s(key)).toString();
            if (!v.isEmpty())
                bits << v;
        }
        bits.insert(bits.size(), o.value(s("codec")).toString().toUpper());
        m_audio << QVariantMap{{s("index"), i++}, {s("language"), o.value(s("language")).toString()},
                               {s("detail"), bits.join(s(" · "))}};
    }
    emit changed();
}

QJsonObject Playback::capabilities() const
{
    // HDR10 and HLG are tone-mapped to the display by mpv, and Dolby Vision
    // profile 8 plays from its HDR10 base layer. Profile 5 has no such layer,
    // so it is left out and the server converts it.
    const QJsonObject hdr{{s("hdr10"), true}, {s("hdr10_plus"), true}, {s("hlg"), true},
                          {s("dolby_vision_profiles"), QJsonArray{8}}};
    return {{s("video_evidence"), s("declared")}, {s("audio_evidence"), s("declared")},
            {s("codecs_video"), kVideo}, {s("codecs_video_hardware"), kVideo}, {s("codecs_audio"), kAudio},
            {s("containers"), kContainers}, {s("max_resolution"), s("2160p")}, {s("hdr"), true}, {s("hdr_details"), hdr}};
}

QJsonObject Playback::context() const
{
    const QJsonObject subtitles{{s("embedded_text"), true}, {s("sidecar_text"), true}, {s("ass_styling"), true},
                                {s("embedded_bitmap"), true}, {s("sidecar_bitmap"), true}, {s("font_attachments"), true}};
    const auto hdr = capabilities().value(s("hdr_details"));
    const auto delivery = [&](const QJsonArray &containers, const QJsonArray &video, const QJsonArray &audio) {
        return QJsonObject{{s("enabled"), true}, {s("supported_on_device"), true}, {s("containers"), containers},
                           {s("video_codecs"), video}, {s("audio_decode_codecs"), audio},
                           {s("audio_passthrough_codecs"), QJsonArray{}}, {s("subtitles"), subtitles},
                           {s("hdr_details"), hdr}, {s("features"), QJsonArray{}}, {s("auth_header_refresh"), false},
                           {s("validated_claims"), QJsonArray{}}, {s("transformations"), QJsonArray{}}};
    };
    return {{s("protocol_version"), 3}, {s("form_factor"), s("desktop")}, {s("app_version"), s(APP_VERSION)},
            {s("device"), QJsonObject{{s("platform"), s("linux")}, {s("os_version"), QSysInfo::kernelVersion()}}},
            {s("output"), QJsonObject{{s("hdr_details"), hdr}}},
            {s("deliveries"), QJsonObject{
                {s("original_http"), delivery(kContainers, kVideo, kAudio)},
                {s("hls"), delivery(kHlsContainers, list({"h264", "hevc", "av1"}), list({"aac", "ac3", "eac3", "flac", "mp3", "opus"}))}}}};
}

void Playback::start(std::optional<double> position)
{
    m_attempt = uuid();
    m_triedKeys.clear();
    m_failures = 0;
    m_sequence = 0;
    m_session.clear();
    QJsonObject body{{s("installation_id"), m_installation}, {s("protocol_version"), 3}, {s("client_features"), kFeatures},
                     {s("file_id"), m_fileId}, {s("profile_id"), m_api->profileId()},
                     {s("playback_attempt_id"), m_attempt}, {s("quality_preference"), m_quality},
                     {s("subtitle_fidelity_preference"), s("preserve")},
                     {s("client_capabilities"), capabilities()}, {s("client_playback_context"), context()}};
    // Leaving the audio track out asks the server for the profile's language.
    if (position)
        body.insert(s("start_position"), *position);
    if (!m_wantedAudioLanguage.isEmpty()) {
        for (const auto &t : std::as_const(m_audio)) {
            if (t.toMap().value(s("language")).toString() == m_wantedAudioLanguage) {
                body.insert(s("audio_track_index"), t.toMap().value(s("index")).toInt());
                break;
            }
        }
    }
    const auto generation = m_generation;
    m_api->request("POST", s("/playback/start"), body, [=, this](const Api::Result &r) {
        if (generation != m_generation) {
            // The viewer moved on while the server was answering; free the
            // stream that was just reserved.
            const QString orphan = r.data.toObject().value(s("session_id")).toString();
            if (!orphan.isEmpty())
                m_api->request("DELETE", s("/playback/") + encoded(orphan),
                               {{s("installation_id"), m_installation}, {s("stop_id"), uuid()}}, [](const Api::Result &) {});
            return;
        }
        if (!r.ok)
            return fail(r.message);
        handleDecision(r.data.toObject());
    });
}

void Playback::handleDecision(const QJsonObject &d)
{
    m_replanning = false;
    if (d.value(s("outcome")).toString() != s("playable")) {
        const auto terminal = d.value(s("terminal")).toObject();
        const QString message = terminal.value(s("message")).toString();
        return fail(message.isEmpty() ? tr("The server can't play this title here.") : message);
    }
    m_session = d.value(s("session_id")).toString();
    m_plan = d.value(s("playback_plan")).toObject();
    m_triedKeys << m_plan.value(s("plan_attempt_key")).toString();
    const auto timeline = m_plan.value(s("timeline")).toObject();
    m_offset = timeline.value(s("timeline_offset_seconds")).toDouble();
    m_sourceDuration = m_plan.value(s("source")).toObject().value(s("duration_seconds")).toDouble();

    const auto selected = m_plan.value(s("selected_tracks")).toObject();
    m_audioIndex = selected.value(s("audio")).toObject().value(s("index")).toInt(-1);

    m_subs.clear();
    for (const auto &t : m_plan.value(s("subtitle")).toObject().value(s("inventory")).toArray()) {
        auto o = t.toObject().toVariantMap();
        o.insert(s("detail"), QStringList{o.value(s("label")).toString(), o.value(s("codec")).toString().toUpper()}.join(s(" · ")));
        m_subs << o;
    }
    m_qualities = {QVariantMap{{s("label"), s("original")}, {s("display_name"), tr("Original")}}};
    for (const auto &q : m_plan.value(s("available_qualities")).toArray()) {
        if (!q.toObject().value(s("preserves_source")).toBool())
            m_qualities << q.toObject().toVariantMap();
    }

    const QUrl stream = m_api->resolve(m_plan.value(s("stream")).toObject().value(s("url")).toString());
    if (stream.isEmpty())
        return fail(tr("The server sent a link that Komegura won't open."));
    m_loading = true;
    emit changed();
    m_mpv->load(stream.toString(QUrl::FullyEncoded),
                timeline.value(s("player_start_seconds")).toDouble(), m_mpv->paused() && m_failures + m_restarts > 0);
    m_heartbeat.start();
}

int Playback::trackByStreamIndex(const QString &type, int streamIndex) const
{
    const int count = m_mpv->property("track-list/count").toInt();
    for (int i = 0; i < count; ++i) {
        const QByteArray base = "track-list/" + QByteArray::number(i) + '/';
        if (m_mpv->property((base + "type").constData()).toString() == type
            && m_mpv->property((base + "external").constData()).toString() != s("yes")
            && m_mpv->property((base + "ff-index").constData()).toInt() == streamIndex)
            return m_mpv->property((base + "id").constData()).toInt();
    }
    return -1;
}

int Playback::trackByOrder(const QString &type, int order) const
{
    const int count = m_mpv->property("track-list/count").toInt();
    for (int i = 0; i < count; ++i) {
        const QByteArray base = "track-list/" + QByteArray::number(i) + '/';
        if (m_mpv->property((base + "type").constData()).toString() == type && order-- == 0)
            return m_mpv->property((base + "id").constData()).toInt();
    }
    return -1;
}

void Playback::applyTracks()
{
    // The original file holds every audio track; a converted stream holds
    // just the one the server put in it.
    if (delivery() == s("original_http") && m_audioIndex >= 0) {
        const int id = trackByOrder(s("audio"), m_audioIndex);
        if (id > 0)
            m_mpv->set("aid", id);
    }
    showSubtitle(m_subIndex >= 0 && m_subIndex < m_subs.size() ? m_subIndex : automaticSubtitle());
}

int Playback::automaticSubtitle() const
{
    const auto find = [this](const QString &language, bool forced) {
        for (int i = 0; i < m_subs.size(); ++i) {
            const auto t = m_subs.at(i).toMap();
            if (t.value(s("forced")).toBool() == forced
                && (language.isEmpty() || t.value(s("language")).toString() == language))
                return i;
        }
        return -1;
    };
    if (m_wantedSubLanguage)
        return m_wantedSubLanguage->isEmpty() ? -1 : find(*m_wantedSubLanguage, false);

    const QString mode = m_watch.value(s("effective_subtitle_mode")).toString();
    const QString language = m_watch.value(s("effective_subtitle_language")).toString();
    const QString spoken = m_audioIndex >= 0 && m_audioIndex < m_audio.size()
        ? m_audio.at(m_audioIndex).toMap().value(s("language")).toString() : QString();
    if (mode == s("always"))
        return find(language, false);
    if (mode == s("auto") && !language.isEmpty() && !spoken.isEmpty() && spoken != language)
        return find(language, false);
    if (m_watch.value(s("effective_show_forced_subtitles")).toBool() && !spoken.isEmpty())
        return find(spoken, true);
    return -1;
}

void Playback::showSubtitle(int index)
{
    m_subIndex = index;
    if (index < 0) {
        m_mpv->set("sid", s("no"));
        return;
    }
    const auto track = m_subs.at(index).toMap();
    if (delivery() == s("original_http") && track.value(s("source")).toString() == s("embedded")) {
        const int id = trackByStreamIndex(s("sub"), track.value(s("stream_index"), -1).toInt());
        if (id > 0) {
            m_mpv->set("sid", id);
            return;
        }
    }
    if (track.value(s("delivery")).toString() == s("burn_in_only")) {
        const auto shown = m_plan.value(s("selected_tracks")).toObject().value(s("subtitle")).toObject();
        if (shown.value(s("id")).toString() != track.value(s("track_id")).toString())
            replan(s("track_change"));
        return;
    }
    QUrl url = m_api->resolve(track.value(s("url")).toString());
    if (url.isEmpty())
        return;
    // The stream's signed reference also opens its subtitles, so mpv never
    // has to be given the account's own token. Never add it to another host.
    if (m_api->isOwn(url)) {
        const QUrl stream(m_api->resolve(m_plan.value(s("stream")).toObject().value(s("url")).toString()));
        QString st = QUrlQuery(stream).queryItemValue(s("st"));
        if (st.isEmpty())
            st = stream.path().section(s("/st/"), 1, 1).section(u'/', 0, 0);
        QUrlQuery q(url);
        if (!st.isEmpty() && !q.hasQueryItem(s("st"))) {
            q.addQueryItem(s("st"), st);
            url.setQuery(q);
        }
    }
    m_mpv->command({s("sub-add"), url.toString(QUrl::FullyEncoded), s("select")});
}

void Playback::replan(const QString &operation, const QJsonObject &extra)
{
    if (m_session.isEmpty() || m_replanning)
        return;
    m_replanning = m_loading = true;
    emit changed();
    QJsonObject tracks;
    if (m_audioIndex >= 0)
        tracks.insert(s("audio"), QJsonObject{{s("id"), s("file:%1:audio:%2").arg(m_plan.value(s("effective_media_file_id")).toVariant().toString()).arg(m_audioIndex)},
                                              {s("index"), m_audioIndex}});
    if (m_subIndex >= 0 && m_subIndex < m_subs.size()) {
        const auto t = m_subs.at(m_subIndex).toMap();
        tracks.insert(s("subtitle"), QJsonObject{{s("id"), t.value(s("track_id")).toString()},
                                                 {s("index"), t.value(s("combined_index")).toInt()}});
    }
    QJsonObject body{{s("installation_id"), m_installation}, {s("protocol_version"), 3}, {s("client_features"), kFeatures},
                     {s("operation"), operation}, {s("playback_attempt_id"), m_attempt}, {s("replan_request_id"), uuid()},
                     {s("failed_plan_id"), m_plan.value(s("plan_id")).toString()},
                     {s("plan_attempt_id"), uuid()}, {s("plan_attempt_key"), m_plan.value(s("plan_attempt_key")).toString()},
                     {s("attempted_plan_keys"), QJsonArray::fromStringList(m_triedKeys.mid(qMax(0, m_triedKeys.size() - 16)))},
                     {s("attempt_count"), qBound(1, m_failures, 8)}, {s("quality_preference"), m_quality},
                     {s("position_seconds"), m_pendingSeek >= 0 ? m_pendingSeek : position()},
                     {s("selected_tracks"), tracks},
                     {s("client_capabilities"), capabilities()}, {s("client_playback_context"), context()}};
    for (auto it = extra.begin(); it != extra.end(); ++it)
        body.insert(it.key(), it.value());
    m_pendingSeek = -1;
    const auto generation = m_generation;
    m_api->request("POST", s("/playback/%1/replan").arg(encoded(m_session)), body, [=, this](const Api::Result &r) {
        if (generation != m_generation)
            return;
        m_replanning = false;
        if (r.status == 404 && m_restarts++ < 2) // the session is gone, the viewer isn't
            return start(position());
        if (r.status == 410)
            return leave(tr("The server ended this playback."));
        if (!r.ok)
            return fail(r.message);
        handleDecision(r.data.toObject());
    });
}

void Playback::recover(const QString &classification)
{
    if (!m_active || m_finishing || m_replanning)
        return;
    if (m_session.isEmpty() || ++m_failures > 4)
        return fail(tr("This title couldn't be played."));
    replan(s("failure_recovery"), {{s("failure"), QJsonObject{{s("classification"), classification}}}});
}

void Playback::onFinished()
{
    if (!m_active || m_replanning)
        return;
    // A dropped connection can look like the end of the file.
    if (duration() > 0 && position() < duration() - qMax(30.0, duration() * 0.02))
        return recover(s("network_degraded"));
    m_finishing = true;
    if (!m_next.isEmpty())
        playNext();
    else
        stop();
}

void Playback::report()
{
    if (m_session.isEmpty() || m_loading || !m_mpv)
        return;
    const auto generation = m_generation;
    m_api->request("POST", s("/playback/%1/progress").arg(encoded(m_session)),
                   {{s("installation_id"), m_installation}, {s("sequence"), ++m_sequence},
                    {s("position"), position()}, {s("is_paused"), m_mpv->paused()}},
                   [=, this](const Api::Result &r) {
        if (generation != m_generation || r.ok || m_replanning || m_loading)
            return;
        if (r.status == 410) {
            leave(r.type == s("playback_session_paused_timeout") ? tr("Playback ended because it was paused for a long time.")
                                                                 : tr("The server ended this playback."));
        } else if (r.status == 404 || (r.status == 409 && r.type == s("installation_changed"))) {
            // The server forgot the session, for example after a restart.
            if (m_restarts++ < 2)
                start(position());
            else
                fail(tr("The server lost track of this playback."));
        }
        // Anything else is a passing fault; the next report tries again.
    });
}

void Playback::closeSession(bool wait)
{
    if (m_session.isEmpty())
        return;
    QJsonObject body{{s("installation_id"), m_installation}, {s("stop_id"), uuid()}};
    // Without a loaded file there is no real position to save.
    if (!m_loading) {
        body.insert(s("sequence"), ++m_sequence);
        body.insert(s("position"), m_finishing && m_sourceDuration > 0 ? m_sourceDuration : position());
        body.insert(s("is_paused"), m_mpv && m_mpv->paused());
    }
    const QString path = s("/playback/") + encoded(m_session);
    m_session.clear();
    if (!wait) {
        m_api->request("DELETE", path, body, [](const Api::Result &) {});
        return;
    }
    QEventLoop loop;
    bool done = false;
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    m_api->request("DELETE", path, body, [&, guard = QPointer<QEventLoop>(&loop)](const Api::Result &) {
        if (guard) {
            done = true;
            guard->quit();
        }
    });
    if (!done)
        loop.exec();
}

void Playback::stop() { leave({}); }

void Playback::leave(const QString &notice)
{
    if (!m_active)
        return;
    closeSession(false);
    if (m_mpv) {
        m_mpv->unload();
        m_mpv->resetSpeed();
    }
    reset();
    m_active = m_loading = false;
    m_notice = notice;
    emit changed();
    emit ended();
}

void Playback::fail(const QString &message)
{
    closeSession(false);
    if (m_mpv)
        m_mpv->unload();
    m_heartbeat.stop();
    m_loading = false;
    m_replanning = false;
    m_error = message;
    emit changed();
}

void Playback::shutdown()
{
    closeSession(true);
}

void Playback::togglePause()
{
    if (m_mpv && m_active)
        m_mpv->setPaused(!m_mpv->paused());
}

void Playback::seekBy(double seconds) { seekTo(position() + seconds); }

void Playback::seekTo(double target)
{
    if (!m_active || m_session.isEmpty() || !m_mpv)
        return;
    target = qBound(0.0, target, qMax(0.0, duration() - 1));
    const auto timeline = m_plan.value(s("timeline")).toObject();
    if (!timeline.value(s("can_seek_anywhere")).toBool(true)) {
        // This stream only covers part of the title. Outside that part the
        // server has to start a new one.
        const double from = timeline.value(s("seek_window_start_seconds")).toDouble();
        const double to = qMax(timeline.value(s("seek_window_end_seconds")).toDouble(), m_mpv->cached() + m_offset);
        if (target < from || target > to) {
            m_pendingSeek = target;
            replan(s("seek_reanchor"));
            return;
        }
    }
    m_mpv->seekTo(target - m_offset);
    emit seeked(target);
    m_soon.start();
}

void Playback::selectAudio(int index)
{
    if (index < 0 || index >= m_audio.size() || index == m_audioIndex || m_loading)
        return;
    m_audioIndex = index;
    m_wantedAudioLanguage = m_audio.at(index).toMap().value(s("language")).toString();
    if (delivery() == s("original_http"))
        m_mpv->set("aid", trackByOrder(s("audio"), index));
    else
        replan(s("track_change"));
    emit changed();
}

void Playback::selectSubtitle(int index)
{
    if (index >= m_subs.size() || m_loading)
        return;
    const bool wasBurnedIn = m_plan.value(s("subtitle")).toObject().value(s("mode")).toString() == s("burn_in");
    m_wantedSubLanguage = index < 0 ? QString() : m_subs.at(index).toMap().value(s("language")).toString();
    showSubtitle(index);
    if (wasBurnedIn)
        replan(s("track_change"));
    emit changed();
}

void Playback::selectQuality(const QString &label)
{
    if (label == m_quality || m_loading)
        return;
    m_quality = label;
    replan(s("quality_change"));
}

void Playback::updateMarker()
{
    QString found;
    double end = 0;
    const double now = position();
    for (const auto &m : m_version.value(s("marker_segments")).toArray()) {
        const auto o = m.toObject();
        if (now >= o.value(s("start_seconds")).toDouble() && now < o.value(s("end_seconds")).toDouble() - 1) {
            found = o.value(s("kind")).toString();
            end = o.value(s("end_seconds")).toDouble();
        }
    }
    m_markerEnd = end;
    if (found != m_marker) {
        m_marker = found;
        emit markerChanged();
    }
}

void Playback::skipMarker()
{
    if (m_marker.isEmpty())
        return;
    if (m_marker == s("credits") && !m_next.isEmpty() && m_markerEnd > duration() - 5)
        playNext();
    else
        seekTo(m_markerEnd);
}

void Playback::findNext()
{
    const auto generation = m_generation;
    const QString base = s("/catalog/series/%1/seasons").arg(encoded(m_seriesId));
    const auto pick = [this](const QJsonValue &data, int after) {
        for (const auto &e : data.toObject().value(s("items")).toArray()) {
            const auto o = e.toObject();
            // One file can hold several episodes; those are already seen.
            if (o.value(s("episode_number")).toInt() > after && !o.value(s("files")).toArray().isEmpty()) {
                m_next = o;
                emit changed();
                return true;
            }
        }
        return false;
    };
    const int after = qMax(m_episode, m_version.value(s("multi_episode_end")).toInt());
    m_api->request("GET", s("%1/%2/episodes").arg(base).arg(m_season), {}, [=, this](const Api::Result &r) {
        if (generation != m_generation || !r.ok || pick(r.data, after) || m_season == 0)
            return;
        m_api->request("GET", base, {}, [=, this](const Api::Result &seasons) {
            if (generation != m_generation || !seasons.ok)
                return;
            int next = 0;
            for (const auto &v : seasons.data.toObject().value(s("items")).toArray()) {
                const int n = v.toObject().value(s("season_number")).toInt();
                if (n > m_season && (next == 0 || n < next))
                    next = n;
            }
            if (next > 0)
                m_api->request("GET", s("%1/%2/episodes").arg(base).arg(next), {}, [=, this](const Api::Result &r2) {
                    if (generation == m_generation && r2.ok)
                        pick(r2.data, 0);
                });
        });
    });
}

void Playback::playNext()
{
    const QString id = m_next.value(s("content_id")).toString();
    if (!id.isEmpty())
        play(id);
}

QString Playback::mpvSettings() const
{
    QString path = MpvConfig::find().path;
    const QString home = QDir::homePath() + s("/");
    return path.startsWith(home) ? s("~/") + path.mid(home.size()) : path;
}
