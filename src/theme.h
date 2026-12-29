#pragma once
#include "palette.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

// Follows the active Omarchy theme: colours, monospace font and window
// rounding. Changes are picked up while the app runs.
class Theme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor line READ line NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY changed)
    Q_PROPERTY(QColor red READ red NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor yellow READ yellow NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QString font READ font NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
public:
    explicit Theme(QObject *parent = nullptr);
    QColor background() const { return m_p.background; }
    QColor surface() const { return m_p.surface; }
    QColor line() const { return m_p.line; }
    QColor foreground() const { return m_p.foreground; }
    QColor muted() const { return m_p.muted; }
    QColor accent() const { return m_p.accent; }
    QColor onAccent() const { return m_p.onAccent; }
    QColor red() const { return m_p.red; }
    QColor green() const { return m_p.green; }
    QColor yellow() const { return m_p.yellow; }
    bool dark() const { return m_p.dark; }
    QString font() const { return m_font; }
    int radius() const { return m_radius; }

signals:
    void changed();

private:
    void reload();
    void watch();
    void queryFont();
    void queryRounding();
    static QStringList currentDirs();

    Palette m_p;
    QString m_font = QStringLiteral("monospace");
    int m_radius = 0;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
