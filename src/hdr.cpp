#include "hdr.h"
#include <QtGlobal>

// Komegura needs the window's own Wayland surface, which QWindow::winId() is
// since Qt 6.10.
#if defined(KOMEGURA_WAYLAND) && QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)

#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QLibraryInfo>
#include <QVersionNumber>
#include <QWindow>
#include <QtMath>
#include <qguiapplication_platform.h>
#include <cmath>
#include <unistd.h>
#include <cstring>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <wayland-client.h>
#include <wayland-egl.h>
#include "color-management-v1-client-protocol.h"
#include "viewporter-client-protocol.h"

namespace {

// The parts of the desktop this needs. They sit on a queue of their own, so
// that Qt never handles their events and this never handles Qt's.
struct Desktop
{
    wl_display *display = nullptr;
    wl_event_queue *queue = nullptr;
    wl_compositor *compositor = nullptr;
    wl_subcompositor *subcompositor = nullptr;
    wp_viewporter *viewporter = nullptr;
    wp_color_manager_v1 *colors = nullptr;
    bool parametric = false, mastering = false, pq = false, bt2020 = false, perceptual = false;

    bool connect()
    {
        auto *app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        display = app ? app->display() : nullptr;
        if (!display || QLibraryInfo::version() < QVersionNumber(6, 10))
            return false;
        queue = wl_display_create_queue(display);
        auto *wrapped = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
        wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapped), queue);
        wl_registry *registry = wl_display_get_registry(wrapped);
        wl_proxy_wrapper_destroy(wrapped);

        static const wl_registry_listener globals{
            [](void *self, wl_registry *r, uint32_t name, const char *interface, uint32_t version) {
                auto *d = static_cast<Desktop *>(self);
                const auto bind = [&](auto *&to, const wl_interface *i, uint32_t wanted) {
                    if (!to && qstrcmp(interface, i->name) == 0)
                        to = static_cast<std::remove_reference_t<decltype(to)>>(
                            wl_registry_bind(r, name, i, qMin(version, wanted)));
                };
                bind(d->compositor, &wl_compositor_interface, 4);
                bind(d->subcompositor, &wl_subcompositor_interface, 1);
                bind(d->viewporter, &wp_viewporter_interface, 1);
                bind(d->colors, &wp_color_manager_v1_interface, 1);
            },
            [](void *, wl_registry *, uint32_t) {}};
        wl_registry_add_listener(registry, &globals, this);
        wl_display_roundtrip_queue(display, queue);
        if (colors) {
            static const wp_color_manager_v1_listener abilities{
                [](void *self, wp_color_manager_v1 *, uint32_t intent) {
                    if (intent == WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL)
                        static_cast<Desktop *>(self)->perceptual = true;
                },
                [](void *self, wp_color_manager_v1 *, uint32_t feature) {
                    auto *d = static_cast<Desktop *>(self);
                    if (feature == WP_COLOR_MANAGER_V1_FEATURE_PARAMETRIC)
                        d->parametric = true;
                    else if (feature == WP_COLOR_MANAGER_V1_FEATURE_SET_MASTERING_DISPLAY_PRIMARIES)
                        d->mastering = true;
                },
                [](void *self, wp_color_manager_v1 *, uint32_t curve) {
                    if (curve == WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ)
                        static_cast<Desktop *>(self)->pq = true;
                },
                [](void *self, wp_color_manager_v1 *, uint32_t primaries) {
                    if (primaries == WP_COLOR_MANAGER_V1_PRIMARIES_BT2020)
                        static_cast<Desktop *>(self)->bt2020 = true;
                },
                [](void *, wp_color_manager_v1 *) {}};
            wp_color_manager_v1_add_listener(colors, &abilities, this);
            wl_display_roundtrip_queue(display, queue);
        }
        wl_registry_destroy(registry);
        return compositor && subcompositor && viewporter && parametric && pq && bt2020 && perceptual;
    }
    void roundtrip() { wl_display_roundtrip_queue(display, queue); }
};

Desktop *desktop()
{
    // Lives as long as the connection, which Qt closes on exit.
    static Desktop *const d = [] {
        auto *d = new Desktop;
        if (d->connect())
            return d;
        delete d;
        return static_cast<Desktop *>(nullptr);
    }();
    return d;
}

