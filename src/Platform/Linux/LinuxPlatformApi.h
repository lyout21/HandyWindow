#pragma once

#include <QtGlobal>

#include <cstdint>

struct wl_display;
struct wl_proxy;

namespace HandyWindow::Internal
{
    /**
     * @brief Linux X11 运行时 API 的最小函数表。
     */
    struct LinuxX11Api {
        using XInternAtomFn = unsigned long (*)(void *display, const char *atom_name, int only_if_exists);
        using XSendEventFn = int (*)(void *display, unsigned long window, int propagate, long event_mask, void *event);
        using XFlushFn = int (*)(void *display);
        using XDefaultRootWindowFn = unsigned long (*)(void *display);

        XInternAtomFn x_intern_atom = nullptr;
        XSendEventFn x_send_event = nullptr;
        XFlushFn x_flush = nullptr;
        XDefaultRootWindowFn x_default_root_window = nullptr;

        /**
         * @brief 判断 X11 函数表是否完整。
         * @return 函数全部解析成功返回 true。
         */
        bool isValid() const
        {
            return x_intern_atom && x_send_event && x_flush && x_default_root_window;
        }
    };

    /**
     * @brief Linux Wayland 运行时 API 的最小函数表。
     */
    struct LinuxWaylandApi {
        using WlDisplayFlushFn = int (*)(wl_display *display);
        using WlProxyMarshalFlagsFn = void *(*) (wl_proxy * proxy, uint32_t opcode, const void *interface_ptr, uint32_t version, uint32_t flags, ...);
        using WlProxyGetVersionFn = int (*)(wl_proxy *proxy);

        WlDisplayFlushFn wl_display_flush = nullptr;
        WlProxyMarshalFlagsFn wl_proxy_marshal_flags = nullptr;
        WlProxyGetVersionFn wl_proxy_get_version = nullptr;

        /**
         * @brief 判断 Wayland 函数表是否完整。
         * @return 函数全部解析成功返回 true。
         */
        bool isValid() const
        {
            return wl_display_flush && wl_proxy_marshal_flags && wl_proxy_get_version;
        }
    };

    /**
     * @brief 判断当前 Qt 平台是否为 X11。
     * @return XCB 平台返回 true。
     */
    bool isX11Platform();

    /**
     * @brief 判断当前 Qt 平台是否为 Wayland。
     * @return Wayland 平台返回 true。
     */
    bool isWaylandPlatform();

    /**
     * @brief 获取懒加载的 X11 API 函数表。
     * @return X11 API 函数表。
     */
    const LinuxX11Api &x11Api();

    /**
     * @brief 获取懒加载的 Wayland API 函数表。
     * @return Wayland API 函数表。
     */
    const LinuxWaylandApi &waylandApi();
}// namespace HandyWindow::Internal
