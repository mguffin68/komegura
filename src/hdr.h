#pragma once
#include <QRect>
#include <memory>

class QOpenGLFramebufferObject;
class QWindow;

// What the film says about its own brightness, in cd/m². 0 means unknown.
struct HdrLight
{
    float minimum = 0, maximum = 0, brightestPixel = 0, brightestFrame = 0;
    bool operator==(const HdrLight &) const = default;
};

// A second surface under Komegura's window that shows HDR video. The window
// itself stays an ordinary one, so the controls keep their colours, and is see
// through wherever the video belongs. Wayland only.
//
// Except for available(), everything here runs on the render thread with Qt's
// OpenGL context current.
class HdrSurface
{
public:
    // Whether the desktop can take HDR video at all. Asks once.
    static bool available();

    static std::unique_ptr<HdrSurface> create(QWindow *window, quintptr parentSurface);
    ~HdrSurface();

    quintptr parentSurface() const;
    // Whether the screen the window is on is in HDR mode right now.
    bool screenIsHdr();
    // Shows what was drawn, in PQ and BT.2020. Appears together with the
    // window's own next frame.
    bool show(QOpenGLFramebufferObject *picture, const QRectF &place, const HdrLight &light);
    void hide();

private:
    HdrSurface();
    struct Private;
    std::unique_ptr<Private> d;
};