// Waits for the desktop to accept or refuse a description of colours.
bool accepted(wp_image_description_v1 *description)
{
    struct Answer { bool ready = false, failed = false; } answer;
    static const wp_image_description_v1_listener listener{
        [](void *a, wp_image_description_v1 *, uint32_t, const char *) { static_cast<Answer *>(a)->failed = true; },
        [](void *a, wp_image_description_v1 *, uint32_t) { static_cast<Answer *>(a)->ready = true; },
        [](void *a, wp_image_description_v1 *, uint32_t, uint32_t) { static_cast<Answer *>(a)->ready = true; }};
    wp_image_description_v1_add_listener(description, &listener, &answer);
    while (!answer.ready && !answer.failed)
        if (wl_display_roundtrip_queue(desktop()->display, desktop()->queue) < 0)
            return false;
    return answer.ready;
}

// Puts Qt's context back whatever happens in between.
struct KeepContext
{
    EGLDisplay display = eglGetCurrentDisplay();
    EGLSurface draw = eglGetCurrentSurface(EGL_DRAW), read = eglGetCurrentSurface(EGL_READ);
    EGLContext context = eglGetCurrentContext();
    ~KeepContext() { eglMakeCurrent(display, draw, read, context); }
};

} // namespace

struct HdrSurface::Private
{
    QWindow *window = nullptr;
    wl_surface *parent = nullptr, *surface = nullptr;
    wl_subsurface *place = nullptr;
    wp_viewport *viewport = nullptr;
    wp_color_management_surface_v1 *colors = nullptr;
    wp_color_management_surface_feedback_v1 *feedback = nullptr;
    wl_egl_window *native = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLConfig config = nullptr;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface target = EGL_NO_SURFACE;
    bool asked = false, hdr = false, described = false;
    HdrLight light;
    QRect at;
    QSize pixels;

    bool openContext()
    {
        display = eglGetCurrentDisplay();
        const EGLContext qt = eglGetCurrentContext();
        if (display == EGL_NO_DISPLAY || qt == EGL_NO_CONTEXT)
            return false;
        const bool es = QOpenGLContext::currentContext()->isOpenGLES();
        const auto choose = [&](EGLint bits, EGLint type) {
            const EGLint wanted[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, es ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT,
                                     EGL_RED_SIZE, bits, EGL_GREEN_SIZE, bits, EGL_BLUE_SIZE, bits,
                                     // Last, so that it can be left out where drivers don't know it.
                                     type ? EGL_COLOR_COMPONENT_TYPE_EXT : EGL_NONE, type, EGL_NONE};
            EGLConfig found[64];
            EGLint count = 0;
            if (!eglChooseConfig(display, wanted, found, 64, &count))
                return;
            // Asking for some bits also finds formats with more.
            for (int i = 0; i < count && !config; ++i) {
                EGLint red = 0;
                eglGetConfigAttrib(display, found[i], EGL_RED_SIZE, &red);
                if (red == bits)
                    config = found[i];
            }
        };
        const char *extensions = eglQueryString(display, EGL_EXTENSIONS);
        const bool floats = extensions && strstr(extensions, "EGL_EXT_pixel_format_float");
        choose(10, floats ? EGL_COLOR_COMPONENT_TYPE_FIXED_EXT : 0);
        // NVIDIA offers no 10-bit surfaces, only half floats.
        if (!config && floats)
            choose(16, EGL_COLOR_COMPONENT_TYPE_FLOAT_EXT);
        if (!config) {
            qWarning("HDR video needs a 10-bit or finer surface, which the graphics driver doesn't offer");
            return false;
        }
        const EGLenum before = eglQueryAPI();
        eglBindAPI(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API);
        const EGLint version[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE};
        context = eglCreateContext(display, config, qt, version);
        eglBindAPI(before);
        if (context == EGL_NO_CONTEXT)
            qWarning("HDR video needs a second OpenGL context, which failed with error %x", eglGetError());
        return context != EGL_NO_CONTEXT;
    }

