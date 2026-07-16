#include "LinuxPlatformApi.h"

#include <QGuiApplication>
#include <QLibrary>
#include <QStringList>

namespace HandyWindow::Internal
{
    namespace
    {
        QLibrary &x11Library()
        {
            static QLibrary library;
            return library;
        }

        QLibrary &waylandLibrary()
        {
            static QLibrary library;
            return library;
        }

        bool loadLibrary(QLibrary &library, const QStringList &names)
        {
            for (const QString &name: names)
            {
                library.setFileName(name);
                if (library.load())
                {
                    return true;
                }
            }
            return false;
        }
    }// namespace

    /**
     * @brief 判断当前 Qt 平台是否为 X11。
     * @return XCB 平台返回 true。
     */
    bool isX11Platform()
    {
        return QGuiApplication::platformName().startsWith(QStringLiteral("xcb"), Qt::CaseInsensitive);
    }

    /**
     * @brief 判断当前 Qt 平台是否为 Wayland。
     * @return Wayland 平台返回 true。
     */
    bool isWaylandPlatform()
    {
        return QGuiApplication::platformName().startsWith(QStringLiteral("wayland"), Qt::CaseInsensitive);
    }

    /**
     * @brief 获取懒加载的 X11 API 函数表。
     * @return X11 API 函数表。
     */
    const LinuxX11Api &x11Api()
    {
        static LinuxX11Api api;
        static bool initialized = false;
        if (initialized || !isX11Platform())
        {
            return api;
        }
        initialized = true;

        QLibrary &library = x11Library();
        if (!loadLibrary(library, {QStringLiteral("libX11.so.6"), QStringLiteral("libX11.so")}))
        {
            return api;
        }
        api.x_intern_atom = reinterpret_cast<LinuxX11Api::XInternAtomFn>(library.resolve("XInternAtom"));
        api.x_send_event = reinterpret_cast<LinuxX11Api::XSendEventFn>(library.resolve("XSendEvent"));
        api.x_flush = reinterpret_cast<LinuxX11Api::XFlushFn>(library.resolve("XFlush"));
        api.x_default_root_window = reinterpret_cast<LinuxX11Api::XDefaultRootWindowFn>(library.resolve("XDefaultRootWindow"));
        return api;
    }

    /**
     * @brief 获取懒加载的 Wayland API 函数表。
     * @return Wayland API 函数表。
     */
    const LinuxWaylandApi &waylandApi()
    {
        static LinuxWaylandApi api;
        static bool initialized = false;
        if (initialized || !isWaylandPlatform())
        {
            return api;
        }
        initialized = true;

        QLibrary &library = waylandLibrary();
        if (!loadLibrary(library, {QStringLiteral("libwayland-client.so"), QStringLiteral("libwayland-client.so.0")}))
        {
            return api;
        }
        api.wl_display_flush = reinterpret_cast<LinuxWaylandApi::WlDisplayFlushFn>(library.resolve("wl_display_flush"));
        api.wl_proxy_marshal_flags = reinterpret_cast<LinuxWaylandApi::WlProxyMarshalFlagsFn>(library.resolve("wl_proxy_marshal_flags"));
        api.wl_proxy_get_version = reinterpret_cast<LinuxWaylandApi::WlProxyGetVersionFn>(library.resolve("wl_proxy_get_version"));
        return api;
    }
}// namespace HandyWindow::Internal
