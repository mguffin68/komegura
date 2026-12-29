#include "mpvitem.h"
#include <QFile>
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QStandardPaths>
#include <qguiapplication_platform.h>
#include <stdexcept>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

void *glProc(void *, const char *name)
{
    auto *ctx = QOpenGLContext::currentContext();
    return ctx ? reinterpret_cast<void *>(ctx->getProcAddress(name)) : nullptr;
}

// Makes the log readable by its owner alone before mpv writes to it.
bool preparePrivate(const char *path)
{
    const int fd = open(path, O_CREAT | O_WRONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    const bool ok = fchmod(fd, 0600) == 0;
    close(fd);
    return ok;
}

// Lives on the render thread and owns mpv's render context. mpv requires the
// render context to go away before the player itself; see ~MpvItem.
class MpvRenderer : public QQuickFramebufferObject::Renderer
{
public:
    explicit MpvRenderer(mpv_handle *mpv) : m_mpv(mpv) {}
    ~MpvRenderer() override
    {
        if (m_gl) {
            mpv_render_context_set_update_callback(m_gl, nullptr, nullptr);
            mpv_render_context_free(m_gl);
        }
        // Not mpv_terminate_destroy: that waits for the item's handle, which
        // cannot go until this thread is done.
        mpv_destroy(m_mpv);
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        if (!m_gl)
            init();
        return new QOpenGLFramebufferObject(size);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        if (!m_item) {
            m_item = static_cast<MpvItem *>(item);
            if (m_gl)
                listen();
        }
    }

    void render() override
    {
        if (!m_gl)
            return;
        auto *target = framebufferObject();
        mpv_opengl_fbo fbo{int(target->handle()), target->width(), target->height(), 0};
        int flip = 0;
        // Qt decides when frames are shown, so mpv must not wait for its own
        // target time while holding the render thread.
        int block = 0;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
                                     {MPV_RENDER_PARAM_FLIP_Y, &flip},
                                     {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        mpv_render_context_render(m_gl, params);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    void init()
    {
        mpv_opengl_init_params gl{glProc, nullptr};
        void *wayland = nullptr;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0) && QT_CONFIG(wayland)
        // Lets mpv share decoded frames with the GPU without copying them.
        if (auto *w = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
            wayland = w->display();
#endif
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
            {wayland ? MPV_RENDER_PARAM_WL_DISPLAY : MPV_RENDER_PARAM_INVALID, wayland},
            {MPV_RENDER_PARAM_INVALID, nullptr}};
        const int err = mpv_render_context_create(&m_gl, m_mpv, params);
        if (err < 0) {
            qWarning("mpv could not start its renderer: %s", mpv_error_string(err));
            m_gl = nullptr;
            return;
        }
        if (m_item)
            listen();
    }

    void listen()
    {
        mpv_render_context_set_update_callback(
            m_gl, [](void *item) { emit static_cast<MpvItem *>(item)->frameWanted(); }, m_item);
        emit m_item->rendererReady();
    }

    mpv_handle *m_mpv;
    mpv_render_context *m_gl = nullptr;
    MpvItem *m_item = nullptr;
};

} // namespace

MpvItem::MpvItem(QQuickItem *parent) : QQuickFramebufferObject(parent)
{
    m_mpv = mpv_create();
    if (!m_mpv)
        throw std::runtime_error("mpv could not be created; is LC_NUMERIC set to C?");

    const std::pair<const char *, const char *> options[] = {
        {"vo", "libmpv"},
        {"hwdec", "auto-safe"},
        {"idle", "yes"},
        {"config", "no"},
        {"ytdl", "no"},
        {"osc", "no"},
        {"osd-level", "0"},
        {"input-default-bindings", "no"},
        {"input-vo-keyboard", "no"},
        {"terminal", "no"},
        {"audio-client-name", "Komegura"},
        {"audio-fallback-to-null", "yes"},
        {"keep-open", "no"},
        {"cache", "yes"},
        {"demuxer-max-bytes", "256MiB"},
        {"demuxer-max-back-bytes", "64MiB"},
        {"network-timeout", "30"},
        // mpv only checks certificates by itself since 0.42.
        {"tls-verify", "yes"},
        // Tracks are chosen from Silo's own list, not mpv's guess.
        {"sid", "no"},
        {"sub-auto", "no"},
        // Server-supplied playlists may only refer to other web addresses.
        {"load-unsafe-playlists", "no"},
    };
    for (const auto &[name, value] : options)
        mpv_set_option_string(m_mpv, name, value);
    // For troubleshooting. The log holds stream links, which stay usable for a
    // day, so it is off unless asked for.
    const QByteArray log = qgetenv("KOMEGURA_MPV_LOG");
    if (!log.isEmpty() && !preparePrivate(log.constData()))
        qWarning("%s can't be made private, so nothing is logged", log.constData());
    else if (!log.isEmpty())
        mpv_set_option_string(m_mpv, "log-file", log.constData());
    if (mpv_initialize(m_mpv) < 0)
        throw std::runtime_error("mpv could not be started");

    // Picture and sound tuning belongs to the person, as in mpv itself.
    const QString conf = QStandardPaths::locate(QStandardPaths::GenericConfigLocation,
                                                QStringLiteral("komegura/mpv.conf"));
    if (!conf.isEmpty() && mpv_load_config_file(m_mpv, QFile::encodeName(conf).constData()) < 0)
        qWarning("%s could not be read", qPrintable(conf));

    // The renderer keeps its own reference, so whichever of the two is
    // destroyed last ends the player.
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "demuxer-cache-time", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "hwdec-current", MPV_FORMAT_STRING);
    mpv_set_wakeup_callback(m_mpv, [](void *self) {
        QMetaObject::invokeMethod(static_cast<MpvItem *>(self), &MpvItem::drain, Qt::QueuedConnection);
    }, this);

    connect(this, &MpvItem::rendererReady, this, [this] {
        m_ready = true;
        if (m_waiting)
            std::exchange(m_waiting, nullptr)();
    }, Qt::QueuedConnection);
    connect(this, &MpvItem::frameWanted, this, &QQuickItem::update, Qt::QueuedConnection);
}

