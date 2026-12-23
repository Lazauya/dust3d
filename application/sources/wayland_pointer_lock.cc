#include "wayland_pointer_lock.h"

#ifdef DUST3D_WAYLAND_POINTER_LOCK

#include "qwayland-pointer-constraints-unstable-v1.h"
#include "qwayland-relative-pointer-unstable-v1.h"
#include <QGuiApplication>
#include <QWaylandClientExtensionTemplate>
#include <QWindow>
#include <QtGui/qguiapplication_platform.h>
#include <QtGui/qpa/qplatformwindow_p.h>
#include <wayland-client.h>

namespace {

template <typename Protocol>
class Extension : public QWaylandClientExtensionTemplate<Extension<Protocol>>, public Protocol {
public:
    Extension()
        : QWaylandClientExtensionTemplate<Extension<Protocol>>(1)
    {
        this->initialize();
    }

    ~Extension() override
    {
        if (this->isActive())
            this->destroy();
    }
};

class LockedPointer : public QtWayland::zwp_locked_pointer_v1 {
public:
    using QtWayland::zwp_locked_pointer_v1::zwp_locked_pointer_v1;
    ~LockedPointer() override { destroy(); }

    bool isLocked = false;

protected:
    void zwp_locked_pointer_v1_locked() override { isLocked = true; }
    void zwp_locked_pointer_v1_unlocked() override { isLocked = false; }
};

class RelativePointer : public QtWayland::zwp_relative_pointer_v1 {
public:
    using QtWayland::zwp_relative_pointer_v1::zwp_relative_pointer_v1;
    ~RelativePointer() override { destroy(); }

    std::function<void(const QPointF& movement)> moved;

protected:
    void zwp_relative_pointer_v1_relative_motion(uint32_t, uint32_t, wl_fixed_t x, wl_fixed_t y, wl_fixed_t, wl_fixed_t) override
    {
        moved(QPointF(wl_fixed_to_double(x), wl_fixed_to_double(y)));
    }
};

wl_surface* surfaceOf(QWindow* window)
{
    return window->nativeInterface<QNativeInterface::Private::QWaylandWindow>()->surface();
}

}

struct WaylandPointerLock::Native {
    std::function<void(const QPointF& movement)> moved;
    Extension<QtWayland::zwp_pointer_constraints_v1> constraints;
    Extension<QtWayland::zwp_relative_pointer_manager_v1> relativePointerManager;
    std::unique_ptr<LockedPointer> lockedPointer;
    std::unique_ptr<RelativePointer> relativePointer;
};

WaylandPointerLock::WaylandPointerLock(std::function<void(const QPointF& movement)> moved)
{
    if (nullptr == qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
        return;
    m_native = std::make_unique<Native>();
    m_native->moved = std::move(moved);
}

WaylandPointerLock::~WaylandPointerLock() = default;

void WaylandPointerLock::lock(QWindow* window)
{
    if (nullptr == m_native || !m_native->constraints.isActive() || !m_native->relativePointerManager.isActive())
        return;
    wl_pointer* pointer = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->pointer();
    if (nullptr == pointer)
        return;
    m_native->lockedPointer = std::make_unique<LockedPointer>(m_native->constraints.lock_pointer(
        surfaceOf(window), pointer, nullptr, QtWayland::zwp_pointer_constraints_v1::lifetime_persistent));
    m_native->relativePointer = std::make_unique<RelativePointer>(m_native->relativePointerManager.get_relative_pointer(pointer));
    m_native->relativePointer->moved = [native = m_native.get()](const QPointF& movement) {
        if (native->lockedPointer->isLocked)
            native->moved(movement);
    };
}

void WaylandPointerLock::unlockAt(QWindow* window, const QPointF& windowPos)
{
    if (nullptr == m_native || nullptr == m_native->lockedPointer)
        return;
    QPointF surfacePos = windowPos + QPointF(window->frameMargins().left(), window->frameMargins().top());
    m_native->lockedPointer->set_cursor_position_hint(wl_fixed_from_double(surfacePos.x()), wl_fixed_from_double(surfacePos.y()));
    wl_surface_commit(surfaceOf(window));
    m_native->relativePointer.reset();
    m_native->lockedPointer.reset();
}

#else

struct WaylandPointerLock::Native {
};

WaylandPointerLock::WaylandPointerLock(std::function<void(const QPointF& movement)>)
{
}

WaylandPointerLock::~WaylandPointerLock() = default;

void WaylandPointerLock::lock(QWindow*)
{
}

void WaylandPointerLock::unlockAt(QWindow*, const QPointF&)
{
}

#endif
