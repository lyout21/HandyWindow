#include "LinuxSystemMenu.h"

#include "LinuxPlatformApi.h"

#include <QGuiApplication>
#include <QWindow>

#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
    #include <QNativeInterface>
    #include <qpa/qplatformnativeinterface.h>
#endif

namespace HandyWindow::Internal
{
    namespace
    {
        constexpr int kClientMessage = 33;
        constexpr int kFalse = 0;
        constexpr int kButton3 = 3;
        constexpr long kSubstructureNotifyMask = 1L << 19;
        constexpr long kSubstructureRedirectMask = 1L << 20;
        constexpr uint32_t kXdgToplevelShowWindowMenu = 4;

        union XClientMessageData
        {
            char bytes[20];
            short shorts[10];
            long longs[5];
        };

        struct XClientMessageEvent {
            int type;
            unsigned long serial;
            int send_event;
            void *display;
            unsigned long window;
            unsigned long message_type;
            int format;
            XClientMessageData data;
        };

        union XEvent
        {
            XClientMessageEvent client_message;
            long padding[24];
        };
    }// namespace

    /**
     * @brief 请求显示 Linux 原生系统菜单。
     * @param window Qt 窗口。
     * @param native_window_id 原生窗口句柄。
     * @param global_pos 菜单弹出位置(逻辑全局坐标)。
     * @return 请求已发送返回 true,当前会话不支持或请求失败返回 false。
     */
    bool LinuxSystemMenu::show(QWindow *window, WId native_window_id, const QPoint &global_pos)
    {
        if (!window)
        {
            return false;
        }
        if (isX11Platform())
        {
            return showX11(window, native_window_id, global_pos);
        }
        if (isWaylandPlatform())
        {
            return showWayland(window, global_pos);
        }
        return false;
    }

    /**
     * @brief 通过 X11 的 _GTK_SHOW_WINDOW_MENU ClientMessage 请求菜单。
     * @param window Qt 窗口,用于获取设备像素比。
     * @param native_window_id 原生 X11 窗口句柄。
     * @param global_pos 菜单弹出位置(逻辑全局坐标)。
     * @return 请求已发送返回 true,否则返回 false。
     */
    bool LinuxSystemMenu::showX11(QWindow *window, WId native_window_id, const QPoint &global_pos)
    {
#if QT_VERSION < QT_VERSION_CHECK(6, 2, 0)
        Q_UNUSED(window)
        Q_UNUSED(native_window_id)
        Q_UNUSED(global_pos)
        return false;
#else
        if (!native_window_id || !qGuiApp)
        {
            return false;
        }
        auto *x11_application = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        if (!x11_application || !x11_application->display())
        {
            return false;
        }

        const auto &api = x11Api();
        if (!api.isValid())
        {
            return false;
        }

        void *display = reinterpret_cast<void *>(x11_application->display());
        const unsigned long atom = api.x_intern_atom(display, "_GTK_SHOW_WINDOW_MENU", kFalse);
        const unsigned long root_window = api.x_default_root_window(display);
        if (!atom || !root_window)
        {
            return false;
        }

        XEvent event{};
        event.client_message.type = kClientMessage;
        event.client_message.window = static_cast<unsigned long>(native_window_id);
        event.client_message.message_type = atom;
        event.client_message.format = 32;
        const qreal device_pixel_ratio = window->devicePixelRatio();
        event.client_message.data.longs[0] = kButton3;
        event.client_message.data.longs[1] = qRound(global_pos.x() * device_pixel_ratio);
        event.client_message.data.longs[2] = qRound(global_pos.y() * device_pixel_ratio);

        const int sent = api.x_send_event(display, root_window, kFalse, kSubstructureRedirectMask | kSubstructureNotifyMask, &event);
        api.x_flush(display);
        return sent != 0;
#endif
    }

    /**
     * @brief 通过 xdg_toplevel.show_window_menu 请求 Wayland 菜单。
     * @param window Qt 窗口,用于获取 xdg_toplevel 和局部坐标。
     * @param global_pos 菜单弹出位置(逻辑全局坐标)。
     * @return 请求已发送返回 true,否则返回 false。
     */
    bool LinuxSystemMenu::showWayland(QWindow *window, const QPoint &global_pos)
    {
#if QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
        Q_UNUSED(window)
        Q_UNUSED(global_pos)
        return false;
#else
        if (!qGuiApp)
        {
            return false;
        }
        auto *wayland_application = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!wayland_application)
        {
            return false;
        }
        const uint32_t serial = wayland_application->lastInputSerial();
        auto *seat = wayland_application->lastInputSeat();
        if (!serial || !seat)
        {
            return false;
        }

        QPlatformNativeInterface *native_interface = QGuiApplication::platformNativeInterface();
        if (!native_interface)
        {
            return false;
        }
        auto *xdg_toplevel = native_interface->nativeResourceForWindow(QByteArrayLiteral("xdg_toplevel"), window);
        if (!xdg_toplevel)
        {
            return false;
        }

        const auto &api = waylandApi();
        if (!api.isValid())
        {
            return false;
        }
        auto *proxy = static_cast<wl_proxy *>(xdg_toplevel);
        const int version = api.wl_proxy_get_version(proxy);
        if (version < 1)
        {
            return false;
        }
        const QPoint local_pos = window->mapFromGlobal(global_pos);
        api.wl_proxy_marshal_flags(proxy, kXdgToplevelShowWindowMenu, nullptr, static_cast<uint32_t>(version), 0, seat, serial, local_pos.x(), local_pos.y());
        if (auto *display = wayland_application->display())
        {
            api.wl_display_flush(display);
        }
        return true;
#endif
    }
}// namespace HandyWindow::Internal
