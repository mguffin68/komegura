#pragma once
#include "api.h"
#include "mpvitem.h"
#include <QElapsedTimer>
#include <QPointer>
#include <QVariantList>
#include <optional>

// Runs one viewing at a time: asks the server for a plan, feeds it to mpv,
// reports progress, recovers from failures and moves on to the next episode.
// Positions are always seconds from the start of the original file.
class Playback : public QObject
{
    Q_OBJECT
    Q_PROPERTY(MpvItem *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString notice READ notice NOTIFY changed)
    Q_PROPERTY(QString contentId READ contentId NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed)
    Q_PROPERTY(QString artwork READ artwork NOTIFY changed)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY positionChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY changed)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY changed)
    Q_PROPERTY(QVariantList qualities READ qualities NOTIFY changed)
    Q_PROPERTY(int audioIndex READ audioIndex NOTIFY changed)
    Q_PROPERTY(int subtitleIndex READ subtitleIndex NOTIFY changed)
    Q_PROPERTY(QString quality READ quality NOTIFY changed)
    Q_PROPERTY(QString delivery READ delivery NOTIFY changed)
    Q_PROPERTY(QString marker READ marker NOTIFY markerChanged)
    Q_PROPERTY(QString nextTitle READ nextTitle NOTIFY changed)
public:
    explicit Playback(Api *api, QObject *parent = nullptr);

    MpvItem *player() const { return m_mpv; }
    void setPlayer(MpvItem *player);
    bool active() const { return m_active; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    QString notice() const { return m_notice; }
    QString contentId() const { return m_contentId; }
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }
    QString artwork() const { return m_artwork; }
    double position() const { return m_mpv ? m_mpv->position() + m_offset : 0; }
    double duration() const;
    QVariantList audioTracks() const { return m_audio; }
    QVariantList subtitleTracks() const { return m_subs; }
    QVariantList qualities() const { return m_qualities; }
    int audioIndex() const { return m_audioIndex; }
    int subtitleIndex() const { return m_subIndex; }
    QString quality() const { return m_quality; }
    QString delivery() const { return m_plan.value(QLatin1String("delivery")).toString(); }
    QString marker() const { return m_marker; }
    QString nextTitle() const { return m_next.value(QLatin1String("title")).toString(); }

    // Starts at the saved position unless fromStart is set.
    Q_INVOKABLE void play(const QString &contentId, bool fromStart = false, const QString &fileId = {});
    Q_INVOKABLE void stop();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seekBy(double seconds);
    Q_INVOKABLE void seekTo(double seconds);
    Q_INVOKABLE void selectAudio(int index);
    Q_INVOKABLE void selectSubtitle(int index); // -1 turns subtitles off
    Q_INVOKABLE void selectQuality(const QString &label);
    Q_INVOKABLE void skipMarker();
    Q_INVOKABLE void playNext();
    Q_INVOKABLE QString mpvSettings() const; // the file in use, empty when there is none
    // Ends the session before the app exits; waits briefly for the server.
    void shutdown();

signals:
    void playerChanged();
    void changed();
    void positionChanged();
    void markerChanged();
    void seeked(double position);
    void ended(); // the viewer should be returned to the previous page

private:
    void begin(const QJsonObject &watch, const QString &fileId);
    void start(std::optional<double> position);
    void replan(const QString &operation, const QJsonObject &extra = {});
    void handleDecision(const QJsonObject &decision);
    void applyTracks();
    void showSubtitle(int index);
    int automaticSubtitle() const;
    void recover(const QString &classification);
    void onFinished();
    void report();
    void closeSession(bool wait);
    void fail(const QString &message);
    void leave(const QString &notice);
    void updateMarker();
    void findNext();
    void reset();
    QJsonObject capabilities() const;
    QJsonObject context() const;
    int trackByStreamIndex(const QString &type, int streamIndex) const;
    int trackByOrder(const QString &type, int order) const;

    Api *m_api;
    QPointer<MpvItem> m_mpv;
    QTimer m_heartbeat, m_soon;
    quint64 m_generation = 0; // invalidates replies meant for an earlier title
    bool m_active = false, m_loading = false, m_finishing = false, m_replanning = false;
    QString m_error, m_notice, m_contentId, m_title, m_subtitle, m_artwork, m_seriesId;
    int m_season = 0, m_episode = 0;
    QJsonObject m_watch, m_version, m_plan;
    QJsonObject m_next;
    QString m_installation, m_session, m_attempt, m_fileId, m_quality = QStringLiteral("original");
    QStringList m_triedKeys;
    int m_failures = 0, m_restarts = 0;
    qint64 m_sequence = 0;
    double m_offset = 0, m_sourceDuration = 0;
    double m_pendingSeek = -1;
    QVariantList m_audio, m_subs, m_qualities;
    int m_audioIndex = -1, m_subIndex = -1;
    std::optional<QString> m_wantedSubLanguage; // kept from one episode to the next; "" means off
    QString m_wantedAudioLanguage;
    QString m_marker;
    double m_markerEnd = 0;
};
