#include "LinuxWindowContext.h"

#include <QByteArray>
#include <QGuiApplication>
#include <QProcessEnvironment>
#include <QWindow>

#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
    #include <qpa/qplatformnativeinterface.h>
#endif

namespace HandyWindow::Internal
{
    namespace
    {
        /**
         * @brief 读取指定环境变量并返回小写形式,便于不区分大小写的比较。
         * @param name 环境变量名(ASCII)。
         * @return 环境变量值的小写形式,未设置时返回空字符串。
         */
        QString lowercaseFromEnv(const char *name)
        {
            const auto env = QProcessEnvironment::systemEnvironment();
            return env.value(QString::fromLatin1(name)).toLower();
        }
    }// namespace

    /**
     * @brief 使用给定的窗口项代理构造 Linux 上下文。
     * @param item_delegate 窗口项代理(取得所有权)。
     * @param parent Qt 父对象。
     */
    LinuxWindowContext::LinuxWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate, QObject *parent)
        : QtWindowContext(std::move(item_delegate), parent)
    {
    }

    /**
     * @brief 查询 Linux 平台特有属性。
     * @param key 属性键名。
     * @return 属性值,未识别的键交回父类。
     */
    QVariant LinuxWindowContext::windowAttribute(const QString &key) const
    {
        if (key == QStringLiteral("window-system"))
        {
            return QGuiApplication::platformName();
        }
        if (key == QStringLiteral("manual-position-fallback"))
        {
            return !isWaylandSession();
        }
        if (key == QStringLiteral("desktop"))
        {
            return detectDesktop();
        }
        if (key == QStringLiteral("compositor"))
        {
            return detectCompositor();
        }
        if (key == QStringLiteral("session-type"))
        {
            return detectSessionType();
        }
        if (key == QStringLiteral("x11-shadow") || key == QStringLiteral("gtk-frame-extents"))
        {
            return QVariant::fromValue(gtk_frame_extents_);
        }
        return QtWindowContext::windowAttribute(key);
    }

    /**
     * @brief 设置 Linux 平台特有属性。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool LinuxWindowContext::setWindowAttribute(const QString &key, const QVariant &value)
    {
        if ((key == QStringLiteral("x11-shadow") || key == QStringLiteral("gtk-frame-extents")) && value.canConvert<QMargins>())
        {
            const QMargins margins = value.value<QMargins>();
            if (!isX11Session())
            {
                gtk_frame_extents_ = margins;
                gtk_frame_extents_set_ = true;
                return false;
            }
            if (!applyGtkFrameExtents(margins))
            {
                return false;
            }
            gtk_frame_extents_ = margins;
            gtk_frame_extents_set_ = true;
            return true;
        }
        return QtWindowContext::setWindowAttribute(key, value);
    }

    /**
     * @brief 显示系统菜单:Wayland 下优先尝试合成器协议,失败则回退到 Qt 实现。
     * @param global_pos 菜单弹出位置(屏幕全局坐标)。
     */
    void LinuxWindowContext::showSystemMenu(const QPoint &global_pos)
    {
        if (isWaylandSession() && requestWaylandWindowMenu(global_pos))
        {
            return;
        }
        QtWindowContext::showSystemMenu(global_pos);
    }

    /**
     * @brief Wayland 会话下禁止手动移动/拉伸,避免与合成器冲突。
     * @return Wayland 下返回 false,其它情况返回 true。
     */
    bool LinuxWindowContext::allowManualMoveResize() const
    {
        return !isWaylandSession();
    }

    /**
     * @brief 探测当前桌面环境名称(如 gnome/kde/xfce)。
     * @return 桌面环境名称(小写)。
     */
    QString LinuxWindowContext::detectDesktop() const
    {
        const auto env = QProcessEnvironment::systemEnvironment();
        QString value = env.value(QStringLiteral("XDG_CURRENT_DESKTOP"));
        if (value.isEmpty())
        {
            value = env.value(QStringLiteral("DESKTOP_SESSION"));
        }
        return value.toLower();
    }

    /**
     * @brief 推断当前合成器名称。
     * @return 合成器名称,无法识别时返回 "unknown"。
     */
    QString LinuxWindowContext::detectCompositor() const
    {
        // 通过环境变量探测常见合成器。避免依赖 D-Bus,以减少额外的运行时依赖。
        const auto env = QProcessEnvironment::systemEnvironment();
        if (env.contains(QStringLiteral("HYPRLAND_INSTANCE_SIGNATURE")))
        {
            return QStringLiteral("hyprland");
        }
        if (env.contains(QStringLiteral("SWAYSOCK")))
        {
            return QStringLiteral("sway");
        }
        if (env.contains(QStringLiteral("WAYFIRE_CONFIG_FILE")))
        {
            return QStringLiteral("wayfire");
        }
        const QString desktop = detectDesktop();
        if (desktop.contains(QStringLiteral("gnome")))
        {
            return QStringLiteral("mutter");
        }
        if (desktop.contains(QStringLiteral("kde")))
        {
            return QStringLiteral("kwin");
        }
        if (desktop.contains(QStringLiteral("xfce")))
        {
            return QStringLiteral("xfwm");
        }
        return QStringLiteral("unknown");
    }

    /**
     * @brief 推断当前会话类型(wayland/x11)。
     * @return 会话类型字符串。
     */
    QString LinuxWindowContext::detectSessionType() const
    {
        const QString explicit_type = lowercaseFromEnv("XDG_SESSION_TYPE");
        if (!explicit_type.isEmpty())
        {
            return explicit_type;
        }
        return isWaylandSession() ? QStringLiteral("wayland") : QStringLiteral("x11");
    }

    /**
     * @brief 判断当前是否运行在 Wayland 会话中。
     * @return 是返回 true,否则返回 false。
     */
    bool LinuxWindowContext::isWaylandSession() const
    {
        return QGuiApplication::platformName().contains(QStringLiteral("wayland"), Qt::CaseInsensitive);
    }

    /**
     * @brief 判断当前是否运行在 X11 会话中。
     * @return 是返回 true,否则返回 false。
     */
    bool LinuxWindowContext::isX11Session() const
    {
        const QString platform = QGuiApplication::platformName();
        return platform.contains(QStringLiteral("xcb"), Qt::CaseInsensitive) || platform.contains(QStringLiteral("x11"), Qt::CaseInsensitive);
    }

    /**
     * @brief 在 X11 上设置 _GTK_FRAME_EXTENTS 属性(占位实现)。
     * @param margins 需要写入的帧外延边距(逻辑像素)。
     * @return 应用成功返回 true,占位实现始终返回 false。
     */
    bool LinuxWindowContext::applyGtkFrameExtents(const QMargins &margins)
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
        if (!window())
        {
            return false;
        }
        QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
        if (!native)
        {
            return false;
        }
        auto *connection = native->nativeResourceForIntegration(QByteArrayLiteral("connection"));
        if (!connection)
        {
            return false;
        }
        auto *xcb_window = native->nativeResourceForWindow(QByteArrayLiteral("window"), window());
        if (!xcb_window)
        {
            return false;
        }
        Q_UNUSED(margins)
        // TODO(linux): 等构建系统拉入 <xcb/xcb.h> 后,用真实实现替换该占位:
        //   1. xcb_intern_atom("_GTK_FRAME_EXTENTS")
        //   2. xcb_change_property,把 4 个 CARDINAL 值(L/R/T/B)写到顶层窗口
        // 当前返回 false,既保留通过 windowAttribute() 读到的缓存值,
        // 又向写入方明确表示尚未生效。
        return false;
#else
        Q_UNUSED(margins)
        return false;
#endif
    }

    /**
     * @brief 通过 Wayland 协议请求合成器弹出窗口菜单(占位实现)。
     * @param global_pos 菜单弹出位置(屏幕全局坐标)。
     * @return 成功请求返回 true,占位实现始终返回 false。
     */
    bool LinuxWindowContext::requestWaylandWindowMenu(const QPoint &global_pos)
    {
        Q_UNUSED(global_pos)
        // TODO(linux): 通过 wl_proxy 绑定 xdg_toplevel.show_window_menu。
        // 调用需要最近一次按键事件的 wl_seat 与 serial,二者可通过
        // QPlatformNativeInterface::nativeResourceForWindow("compositor" / "surface")
        // 配合 Qt 私有的 Wayland 头文件获取。
        // 在该依赖加入之前,直接返回 "未处理",让调用方回退到
        // Widgets 层的可移植 QMenu。
        return false;
    }
}// namespace HandyWindow::Internal
