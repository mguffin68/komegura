#include "mpvconfig.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <utility>

namespace {

using Option = std::pair<const char *, const char *>;

// The person's file may change these.
constexpr Option defaults[] = {
    {"hwdec", "auto-safe"},
    {"audio-client-name", "Komegura"},
    {"audio-fallback-to-null", "yes"},
    {"cache", "yes"},
    {"demuxer-max-bytes", "256MiB"},
    {"demuxer-max-back-bytes", "64MiB"},
    {"network-timeout", "30"},
};

// Komegura draws the picture, the controls and the subtitle menu itself, and
// has to hear when a film ends.
constexpr Option needed[] = {
    {"config", "no"},
    {"vo", "libmpv"},
    {"force-window", "no"},
    {"idle", "yes"},
    {"terminal", "no"},
    {"osc", "no"},
    {"osd-level", "0"},
    {"osd-playing-msg", ""},
    {"input-default-bindings", "no"},
    {"input-vo-keyboard", "no"},
    {"keep-open", "no"},
    {"loop-file", "no"},
    {"loop-playlist", "no"},
    {"end", "none"},
    {"length", "none"},
    {"save-position-on-quit", "no"},
    // Tracks are chosen from Silo's own list, not mpv's guess.
    {"sid", "no"},
    {"secondary-sid", "no"},
    {"sub-auto", "no"},
    {"sub-visibility", "yes"},
};

// Loosening these takes a file written for Komegura.
constexpr Option guarded[] = {
    // mpv only checks certificates by itself since 0.42.
    {"tls-verify", "yes"},
    // Server-supplied playlists may only refer to other web addresses.
    {"load-unsafe-playlists", "no"},
    {"ytdl", "no"},
    // These would show stream links, which stay usable for a day, or take
    // the socket away from an mpv that is already running.
    {"log-file", ""},
    {"input-ipc-server", ""},
    // Scripts expect mpv's own window and keys.
    {"scripts", ""},
};

template<size_t N>
void set(mpv_handle *mpv, const Option (&options)[N])
{
    for (const auto &[name, value] : options)
        mpv_set_option_string(mpv, name, value);
}

QString mpvFolder()
{
    const QString home = qEnvironmentVariable("MPV_HOME");
    return home.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                                + QStringLiteral("/mpv")
                          : home;
}

bool load(mpv_handle *mpv, const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QByteArray text = file.readAll();
    // ~~/ is mpv's folder, usually for shaders. mpv doesn't know its folder
    // while "config" is off, so the full path goes in.
    const QByteArray folder = QFile::encodeName(mpvFolder()) + '/';
    text.replace("~~/", folder).replace("~~home/", folder);
    QTemporaryFile copy; // readable by its owner alone
    if (!copy.open() || copy.write(text) != text.size() || !copy.flush())
        return false;
    return mpv_load_config_file(mpv, QFile::encodeName(copy.fileName()).constData()) >= 0;
}

} // namespace

MpvConfig::Source MpvConfig::find()
{
    const QFileInfo own(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                        + QStringLiteral("/komegura/mpv.conf"));
    const QFileInfo regular(mpvFolder() + QStringLiteral("/mpv.conf"));
    // A link to the regular file is still the regular file.
    if (own.isFile())
        return {own.filePath(), regular.isFile() && own.canonicalFilePath() == regular.canonicalFilePath()};
    if (regular.isFile())
        return {regular.filePath(), true};
    return {};
}

void MpvConfig::apply(mpv_handle *mpv, const Source &source)
{
    set(mpv, defaults);
    set(mpv, needed);
    set(mpv, guarded);
    if (source.path.isEmpty())
        return;
    if (!load(mpv, source.path))
        qWarning("%s could not be read", qPrintable(source.path));
    set(mpv, needed);
    if (source.shared)
        set(mpv, guarded);
}
