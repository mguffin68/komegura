#include "mpvitem.h"
#include "mpvconfig.h"
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QSettings>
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
        m_place = m_item->mapRectToScene(m_item->boundingRect());
        m_place.translate(m_item->window()->frameMargins().left(), m_item->window()->frameMargins().top());
        m_light = m_item->hdrLight();
        prepareHdr();
    }

    void render() override
    {
        if (!m_gl)
            return;
        auto *target = framebufferObject();
        if (m_hdr) {
            if (!m_picture || m_picture->size() != target->size()) {
                QOpenGLFramebufferObjectFormat format;
                format.setInternalTextureFormat(GL_RGB10_A2);
                m_picture = std::make_unique<QOpenGLFramebufferObject>(target->size(), format);
            }
            draw(m_picture.get(), GL_RGB10_A2, 10, 1);
            const bool shown = m_surface->show(m_picture.get(), m_place, m_light);
            if (!shown && !std::exchange(m_broken, true)) {
                qWarning("HDR video could not be shown, so it is converted instead");
                tellPossible(false);
            }
            // Leaves a hole in the window for the video below.
            target->bind();
            auto *gl = QOpenGLContext::currentContext()->functions();
            gl->glClearColor(0, 0, 0, 0);
            gl->glClear(GL_COLOR_BUFFER_BIT);
        } else {
            draw(target, 0, 8, 0);
        }
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    void draw(QOpenGLFramebufferObject *target, int format, int depth, int flip)
    {
        mpv_opengl_fbo fbo{int(target->handle()), target->width(), target->height(), format};
        // Qt decides when frames are shown, so mpv must not wait for its own
        // target time while holding the render thread.
        int block = 0;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
                                     {MPV_RENDER_PARAM_FLIP_Y, &flip},
                                     {MPV_RENDER_PARAM_DEPTH, &depth},
                                     {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        mpv_render_context_render(m_gl, params);
    }

    // Works out whether this frame goes to the HDR surface. The item is asked
    // rather than told, since the picture only becomes HDR once mpv has been
    // set up for it.
    void prepareHdr()
    {
        const quintptr window = HdrSurface::available() ? m_item->window()->winId() : 0;
        if (m_surface && m_surface->parentSurface() != window)
            m_surface.reset();
        if (m_item->hdrWanted() && !m_broken) {
            if (!m_surface)
                m_surface = HdrSurface::create(m_item->window(), window);
            if (!m_surface)
                m_broken = window != 0;
            tellPossible(m_surface && (m_item->hdrMode() == MpvItem::Always || m_surface->screenIsHdr()));
        }
        const bool before = std::exchange(m_hdr, m_item->hdr() && m_surface && !m_broken);
        if (m_hdr) {
            m_leaving = 0;
        } else if (before) {
            // The window covers the hole with this frame, so the surface can
            // go with the next one.
            m_leaving = 2;
        }
        if (m_leaving > 0 && --m_leaving == 0) {
            if (m_surface)
                m_surface->hide();
            m_picture.reset();
        }
        const bool inPlace = m_hdr || m_leaving > 0;
        if (m_leaving > 0 || inPlace != m_item->hdrInPlace())
            QMetaObject::invokeMethod(m_item, [item = m_item, inPlace] {
                item->setHdrInPlace(inPlace);
                item->update();
            }, Qt::QueuedConnection);
    }

    void tellPossible(bool possible)
    {
        if (std::exchange(m_possible, possible) != possible)
            QMetaObject::invokeMethod(m_item, [item = m_item, possible] { item->setHdrPossible(possible); }, Qt::QueuedConnection);
    }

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
    std::unique_ptr<HdrSurface> m_surface;
    std::unique_ptr<QOpenGLFramebufferObject> m_picture;
    QRectF m_place;
    HdrLight m_light;
    bool m_hdr = false, m_possible = false, m_broken = false;
    int m_leaving = 0;
};

QSettings settings() { return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("komegura"), QStringLiteral("komegura")); }

} // namespace

