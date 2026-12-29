#include "mpris.h"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QWindow>

static QString s(const char *t) { return QString::fromUtf8(t); }
static const char *kTrack = "/app/komegura/track";

void MprisRoot::Raise()
{
    const auto windows = QGuiApplication::topLevelWindows();
    for (auto *w : windows)
        w->requestActivate();
}

void MprisRoot::Quit() { QCoreApplication::quit(); }

MprisPlayer::MprisPlayer(Playback *playback, QObject *parent) : QDBusAbstractAdaptor(parent), m_pb(playback)
{
    connect(playback, &Playback::changed, this, &MprisPlayer::announce);
    connect(playback, &Playback::seeked, this, [this](double p) { emit Seeked(qlonglong(p * 1e6)); });
    connect(playback, &Playback::playerChanged, this, [this] {
        if (auto *mpv = m_pb->player()) {
            connect(mpv, &MpvItem::pausedChanged, this, &MprisPlayer::announce);
            connect(mpv, &MpvItem::volumeChanged, this, &MprisPlayer::announce);
            connect(mpv, &MpvItem::speedChanged, this, &MprisPlayer::announce);
        }
    });
}

QString MprisPlayer::status() const
{
    if (!m_pb->active() || !m_pb->player())
        return s("Stopped");
    return m_pb->player()->paused() ? s("Paused") : s("Playing");
}

QVariantMap MprisPlayer::metadata() const
{
    if (!m_pb->active())
        return {};
    QVariantMap m{{s("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(s(kTrack)))},
                  {s("mpris:length"), qlonglong(m_pb->duration() * 1e6)},
                  {s("xesam:title"), m_pb->subtitle().isEmpty() ? m_pb->title() : m_pb->subtitle()}};
    if (!m_pb->subtitle().isEmpty())
        m.insert(s("xesam:artist"), QStringList{m_pb->title()});
    if (!m_pb->artwork().isEmpty())
        m.insert(s("mpris:artUrl"), m_pb->artwork());
    return m;
}

double MprisPlayer::rate() const { return m_pb->player() ? m_pb->player()->speed() : 1; }

void MprisPlayer::setRate(double v)
{
    if (!m_pb->player())
        return;
    // The interface defines a speed of 0 as pause.
    if (v == 0)
        Pause();
    else
        m_pb->player()->setSpeed(v);
}

double MprisPlayer::volume() const { return m_pb->player() ? m_pb->player()->volume() / 100 : 1; }

void MprisPlayer::setVolume(double v)
{
    if (m_pb->player())
        m_pb->player()->setVolume(v * 100);
}

void MprisPlayer::Play()
{
    if (m_pb->player() && m_pb->active())
        m_pb->player()->setPaused(false);
}

void MprisPlayer::Pause()
{
    if (m_pb->player() && m_pb->active())
        m_pb->player()->setPaused(true);
}

void MprisPlayer::SetPosition(const QDBusObjectPath &track, qlonglong position)
{
    if (track.path() == s(kTrack))
        m_pb->seekTo(position / 1e6);
}

void MprisPlayer::announce()
{
    const QVariantMap now{{s("PlaybackStatus"), status()}, {s("Metadata"), metadata()}, {s("Volume"), volume()}, {s("Rate"), rate()},
                          {s("CanGoNext"), canGoNext()}, {s("CanPlay"), active()}, {s("CanPause"), active()},
                          {s("CanSeek"), active()}};
    if (now == m_last)
        return;
    m_last = now;
    auto signal = QDBusMessage::createSignal(s("/org/mpris/MediaPlayer2"), s("org.freedesktop.DBus.Properties"), s("PropertiesChanged"));
    signal << s("org.mpris.MediaPlayer2.Player") << now << QStringList();
    QDBusConnection::sessionBus().send(signal);
}

IdleInhibitor::IdleInhibitor(Playback *playback, QObject *parent) : QObject(parent), m_pb(playback)
{
    connect(playback, &Playback::changed, this, &IdleInhibitor::update);
    connect(playback, &Playback::playerChanged, this, [this] {
        if (m_pb->player())
            connect(m_pb->player(), &MpvItem::pausedChanged, this, &IdleInhibitor::update);
    });
}

IdleInhibitor::~IdleInhibitor() { set(false); }

void IdleInhibitor::update()
{
    set(m_pb->active() && m_pb->error().isEmpty() && m_pb->player() && !m_pb->player()->paused());
}

void IdleInhibitor::set(bool on)
{
    if (on == m_wanted)
        return;
    m_wanted = on;
    const auto message = [](const char *method) {
        return QDBusMessage::createMethodCall(s("org.freedesktop.ScreenSaver"), s("/org/freedesktop/ScreenSaver"),
                                              s("org.freedesktop.ScreenSaver"), s(method));
    };
    const auto release = [message](uint cookie) {
        auto m = message("UnInhibit");
        m << cookie;
        QDBusConnection::sessionBus().send(m);
    };
    if (!on) {
        if (m_cookie)
            release(std::exchange(m_cookie, 0));
        return;
    }
    auto m = message("Inhibit");
    m << s("Komegura") << s("Playing video");
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, release, watcher] {
        const QDBusPendingReply<uint> reply = *watcher;
        watcher->deleteLater();
        if (!reply.isValid())
            return;
        // Playback may have stopped or restarted before the answer came.
        if (!m_wanted || m_cookie)
            release(reply.value());
        else
            m_cookie = reply.value();
    });
}
