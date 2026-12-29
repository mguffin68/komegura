#pragma once
#include "playback.h"
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QVariantMap>

// Media keys, playerctl and the Omarchy bar control players through MPRIS.
class MprisRoot : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
public:
    explicit MprisRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return QStringLiteral("Komegura"); }
    QString desktopEntry() const { return QStringLiteral("komegura"); }
    QStringList none() const { return {}; }
public slots:
    void Raise();
    void Quit();
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(double MinimumRate READ slowest CONSTANT)
    Q_PROPERTY(double MaximumRate READ fastest CONSTANT)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ no CONSTANT)
    Q_PROPERTY(bool CanPlay READ active)
    Q_PROPERTY(bool CanPause READ active)
    Q_PROPERTY(bool CanSeek READ active)
    Q_PROPERTY(bool CanControl READ yes CONSTANT)
public:
    MprisPlayer(Playback *playback, QObject *parent);
    QString status() const;
    double rate() const;
    void setRate(double v);
    double slowest() const { return 0.25; }
    double fastest() const { return 4; }
    QVariantMap metadata() const;
    double volume() const;
    void setVolume(double v);
    qlonglong position() const { return qlonglong(m_pb->position() * 1e6); }
    bool canGoNext() const { return !m_pb->nextTitle().isEmpty(); }
    bool active() const { return m_pb->active(); }
    bool yes() const { return true; }
    bool no() const { return false; }
public slots:
    void Next() { m_pb->playNext(); }
    void Previous() {}
    void Play();
    void Pause();
    void PlayPause() { m_pb->togglePause(); }
    void Stop() { m_pb->stop(); }
    void Seek(qlonglong offset) { m_pb->seekBy(offset / 1e6); }
    void SetPosition(const QDBusObjectPath &track, qlonglong position);
    void OpenUri(const QString &) {}
signals:
    void Seeked(qlonglong position);
private:
    void announce();
    Playback *m_pb;
    QVariantMap m_last;
};

// Keeps the screen awake while something plays, through the interface that
// hypridle answers.
class IdleInhibitor : public QObject
{
    Q_OBJECT
public:
    explicit IdleInhibitor(Playback *playback, QObject *parent = nullptr);
    ~IdleInhibitor() override;
private:
    void update();
    void set(bool on);
    Playback *m_pb;
    bool m_wanted = false;
    uint m_cookie = 0;
};
