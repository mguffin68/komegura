#pragma once
#include <QQuickFramebufferObject>
#include <QVariant>
#include <functional>
#include <mpv/client.h>
#include <mpv/render_gl.h>

// A video surface drawn by mpv inside the Qt Quick scene.
class MpvItem : public QQuickFramebufferObject
{
    Q_OBJECT
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double cached READ cached NOTIFY cachedChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(QString hwdec READ hwdec NOTIFY hwdecChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    // Seconds; positive means later.
    Q_PROPERTY(double subtitleDelay READ subtitleDelay WRITE setSubtitleDelay NOTIFY delaysChanged)
    Q_PROPERTY(double audioDelay READ audioDelay WRITE setAudioDelay NOTIFY delaysChanged)
    Q_PROPERTY(double subtitleHeight READ subtitleHeight WRITE setSubtitleHeight)
public:
    explicit MpvItem(QQuickItem *parent = nullptr);
    ~MpvItem() override;
    Renderer *createRenderer() const override;

    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double cached() const { return m_cached; }
    bool paused() const { return m_paused; }
    bool buffering() const { return m_buffering; }
    bool muted() const { return m_muted; }
    double volume() const { return m_volume; }
    QString hwdec() const { return m_hwdec; }
    void setPaused(bool v);
    double subtitleHeight() const { return m_subtitleHeight; }
    void setSubtitleHeight(double percent); // 100 is the usual place, less is higher
    void setMuted(bool v);
    void setVolume(double v);
    double speed() const { return m_speed; }
    double subtitleDelay() const { return m_subtitleDelay; }
    double audioDelay() const { return m_audioDelay; }
    void setSpeed(double v);
    void setSubtitleDelay(double seconds);
    void setAudioDelay(double seconds);
    // Back to what the person's mpv settings say, or to normal.
    Q_INVOKABLE void resetSpeed() { setSpeed(m_usualSpeed); }
    void resetDelays();

    void load(const QString &url, double start, bool paused);
    void unload();
    Q_INVOKABLE void seekTo(double seconds);
    QVariant property(const char *name) const;
    void set(const char *name, const QVariant &value);
    int command(const QStringList &args);
    mpv_handle *handle() const { return m_mpv; }

signals:
    void positionChanged();
    void durationChanged();
    void cachedChanged();
    void pausedChanged();
    void bufferingChanged();
    void mutedChanged();
    void volumeChanged();
    void hwdecChanged();
    void speedChanged();
    void delaysChanged();
    void fileLoaded();
    void finished();
    void failed(const QString &message);
    void frameWanted();
    void rendererReady();

private:
    void drain();
    void handleProperty(const mpv_event_property *p);
    mpv_handle *m_mpv = nullptr;
    double m_position = 0, m_duration = 0, m_cached = 0, m_volume = 100;
    double m_subtitleHeight = 100;
    double m_speed = 1, m_subtitleDelay = 0, m_audioDelay = 0;
    double m_usualSpeed = 1, m_usualSubtitleDelay = 0, m_usualAudioDelay = 0;
    bool m_paused = false, m_buffering = false, m_muted = false;
    QString m_hwdec;
    bool m_ready = false;
    std::function<void()> m_waiting;
};