MpvItem::~MpvItem()
{
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
    command({QStringLiteral("quit")});
    mpv_destroy(m_mpv);
}

QQuickFramebufferObject::Renderer *MpvItem::createRenderer() const
{
    window()->setPersistentGraphics(true);
    window()->setPersistentSceneGraph(true);
    return new MpvRenderer(mpv_create_client(m_mpv, "renderer"));
}

int MpvItem::command(const QStringList &args)
{
    QList<QByteArray> bytes;
    for (const auto &a : args)
        bytes << a.toUtf8();
    QList<const char *> argv;
    for (const auto &b : bytes)
        argv << b.constData();
    argv << nullptr;
    return mpv_command_async(m_mpv, 0, argv.data());
}

void MpvItem::set(const char *name, const QVariant &value)
{
    const QByteArray v = value.typeId() == QMetaType::Bool ? QByteArray(value.toBool() ? "yes" : "no")
                                                           : value.toString().toUtf8();
    const char *str = v.constData();
    mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_STRING, &str);
}

QVariant MpvItem::property(const char *name) const
{
    char *v = mpv_get_property_string(m_mpv, name);
    const QVariant out = v ? QVariant(QString::fromUtf8(v)) : QVariant();
    mpv_free(v);
    return out;
}

void MpvItem::load(const QString &url, double start, bool paused)
{
    m_position = start;
    emit positionChanged();
    // Without a renderer mpv gives up on the picture for the whole file and
    // plays sound over black, so the first title waits for it.
    if (!m_ready) {
        m_waiting = [=, this] { load(url, start, paused); };
        return;
    }
    set("pause", paused);
    // Set as a property rather than a loadfile argument, whose position
    // changed between mpv releases.
    set("start", QString::number(qMax(0.0, start), 'f', 3));
    command({QStringLiteral("loadfile"), url, QStringLiteral("replace")});
}

void MpvItem::unload()
{
    m_waiting = nullptr;
    command({QStringLiteral("stop")});
}

void MpvItem::seekTo(double seconds)
{
    command({QStringLiteral("seek"), QString::number(qMax(0.0, seconds), 'f', 3), QStringLiteral("absolute")});
}

void MpvItem::setPaused(bool v) { set("pause", v); }
void MpvItem::setSubtitleHeight(double v)
{
    m_subtitleHeight = v;
    set("sub-pos", qRound(qBound(0.0, v, 100.0)));
}
void MpvItem::setMuted(bool v) { set("mute", v); }
void MpvItem::setVolume(double v) { set("volume", qBound(0.0, v, 130.0)); }

void MpvItem::handleProperty(const mpv_event_property *p)
{
    const auto number = [p](double fallback) {
        return p->format == MPV_FORMAT_DOUBLE ? *static_cast<double *>(p->data) : fallback;
    };
    const auto flag = [p] { return p->format == MPV_FORMAT_FLAG && *static_cast<int *>(p->data); };
    const auto update = [](auto &field, auto value) {
        if (field == value)
            return false;
        field = value;
        return true;
    };
    const QByteArrayView name(p->name);
    // Properties lose their value between files; keeping the last position
    // means the final progress report is still right.
    if (name == "time-pos") {
        if (p->format == MPV_FORMAT_DOUBLE && update(m_position, number(0)))
            emit positionChanged();
    } else if (name == "duration") {
        if (update(m_duration, number(0)))
            emit durationChanged();
    } else if (name == "demuxer-cache-time") {
        if (update(m_cached, number(0)))
            emit cachedChanged();
    } else if (name == "volume") {
        if (update(m_volume, number(m_volume)))
            emit volumeChanged();
    } else if (name == "pause") {
        if (update(m_paused, flag()))
            emit pausedChanged();
    } else if (name == "mute") {
        if (update(m_muted, flag()))
            emit mutedChanged();
    } else if (name == "paused-for-cache") {
        if (update(m_buffering, flag()))
            emit bufferingChanged();
    } else if (name == "hwdec-current") {
        const QString v = p->format == MPV_FORMAT_STRING ? QString::fromUtf8(*static_cast<char **>(p->data)) : QString();
        if (update(m_hwdec, v))
            emit hwdecChanged();
    }
}

void MpvItem::drain()
{
    while (true) {
        const mpv_event *e = mpv_wait_event(m_mpv, 0);
        switch (e->event_id) {
        case MPV_EVENT_NONE:
            return;
        case MPV_EVENT_PROPERTY_CHANGE:
            handleProperty(static_cast<mpv_event_property *>(e->data));
            break;
        case MPV_EVENT_FILE_LOADED:
            emit fileLoaded();
            break;
        case MPV_EVENT_END_FILE: {
            const auto *end = static_cast<mpv_event_end_file *>(e->data);
            if (end->reason == MPV_END_FILE_REASON_EOF)
                emit finished();
            else if (end->reason == MPV_END_FILE_REASON_ERROR)
                emit failed(QString::fromUtf8(mpv_error_string(end->error)));
            break;
        }
        default:
            break;
        }
    }
}