    void askScreen()
    {
        asked = true;
        hdr = false;
        auto *description = wp_color_management_surface_feedback_v1_get_preferred_parametric(feedback);
        if (accepted(description)) {
            struct Answer { Private *d; bool done = false; } answer{this};
            static const wp_image_description_info_v1_listener listener{
                [](void *a, wp_image_description_info_v1 *) { static_cast<Answer *>(a)->done = true; },
                [](void *, wp_image_description_info_v1 *, int32_t fd, uint32_t) { close(fd); },
                [](void *, wp_image_description_info_v1 *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {},
                [](void *, wp_image_description_info_v1 *, uint32_t) {},
                [](void *, wp_image_description_info_v1 *, uint32_t) {},
                [](void *a, wp_image_description_info_v1 *, uint32_t curve) {
                    static_cast<Answer *>(a)->d->hdr = curve == WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ
                                                    || curve == WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_HLG;
                },
                [](void *, wp_image_description_info_v1 *, uint32_t, uint32_t, uint32_t) {},
                [](void *, wp_image_description_info_v1 *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {},
                [](void *, wp_image_description_info_v1 *, uint32_t, uint32_t) {},
                [](void *, wp_image_description_info_v1 *, uint32_t) {},
                [](void *, wp_image_description_info_v1 *, uint32_t) {}};
            // Destroyed by the desktop once it is done.
            auto *info = wp_image_description_v1_get_information(description);
            wp_image_description_info_v1_add_listener(info, &listener, &answer);
            while (!answer.done)
                if (wl_display_roundtrip_queue(desktop()->display, desktop()->queue) < 0)
                    break;
            if (answer.done)
                wp_image_description_info_v1_destroy(info);
        }
        wp_image_description_v1_destroy(description);
    }

    bool describe(const HdrLight &l)
    {
        if (described && l == light)
            return true;
        auto *params = wp_color_manager_v1_create_parametric_creator(desktop()->colors);
        wp_image_description_creator_params_v1_set_tf_named(params, WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
        wp_image_description_creator_params_v1_set_primaries_named(params, WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
        // Films carry odd values at times, and the desktop ends the whole
        // connection over an impossible one.
        const auto whole = [](float v) { return uint32_t(qBound(0.f, std::round(v), 10000.f)); };
        const uint32_t top = whole(l.maximum);
        if (desktop()->mastering && l.maximum > 1 && l.minimum >= 0 && l.minimum < 1)
            wp_image_description_creator_params_v1_set_mastering_luminance(params, uint32_t(std::round(l.minimum * 10000)), top);
        const uint32_t pixel = whole(l.brightestPixel), frame = whole(l.brightestFrame);
        if (pixel > 0 && frame <= pixel) {
            wp_image_description_creator_params_v1_set_max_cll(params, pixel);
            if (frame > 0)
                wp_image_description_creator_params_v1_set_max_fall(params, frame);
        }
        auto *description = wp_image_description_creator_params_v1_create(params);
        const bool ok = accepted(description);
        if (ok) {
            wp_color_management_surface_v1_set_image_description(colors, description, WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL);
            described = true;
            light = l;
        }
        wp_image_description_v1_destroy(description);
        return ok;
    }

    bool map()
    {
        if (surface)
            return true;
        surface = wl_compositor_create_surface(desktop()->compositor);
        place = wl_subcompositor_get_subsurface(desktop()->subcompositor, surface, parent);
        wl_subsurface_place_below(place, parent);
        // Clicks go to the window above.
        wl_region *none = wl_compositor_create_region(desktop()->compositor);
        wl_surface_set_input_region(surface, none);
        wl_region_destroy(none);
        viewport = wp_viewporter_get_viewport(desktop()->viewporter, surface);
        colors = wp_color_manager_v1_get_surface(desktop()->colors, surface);
        return true;
    }

    void unmap()
    {
        if (target != EGL_NO_SURFACE)
            eglDestroySurface(display, target);
        if (native)
            wl_egl_window_destroy(native);
        if (colors)
            wp_color_management_surface_v1_destroy(colors);
        if (viewport)
            wp_viewport_destroy(viewport);
        if (place)
            wl_subsurface_destroy(place);
        if (surface)
            wl_surface_destroy(surface);
        target = EGL_NO_SURFACE;
        native = nullptr;
        colors = nullptr;
        viewport = nullptr;
        place = nullptr;
        surface = nullptr;
        described = false;
        at = {};
        pixels = {};
    }
};

HdrSurface::HdrSurface() : d(new Private) {}

bool HdrSurface::available() { return desktop() != nullptr; }

std::unique_ptr<HdrSurface> HdrSurface::create(QWindow *window, quintptr parentSurface)
{
    if (!available() || !parentSurface)
        return nullptr;
    std::unique_ptr<HdrSurface> s(new HdrSurface);
    s->d->window = window;
    s->d->parent = reinterpret_cast<wl_surface *>(parentSurface);
    if (!s->d->openContext())
        return nullptr;
    s->d->feedback = wp_color_manager_v1_get_surface_feedback(desktop()->colors, s->d->parent);
    static const wp_color_management_surface_feedback_v1_listener listener{
        [](void *p, wp_color_management_surface_feedback_v1 *, uint32_t) { static_cast<Private *>(p)->asked = false; },
        [](void *p, wp_color_management_surface_feedback_v1 *, uint32_t, uint32_t) { static_cast<Private *>(p)->asked = false; }};
    wp_color_management_surface_feedback_v1_add_listener(s->d->feedback, &listener, s->d.get());
    return s;
}

HdrSurface::~HdrSurface()
{
    d->unmap();
    if (d->feedback)
        wp_color_management_surface_feedback_v1_destroy(d->feedback);
    if (d->context != EGL_NO_CONTEXT)
        eglDestroyContext(d->display, d->context);
    if (auto *own = desktop())
        wl_display_flush(own->display);
}

quintptr HdrSurface::parentSurface() const { return reinterpret_cast<quintptr>(d->parent); }

bool HdrSurface::screenIsHdr()
{
    wl_display_dispatch_queue_pending(desktop()->display, desktop()->queue);
    if (!d->asked)
        d->askScreen();
    return d->hdr;
}

bool HdrSurface::show(QOpenGLFramebufferObject *picture, const QRectF &place, const HdrLight &light)
{
    d->map();
    if (!d->describe(light))
        return false;
    const QRect at = place.toRect();
    if (at != d->at) {
        d->at = at;
        wl_subsurface_set_position(d->place, at.x(), at.y());
        wp_viewport_set_destination(d->viewport, at.width(), at.height());
        wl_region *all = wl_compositor_create_region(desktop()->compositor);
        wl_region_add(all, 0, 0, at.width(), at.height());
        wl_surface_set_opaque_region(d->surface, all);
        wl_region_destroy(all);
    }
    auto *gl = QOpenGLContext::currentContext()->extraFunctions();
    const QSize size = picture->size();
    const GLuint texture = picture->texture();
    const KeepContext keep;
    if (!d->native) {
        d->native = wl_egl_window_create(d->surface, size.width(), size.height());
        d->target = eglCreateWindowSurface(d->display, d->config, EGLNativeWindowType(d->native), nullptr);
        if (d->target == EGL_NO_SURFACE)
            return false;
    } else if (size != d->pixels) {
        wl_egl_window_resize(d->native, size.width(), size.height(), 0, 0);
    }
    d->pixels = size;
    // The copy below runs in another context, so this one's drawing has to be
    // on its way first.
    const GLsync drawn = gl->glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    gl->glFlush();
    if (!eglMakeCurrent(d->display, d->target, d->target, d->context)) {
        gl->glDeleteSync(drawn);
        return false;
    }
    gl->glWaitSync(drawn, 0, GL_TIMEOUT_IGNORED);
    GLuint from = 0;
    gl->glGenFramebuffers(1, &from);
    // Only the reading side is bound: Qt turns a 0 here into the framebuffer
    // it is drawing the window with, while the surface itself is what a new
    // context draws to anyway.
    gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
    gl->glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    gl->glBlitFramebuffer(0, 0, size.width(), size.height(), 0, 0, size.width(), size.height(), GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl->glDeleteFramebuffers(1, &from);
    gl->glDeleteSync(drawn);
    // Qt paces the frames; the swap only hands this one over.
    eglSwapInterval(d->display, 0);
    return eglSwapBuffers(d->display, d->target);
}

void HdrSurface::hide() { d->unmap(); }

#else

struct HdrSurface::Private {};
HdrSurface::HdrSurface() = default;
HdrSurface::~HdrSurface() = default;
bool HdrSurface::available() { return false; }
std::unique_ptr<HdrSurface> HdrSurface::create(QWindow *, quintptr) { return nullptr; }
quintptr HdrSurface::parentSurface() const { return 0; }
bool HdrSurface::screenIsHdr() { return false; }
bool HdrSurface::show(QOpenGLFramebufferObject *, const QRectF &, const HdrLight &) { return false; }
void HdrSurface::hide() {}

#endif
