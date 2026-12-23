#ifndef DUST3D_APPLICATION_WAYLAND_POINTER_LOCK_H_
#define DUST3D_APPLICATION_WAYLAND_POINTER_LOCK_H_

#include <QPointF>
#include <functional>
#include <memory>

class QWindow;

// Does nothing unless built with DUST3D_WAYLAND_POINTER_LOCK and running on Wayland.
class WaylandPointerLock {
public:
    explicit WaylandPointerLock(std::function<void(const QPointF& movement)> moved);
    ~WaylandPointerLock();
    void lock(QWindow* window);
    void unlockAt(QWindow* window, const QPointF& windowPos);

private:
    struct Native;
    std::unique_ptr<Native> m_native;
};

#endif
