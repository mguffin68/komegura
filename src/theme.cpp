#include "theme.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

// Omarchy 4 keeps the active theme in the state directory, earlier releases
// in the config directory.
QStringList Theme::currentDirs()
{
    const auto env = [](const char *name, const QString &fallback) {
        const QString v = qEnvironmentVariable(name);
        return v.isEmpty() ? QDir::homePath() + fallback : v;
    };
    return {env("XDG_STATE_HOME", QStringLiteral("/.local/state")) + QStringLiteral("/omarchy/current"),
            env("XDG_CONFIG_HOME", QStringLiteral("/.config")) + QStringLiteral("/omarchy/current")};
}

Theme::Theme(QObject *parent) : QObject(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(120);
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);
    const auto poke = [this] { m_debounce.start(); };
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, poke);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, poke);
    reload();
}

void Theme::reload()
{
    QString text;
    for (const QString &dir : currentDirs()) {
        QFile f(dir + QStringLiteral("/theme/colors.toml"));
        if (f.open(QIODevice::ReadOnly)) {
            text = QString::fromUtf8(f.read(64 * 1024));
            break;
        }
    }
    m_p = Palette::fromToml(text);
    watch();
    emit changed();
    queryFont();
    queryRounding();
}

// A theme switch replaces the directory (or symlink), which drops the old
// watches, so they are set again after every reload.
void Theme::watch()
{
    for (const QString &dir : currentDirs()) {
        const QStringList paths{dir, dir + QStringLiteral("/theme"), dir + QStringLiteral("/theme/colors.toml")};
        for (const QString &p : paths) {
            if (QFile::exists(p)) {
                m_watcher.removePath(p);
                m_watcher.addPath(p);
            }
        }
    }
}

void Theme::queryFont()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    connect(p, &QProcess::finished, this, [this, p] {
        const QString name = QString::fromUtf8(p->readAllStandardOutput()).section(u'\n', 0, 0).section(u',', 0, 0).trimmed();
        if (!name.isEmpty() && name != m_font) {
            m_font = name;
            emit changed();
        }
        p->deleteLater();
    });
    p->start(QStringLiteral("fc-match"), {QStringLiteral("monospace"), QStringLiteral("-f"), QStringLiteral("%{family}\n")});
}

void Theme::queryRounding()
{
    if (qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE"))
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    connect(p, &QProcess::finished, this, [this, p] {
        const auto o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        const int r = qBound(0, o.value(QStringLiteral("int")).toInt(), 12);
        if (r != m_radius) {
            m_radius = r;
            emit changed();
        }
        p->deleteLater();
    });
    p->start(QStringLiteral("hyprctl"), {QStringLiteral("-j"), QStringLiteral("getoption"), QStringLiteral("decoration:rounding")});
}