MpvItem::MpvItem(QQuickItem *parent) : QQuickFramebufferObject(parent)
{
    m_mpv = mpv_create();
    if (!m_mpv)
        throw std::runtime_error("mpv could not be created; is LC_NUMERIC set to C?");

    MpvConfig::apply(m_mpv, MpvConfig::find());
    // For troubleshooting. The log holds stream links, which stay usable for a
    // day, so it is off unless asked for.
    const QByteArray log = qgetenv("KOMEGURA_MPV_LOG");
    if (!log.isEmpty() && !preparePrivate(log.constData()))
        qWarning("%s can't be made private, so nothing is logged", log.constData());
    else if (!log.isEmpty())
        mpv_set_option_string(m_mpv, "log-file", log.constData());
    if (mpv_initialize(m_mpv) < 0)
        throw std::runtime_error("mpv could not be started");

    // The surface for HDR video sits beside the window's title bar, where there
    // is one, and that can come or go without the video being drawn again.
    connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow *window) {
        if (window)
            connect(window, &QQuickWindow::afterAnimating, this, [this, window] {
                if (std::exchange(m_margins, window->frameMargins()) != window->frameMargins() && m_hdr)
                    update();
            });
    });

    m_usualCurve = property("target-trc").toByteArray();
    m_usualPrimaries = property("target-prim").toByteArray();
    const QString hdr = settings().value(QStringLiteral("hdr")).toString();
    m_hdrMode = hdr == QLatin1String("always") ? Always : hdr == QLatin1String("never") ? Never : Automatic;

    m_speed = m_usualSpeed = property("speed").toDouble();
    m_subtitleDelay = m_usualSubtitleDelay = property("sub-delay").toDouble();
    m_audioDelay = m_usualAudioDelay = property("audio-delay").toDouble();

    // The renderer keeps its own reference, so whichever of the two is
    // destroyed last ends the player.
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "demuxer-cache-time", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "sub-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "audio-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 0, "video-params/gamma", MPV_FORMAT_STRING);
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

void MpvItem::setHdrMode(HdrMode mode)
{
    if (mode == m_hdrMode)
        return;
    m_hdrMode = mode;
    settings().setValue(QStringLiteral("hdr"), mode == Always ? QStringLiteral("always")
                                             : mode == Never ? QStringLiteral("never") : QStringLiteral("automatic"));
    emit hdrModeChanged();
    updateHdr();
    update();
}

void MpvItem::setHdrPossible(bool possible)
{
    m_hdrPossible = possible;
    updateHdr();
}

void MpvItem::setHdrInPlace(bool inPlace)
{
    if (std::exchange(m_hdrInPlace, inPlace) != inPlace)
        emit hdrChanged();
}

void MpvItem::updateHdr()
{
    const bool hdr = hdrWanted() && m_hdrPossible;
    if (hdr == m_hdr)
        return;
    m_hdr = hdr;
    m_hdrInPlace = true;
    // PQ in BT.2020 is what the surface promises. mpv then passes the film
    // through instead of converting it.
    set("target-trc", hdr ? QByteArray("pq") : m_usualCurve);
    set("target-prim", hdr ? QByteArray("bt.2020") : m_usualPrimaries);
    emit hdrChanged();
    update();
}

void MpvItem::setSpeed(double v) { set("speed", qBound(0.25, v, 4.0)); }
void MpvItem::setSubtitleDelay(double v) { set("sub-delay", v); }
void MpvItem::setAudioDelay(double v) { set("audio-delay", v); }

void MpvItem::resetDelays()
{
    setSubtitleDelay(m_usualSubtitleDelay);
    setAudioDelay(m_usualAudioDelay);
}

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
    } else if (name == "speed") {
        if (update(m_speed, number(m_speed)))
            emit speedChanged();
    } else if (name == "sub-delay") {
        if (update(m_subtitleDelay, number(m_subtitleDelay)))
            emit delaysChanged();
    } else if (name == "audio-delay") {
        if (update(m_audioDelay, number(m_audioDelay)))
            emit delaysChanged();
    } else if (name == "pause") {
        if (update(m_paused, flag()))
            emit pausedChanged();
    } else if (name == "mute") {
        if (update(m_muted, flag()))
            emit mutedChanged();
    } else if (name == "paused-for-cache") {
        if (update(m_buffering, flag()))
            emit bufferingChanged();
    } else if (name == "video-params/gamma") {
        const QByteArray curve = p->format == MPV_FORMAT_STRING ? QByteArray(*static_cast<char **>(p->data)) : QByteArray();
        m_hdrVideo = curve == "pq" || curve == "hlg";
        m_light = m_hdrVideo ? HdrLight{property("video-params/min-luma").toFloat(), property("video-params/max-luma").toFloat(),
                                        property("video-params/max-cll").toFloat(), property("video-params/max-fall").toFloat()}
                             : HdrLight{};
        updateHdr();
        QQuickItem::update();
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
