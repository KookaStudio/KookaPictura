#pragma once

#include <QtGui/QGuiApplication>

#if defined(PICTURA_POINTER_PROTOCOLS) && defined(QT_FEATURE_wayland) && QT_FEATURE_wayland == 1
#define PICTURA_BRUSH_WAYLAND 1

#include <QtGui/QWindow>
#include <QtGui/qpa/qplatformwindow_p.h>
#include <wayland-client.h>

#include "pointer-constraints.h"
#include "relative-pointer.h"

#include <cstring>
#include <functional>

namespace pictura {

class BrushPointerWayland final {
public:
    BrushPointerWayland()
    {
        auto* app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!app || !app->display()) return;

        // Discover globals asynchronously when binding the canvas, without
        // dispatching unrelated window events inside the button press.
        static const wl_registry_listener listener{
            [](void* data, wl_registry* registry, uint32_t id, const char* name, uint32_t) {
                auto& self = *static_cast<BrushPointerWayland*>(data);
                if (!self.constraints_ && !std::strcmp(name, zwp_pointer_constraints_v1_interface.name)) {
                    self.constraints_ = static_cast<zwp_pointer_constraints_v1*>(
                        wl_registry_bind(registry, id, &zwp_pointer_constraints_v1_interface, 1));
                }
                if (!self.manager_ && !std::strcmp(name, zwp_relative_pointer_manager_v1_interface.name)) {
                    self.manager_ = static_cast<zwp_relative_pointer_manager_v1*>(
                        wl_registry_bind(registry, id, &zwp_relative_pointer_manager_v1_interface, 1));
                }
            },
            [](void*, wl_registry*, uint32_t) {}
        };
        registry_ = wl_display_get_registry(app->display());
        wl_registry_add_listener(registry_, &listener, this);
    }

    ~BrushPointerWayland()
    {
        release();
        if (manager_) zwp_relative_pointer_manager_v1_destroy(manager_);
        if (constraints_) zwp_pointer_constraints_v1_destroy(constraints_);
        if (registry_) wl_registry_destroy(registry_);
    }

    void begin(QWindow* window, QPointF anchor, std::function<void(QPointF)> motion)
    {
        if (!window || !constraints_ || !manager_) return;
        auto* native = window->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
        auto* app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!native || !native->surface() || !app || !app->pointer()) return;

        static const zwp_locked_pointer_v1_listener lockListener{
            [](void* data, zwp_locked_pointer_v1*) {
                static_cast<BrushPointerWayland*>(data)->locked_ = true;
            },
            [](void* data, zwp_locked_pointer_v1*) {
                static_cast<BrushPointerWayland*>(data)->release();
            }
        };
        static const zwp_relative_pointer_v1_listener motionListener{
            [](void* data, zwp_relative_pointer_v1*, uint32_t, uint32_t,
               wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t, wl_fixed_t) {
                auto& self = *static_cast<BrushPointerWayland*>(data);
                if (self.locked_) self.motion_({wl_fixed_to_double(dx), wl_fixed_to_double(dy)});
            }
        };
        motion_ = std::move(motion);
        relative_ = zwp_relative_pointer_manager_v1_get_relative_pointer(manager_, app->pointer());
        zwp_relative_pointer_v1_add_listener(relative_, &motionListener, this);
        lock_ = zwp_pointer_constraints_v1_lock_pointer(constraints_, native->surface(),
            app->pointer(), nullptr, ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_ONESHOT);
        zwp_locked_pointer_v1_add_listener(lock_, &lockListener, this);
        // Qt commits this double-buffered hint with the HUD's next repaint.
        zwp_locked_pointer_v1_set_cursor_position_hint(lock_, wl_fixed_from_double(anchor.x()),
                                                      wl_fixed_from_double(anchor.y()));
    }

    bool locked() const { return locked_; }

    void release()
    {
        locked_ = false;
        if (relative_) zwp_relative_pointer_v1_destroy(relative_);
        if (lock_) zwp_locked_pointer_v1_destroy(lock_);
        relative_ = nullptr;
        lock_ = nullptr;
        motion_ = {};
    }

private:
    wl_registry* registry_ = nullptr;
    zwp_pointer_constraints_v1* constraints_ = nullptr;
    zwp_relative_pointer_manager_v1* manager_ = nullptr;
    zwp_relative_pointer_v1* relative_ = nullptr;
    zwp_locked_pointer_v1* lock_ = nullptr;
    bool locked_ = false;
    std::function<void(QPointF)> motion_;
};

} // namespace pictura
#endif
