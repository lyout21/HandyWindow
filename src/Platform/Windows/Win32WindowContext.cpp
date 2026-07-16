#include "Win32WindowContext.h"

#include "Core/WindowDelegate.h"
#include "Win32NonClientEventHelper.h"
#include "Win32SystemMenu.h"

#include <QCoreApplication>
#include <QEvent>
#include <QScreen>
#include <QWindow>

#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cwchar>

namespace HandyWindow::Internal
{
    namespace
    {
        constexpr int kMaximumWindowSize = 16777215;

        /**
         * @brief 将 Qt 逻辑窗口尺寸转换为当前 Win32 窗口的原生跟踪尺寸。
         * @param window Qt 窗口,提供逻辑尺寸与 DPI 信息。
         * @param native_window 原生窗口句柄。
         * @param logical_size Qt 窗口逻辑尺寸。
         * @return 包含当前非客户区边框的原生窗口尺寸,失败时返回空尺寸。
         */
        QSize nativeWindowSize(QWindow *window, HWND native_window, const QSize &logical_size)
        {
            if (!window || !native_window || logical_size.width() < 0 || logical_size.height() < 0)
            {
                return {};
            }

            RECT window_rect{};
            RECT client_rect{};
            POINT client_origin{0, 0};
            if (!GetWindowRect(native_window, &window_rect) || !GetClientRect(native_window, &client_rect) || !ClientToScreen(native_window, &client_origin))
            {
                return {};
            }

            const qreal scale = window->devicePixelRatio();
            const int client_width = qRound(logical_size.width() * scale);
            const int client_height = qRound(logical_size.height() * scale);
            const int frame_left = client_origin.x - window_rect.left;
            const int frame_top = client_origin.y - window_rect.top;
            const int frame_right = window_rect.right - (client_origin.x + (client_rect.right - client_rect.left));
            const int frame_bottom = window_rect.bottom - (client_origin.y + (client_rect.bottom - client_rect.top));
            return QSize(client_width + frame_left + frame_right, client_height + frame_top + frame_bottom);
        }

        // Windows 功能门控。运行时探测一次系统版本,后续调用可短路
        // 那些在旧系统上会每帧失败的 DwmSetWindowAttribute。
        /**
         * @brief 返回 Windows 构建号(运行期延迟初始化并缓存)。
         * @return Windows 构建号,失败时返回 0。
         */
        DWORD windowsBuildNumber()
        {
            using RtlGetVersionFn = LONG(WINAPI *)(LPOSVERSIONINFOEXW);
            static const DWORD build = []() -> DWORD {
                if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll"))
                {
                    if (auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion")))
                    {
                        OSVERSIONINFOEXW info{};
                        info.dwOSVersionInfoSize = sizeof(info);
                        if (fn(&info) == 0)
                        {
                            return info.dwBuildNumber;
                        }
                    }
                }
                return 0;
            }();
            return build;
        }

        /**
         * @brief 判断系统是否支持 DWMWA_USE_IMMERSIVE_DARK_MODE。
         * @return 支持返回 true,否则返回 false。
         */
        bool isImmersiveDarkModeSupported()
        {
            // Windows 10 1809 (Build 17763) 起提供 DWMWA_USE_IMMERSIVE_DARK_MODE。
            return windowsBuildNumber() >= 17763;
        }

        /**
         * @brief 判断系统是否为 Windows 11 或更新版本。
         * @return 是返回 true,否则返回 false。
         */
        bool isWin11OrGreater()
        {
            // Windows 11 首个正式版本为 Build 22000。
            return windowsBuildNumber() >= 22000;
        }

        /**
         * @brief 判断系统是否支持 Mica 背景(DWMWA_SYSTEMBACKDROP_TYPE)。
         * @return 支持返回 true,否则返回 false。
         */
        bool isMicaSupported()
        {
            // Windows 11 21H2 (Build 22000) 起提供 DWMWA_SYSTEMBACKDROP_TYPE。
            return windowsBuildNumber() >= 22000;
        }

        /**
         * @brief 判断系统是否支持 Mica Alt(Tabbed)背景。
         * @return 支持返回 true,否则返回 false。
         */
        bool isMicaAltSupported()
        {
            // Tabbed (Mica Alt) 背景在 22H2 (Build 22621) 落地。
            return windowsBuildNumber() >= 22621;
        }

        /**
         * @brief 判断系统是否支持 Acrylic 背景。
         * @return 支持返回 true,否则返回 false。
         */
        bool isAcrylicBackdropSupported()
        {
            return windowsBuildNumber() >= 22000;
        }

        /**
         * @brief 检测当前显示器上是否存在自动隐藏的任务栏,并返回其所在边。
         * @param window 关联窗口,用于定位所在显示器。
         * @return ABE_* 枚举值;无自动隐藏任务栏时返回 -1。
         */
        int autoHideTaskbarEdge(HWND window)
        {
            APPBARDATA state_data{};
            state_data.cbSize = sizeof(state_data);
            if (!(SHAppBarMessage(ABM_GETSTATE, &state_data) & ABS_AUTOHIDE))
            {
                return -1;
            }

            MONITORINFO monitor_info{};
            monitor_info.cbSize = sizeof(monitor_info);
            if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor_info))
            {
                return -1;
            }

            for (UINT edge: {ABE_TOP, ABE_BOTTOM, ABE_LEFT, ABE_RIGHT})
            {
                APPBARDATA edge_data{};
                edge_data.cbSize = sizeof(edge_data);
                edge_data.uEdge = edge;
                edge_data.rc = monitor_info.rcMonitor;
                if (SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &edge_data))
                {
                    return static_cast<int>(edge);
                }
            }

            APPBARDATA taskbar_data{};
            taskbar_data.cbSize = sizeof(taskbar_data);
            taskbar_data.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
            if (taskbar_data.hWnd && MonitorFromWindow(taskbar_data.hWnd, MONITOR_DEFAULTTOPRIMARY) == MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) && SHAppBarMessage(ABM_GETTASKBARPOS, &taskbar_data))
            {
                return static_cast<int>(taskbar_data.uEdge);
            }
            return -1;
        }

        /**
         * @brief 为最大化时的客户区在自动隐藏任务栏所在边收缩 2px,
         *        以避免覆盖任务栏使其无法弹出。
         * @param window 关联窗口。
         * @param rect 待调整的客户区矩形(输入/输出)。
         */
        void applyAutoHideTaskbarInset(HWND window, RECT *rect)
        {
            if (!rect)
            {
                return;
            }
            constexpr LONG kAutoHideTaskbarThickness = 2;
            switch (autoHideTaskbarEdge(window))
            {
                case ABE_TOP:
                    rect->top += kAutoHideTaskbarThickness;
                    break;
                case ABE_BOTTOM:
                    rect->bottom -= kAutoHideTaskbarThickness;
                    break;
                case ABE_LEFT:
                    rect->left += kAutoHideTaskbarThickness;
                    break;
                case ABE_RIGHT:
                    rect->right -= kAutoHideTaskbarThickness;
                    break;
                default:
                    break;
            }
        }

        /**
         * @brief 将 HitTestResult 映射为 Win32 NC 命中测试常量。
         * @param result 内部命中测试结果。
         * @return 对应的 HT* 常量。
         */
        LRESULT toNativeHitTest(HitTestResult result)
        {
            switch (result)
            {
                case HitTestResult::Caption:
                    return HTCAPTION;
                case HitTestResult::SystemMenu:
                    return HTSYSMENU;
                case HitTestResult::MinimizeButton:
                    return HTMINBUTTON;
                case HitTestResult::MaximizeButton:
                    return HTMAXBUTTON;
                case HitTestResult::CloseButton:
                    return HTCLOSE;
                case HitTestResult::HelpButton:
                    return HTHELP;
                case HitTestResult::Left:
                    return HTLEFT;
                case HitTestResult::Top:
                    return HTTOP;
                case HitTestResult::Right:
                    return HTRIGHT;
                case HitTestResult::Bottom:
                    return HTBOTTOM;
                case HitTestResult::TopLeft:
                    return HTTOPLEFT;
                case HitTestResult::TopRight:
                    return HTTOPRIGHT;
                case HitTestResult::BottomLeft:
                    return HTBOTTOMLEFT;
                case HitTestResult::BottomRight:
                    return HTBOTTOMRIGHT;
                case HitTestResult::Client:
                default:
                    return HTCLIENT;
            }
        }

        /**
         * @brief 把 Qt::Edges 组合映射为相应的 HitTestResult。
         * @param edges 边缘组合。
         * @return 对应的 HitTestResult 枚举。
         */
        HitTestResult edgesToHitTest(Qt::Edges edges)
        {
            if (edges == (Qt::LeftEdge | Qt::TopEdge))
            {
                return HitTestResult::TopLeft;
            }
            if (edges == (Qt::RightEdge | Qt::TopEdge))
            {
                return HitTestResult::TopRight;
            }
            if (edges == (Qt::LeftEdge | Qt::BottomEdge))
            {
                return HitTestResult::BottomLeft;
            }
            if (edges == (Qt::RightEdge | Qt::BottomEdge))
            {
                return HitTestResult::BottomRight;
            }
            if (edges.testFlag(Qt::LeftEdge))
            {
                return HitTestResult::Left;
            }
            if (edges.testFlag(Qt::RightEdge))
            {
                return HitTestResult::Right;
            }
            if (edges.testFlag(Qt::TopEdge))
            {
                return HitTestResult::Top;
            }
            if (edges.testFlag(Qt::BottomEdge))
            {
                return HitTestResult::Bottom;
            }
            return HitTestResult::Client;
        }
    }// namespace

    /**
     * @brief 使用给定的窗口项代理构造 Win32 上下文。
     * @param item_delegate 窗口项代理(取得所有权)。
     * @param parent Qt 父对象。
     */
    Win32WindowContext::Win32WindowContext(std::unique_ptr<WindowDelegate> item_delegate, QObject *parent)
        : WindowContext(std::move(item_delegate), parent)
    {
    }

    /**
     * @brief 析构,并触发平台层清理。
     */
    Win32WindowContext::~Win32WindowContext()
    {
        teardownPlatform();
    }

    /**
     * @brief 查询 Windows 平台特有属性,如边框厚度、Mica/Acrylic、额外边距等。
     * @param key 属性键名。
     * @return 属性值,未识别的键返回无效 QVariant。
     */
    QVariant Win32WindowContext::windowAttribute(const QString &key) const
    {
        if (key == QStringLiteral("border-thickness"))
        {
            return borderThickness();
        }
        if (key == QStringLiteral("caption-height"))
        {
            return captionHeight();
        }
        if (key == QStringLiteral("dark-mode"))
        {
            return dark_mode_;
        }
        if (key == QStringLiteral("extra-margins"))
        {
            return QVariant::fromValue(extra_margins_);
        }
        if (key == QStringLiteral("mica") || key == QStringLiteral("mica-alt") || key == QStringLiteral("acrylic-material") || key == QStringLiteral("dwm-blur"))
        {
            return active_material_ == key;
        }
        return WindowContext::windowAttribute(key);
    }

    /**
     * @brief 设置 Windows 平台特有属性,并在成功时缓存到内部状态。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool Win32WindowContext::setWindowAttribute(const QString &key, const QVariant &value)
    {
        if (key == QStringLiteral("border-thickness") || key == QStringLiteral("caption-height"))
        {
            return false;
        }
        if (key == QStringLiteral("dark-mode") && value.canConvert<bool>())
        {
            const bool enabled = value.toBool();
            if (!applyDarkMode(enabled))
            {
                return false;
            }
            dark_mode_ = enabled;
            dark_mode_set_ = true;
            return true;
        }
        if (key == QStringLiteral("extra-margins") && value.canConvert<QMargins>())
        {
            const QMargins margins = value.value<QMargins>();
            if (!applyExtraMargins(margins))
            {
                return false;
            }
            extra_margins_ = margins;
            extra_margins_set_ = true;
            return true;
        }
        if ((key == QStringLiteral("mica") || key == QStringLiteral("mica-alt") || key == QStringLiteral("acrylic-material") || key == QStringLiteral("dwm-blur")) && value.canConvert<bool>())
        {
            const bool enabled = value.toBool();
            bool applied = false;
            if (key == QStringLiteral("dwm-blur"))
            {
                applied = applyBlur(enabled);
            }
            else
            {
                const int type = !enabled ? 1 : key == QStringLiteral("mica")       ? 2
                                        : key == QStringLiteral("acrylic-material") ? 3
                                                                                    : 4;
                applied = applyBackdrop(type);
            }
            if (!applied)
            {
                return false;
            }
            active_material_ = enabled ? key : QString();
            return true;
        }
        return false;
    }

    /**
     * @brief 弹出 Windows 原生系统菜单。
     * @param global_pos 弹出位置(逻辑全局坐标)。
     */
    void Win32WindowContext::showSystemMenu(const QPoint &global_pos)
    {
        showNativeSystemMenu(logicalToNativeGlobal(global_pos));
    }

    /**
     * @brief 在原生屏幕坐标下显示原生系统菜单。
     * @param native_global_pos 原生屏幕坐标。
     */
    void Win32WindowContext::showNativeSystemMenu(const QPoint &native_global_pos)
    {
        const bool can_minimize = window() && window()->flags().testFlag(Qt::WindowMinimizeButtonHint);
        const bool can_resize = canResize(Qt::LeftEdge | Qt::RightEdge) || canResize(Qt::TopEdge | Qt::BottomEdge);
        Win32SystemMenu::show(hook_.window(), native_global_pos, can_resize, canMaximize(), can_minimize);
    }

    /**
     * @brief 将窗口提升为前台并请求系统级激活。
     */
    void Win32WindowContext::activateWindow()
    {
        WindowContext::activateWindow();
        if (HWND native_window = hook_.window())
        {
            // 非前台进程常被系统的前台锁拒绝。先放开本进程的前台权限,
            // 若 SetForegroundWindow 仍失败,则用任务栏闪烁兜底提示用户。
            AllowSetForegroundWindow(ASFW_ANY);
            if (!SetForegroundWindow(native_window))
            {
                FLASHWINFO flash{sizeof(FLASHWINFO), native_window, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0};
                FlashWindowEx(&flash);
            }
        }
    }

    /**
     * @brief 安装事件过滤器与原生事件过滤器,绑定原生窗口。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool Win32WindowContext::attachToPlatform()
    {
        if (!window() || !hostObject() || !QCoreApplication::instance())
        {
            return false;
        }
        hostObject()->installEventFilter(this);
        QCoreApplication::instance()->installNativeEventFilter(this);
        if (bindNativeWindow())
        {
            return true;
        }

        QCoreApplication::instance()->removeNativeEventFilter(this);
        hostObject()->removeEventFilter(this);
        return false;
    }

    /**
     * @brief 卸载事件过滤器、还原窗口风格、卸载窗口过程钩子。
     */
    void Win32WindowContext::teardownPlatform()
    {
        tracking_caption_button_ = false;
        if (QCoreApplication::instance())
        {
            QCoreApplication::instance()->removeNativeEventFilter(this);
        }
        if (hostObject())
        {
            hostObject()->removeEventFilter(this);
        }
        restoreNativeWindowStyle();
        hook_.uninstall();
    }

    /**
     * @brief 监听 WinIdChange,在原生窗口变化时重新绑定钩子。
     * @param watched 事件接收对象。
     * @param event 事件指针。
     * @return 已吸收事件返回 true,否则交回父类。
     */
    bool Win32WindowContext::eventFilter(QObject *watched, QEvent *event)
    {
        if (watched == hostObject() && event->type() == QEvent::WinIdChange)
        {
            refreshWindow();
            const auto current_window = reinterpret_cast<HWND>(itemDelegate()->nativeWindowId());
            if (current_window != hook_.window())
            {
                restoreNativeWindowStyle();
                hook_.uninstall();
                if (current_window)
                {
                    bindNativeWindow();
                }
            }
        }
        return WindowContext::eventFilter(watched, event);
    }

    /**
     * @brief 拦截 WM_NCCALCSIZE 以裁剪非客户区,并按需调用 DwmFlush 减少撕裂。
     * @param event_type 原生事件类型字符串。
     * @param message 原生消息指针(MSG*)。
     * @param result 原生过程的返回值出参。
     * @return 已处理 NCCALCSIZE 返回 true,否则返回 false。
     */
    bool Win32WindowContext::nativeEventFilter(const QByteArray &event_type, void *message, NativeEventResult *result)
    {
        Q_UNUSED(event_type)
        if (!message || !result)
        {
            return false;
        }

        const auto native_message = static_cast<const MSG *>(message);
        if (native_message->hwnd != hook_.window() || native_message->message != WM_NCCALCSIZE)
        {
            return false;
        }

        const auto surface_type = window() ? window()->surfaceType() : QSurface::RasterSurface;
        // 仅在交互式 size/move 循环中刷新 DWM:实时拖拽是肉眼可见
        // 撕裂复现的唯一场景;而 SWP_FRAMECHANGED / 显示拓扑变化
        // 引发的 NCCALCSIZE 高频流量会阻塞渲染线程。
        const bool flush_compositor = in_size_move_ && surface_type != QSurface::RasterSurface && surface_type != QSurface::OpenGLSurface && surface_type != QSurface::RasterGLSurface && surface_type != QSurface::OpenVGSurface;

        const bool uses_system_borders = usesSystemBorders();
        auto client_rect = native_message->wParam ? &reinterpret_cast<NCCALCSIZE_PARAMS *>(native_message->lParam)->rgrc[0] : reinterpret_cast<RECT *>(native_message->lParam);
        if (uses_system_borders)
        {
            const LONG original_top = client_rect->top;

            // Widgets 保留原生左、右、下三条拉伸边框。
            // Quick 把整窗都当作客户区,避免实时拉伸时透明的加速表面
            // 把这几条边框露出来。
            const LRESULT default_result = DefWindowProcW(native_message->hwnd, native_message->message, native_message->wParam, native_message->lParam);
            if (default_result != 0)
            {
                *result = default_result;
                return true;
            }
            client_rect->top = original_top;
        }

        const bool maximized = IsZoomed(native_message->hwnd);
        const bool full_screen = window() && window()->windowState() == Qt::WindowFullScreen;
        if (maximized && !full_screen)
        {
            const UINT dpi = GetDpiForWindow(native_message->hwnd);
            const LONG frame_x = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            const LONG frame_y = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            client_rect->top += frame_y;
            if (!uses_system_borders)
            {
                client_rect->left += frame_x;
                client_rect->right -= frame_x;
                client_rect->bottom -= frame_y;
            }
        }
        if (maximized || full_screen)
        {
            applyAutoHideTaskbarInset(native_message->hwnd, client_rect);
        }
        // Qt 会缓存这里的返回值用于计算框架边距。如果在全局原生事件过滤器中
        // 返回 WVR_REDRAW,Qt 会还原默认边距,因此这里仍然返回 0,
        // 并在 WM_WINDOWPOSCHANGING 中通过 SWP_NOCOPYBITS 抑制拷贝像素。
        *result = 0;
        if (flush_compositor)
        {
            BOOL composition_enabled = FALSE;
            if (SUCCEEDED(DwmIsCompositionEnabled(&composition_enabled)) && composition_enabled)
            {
                DwmFlush();
            }
        }
        return true;
    }

    /**
     * @brief 判断是否保留系统左右下边框(Widgets 模式默认保留)。
     * @return 保留返回 true,否则返回 false。
     */
    bool Win32WindowContext::usesSystemBorders() const
    {
        return hostObject() && hostObject()->isWidgetType();
    }

    /**
     * @brief 绑定原生窗口:修改风格、安装钩子、应用 DWM 边距。
     * @return 绑定成功返回 true,失败返回 false。
     */
    bool Win32WindowContext::bindNativeWindow()
    {
        tracking_caption_button_ = false;
        const auto native_window = window() ? reinterpret_cast<HWND>(itemDelegate()->nativeWindowId()) : nullptr;
        if (!native_window)
        {
            return false;
        }

        style_window_ = native_window;
        original_style_ = GetWindowLongPtrW(native_window, GWL_STYLE);
        LONG_PTR style = original_style_;
        style = (style | WS_CAPTION | WS_THICKFRAME) & ~WS_SYSMENU;
        if (window()->flags().testFlag(Qt::WindowMinimizeButtonHint))
        {
            style |= WS_MINIMIZEBOX;
        }
        if (window()->flags().testFlag(Qt::WindowMaximizeButtonHint))
        {
            style |= WS_MAXIMIZEBOX;
        }
        SetWindowLongPtrW(native_window, GWL_STYLE, style);
        if (!usesSystemBorders())
        {
            // 移除标准框架同时也会去掉它的阴影。借助一像素的 DWM 扩展
            // 把阴影找回来,且不会暴露拉伸边框。
            constexpr MARGINS kShadowMargins{1, 1, 1, 1};
            DwmExtendFrameIntoClientArea(native_window, &kShadowMargins);
        }
        // 非客户区计算被有意拆成两套机制,数据流如下:
        //   DispatchMessage
        //     → Win32WindowHook::windowProcedure (替换后的 wndproc)
        //       → 普通消息走 handleMessage 回调
        //       → WM_NCCALCSIZE 因 ForwardToOriginal 转发给 Qt 原始 wndproc
        //         → Qt 触发 nativeEventFilter,在那里裁剪非客户区
        // 之所以不收敛到 DispatchToCallback,是因为 Qt 需要先看到未被修改的
        // NCCALCSIZE 才能正确缓存帧边距;改动此处务必同步验证帧边距缓存。
        if (!hook_.install(native_window, [this](HWND native_window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled) {
                return handleMessage(native_window, message, w_param, l_param, handled);
            }))
        {
            restoreNativeWindowStyle();
            return false;
        }
        refreshFrame();
        return true;
    }

    /**
     * @brief 恢复 bindNativeWindow 修改前的窗口风格。
     */
    void Win32WindowContext::restoreNativeWindowStyle()
    {
        if (style_window_ && IsWindow(style_window_))
        {
            // 撤销 bindNativeWindow / applyExtraMargins 设置的 DWM 扩展帧,
            // 否则在不销毁原生窗口的解绑/重绑(WinIdChange)路径下,
            // 残留的扩展帧会在客户区留下一条玻璃边。
            constexpr MARGINS kZeroMargins{0, 0, 0, 0};
            DwmExtendFrameIntoClientArea(style_window_, &kZeroMargins);
            SetWindowLongPtrW(style_window_, GWL_STYLE, original_style_);
            SetWindowPos(style_window_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        style_window_ = nullptr;
        original_style_ = 0;
    }

    /**
     * @brief 重新应用所有缓存的窗口属性并强制刷新一次窗口框架。
     */
    void Win32WindowContext::refreshFrame()
    {
        if (!hook_.window())
        {
            return;
        }
        if (extra_margins_set_)
        {
            applyExtraMargins(extra_margins_);
        }
        else if (!usesSystemBorders())
        {
            // 重新应用 1px 阴影边距,以防主题/DPI 变化后 DWM 把它丢掉。
            constexpr MARGINS kShadowMargins{1, 1, 1, 1};
            DwmExtendFrameIntoClientArea(hook_.window(), &kShadowMargins);
        }
        if (dark_mode_set_)
        {
            applyDarkMode(dark_mode_);
        }
        if (active_material_ == QStringLiteral("dwm-blur"))
        {
            applyBlur(true);
        }
        else if (!active_material_.isEmpty())
        {
            const int type = active_material_ == QStringLiteral("mica")               ? 2
                             : active_material_ == QStringLiteral("acrylic-material") ? 3
                                                                                      : 4;
            applyBackdrop(type);
        }
        SetWindowPos(hook_.window(), nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        if (usesSystemBorders())
        {
            // 自定义 1px 顶部强调色描边位于客户区,框架刷新时必须重绘。
            InvalidateRect(hook_.window(), nullptr, FALSE);
        }
    }

    /**
     * @brief 窗口过程钩子的消息处理。
     * @param native_window 消息所属窗口。
     * @param message 消息号。
     * @param w_param WPARAM。
     * @param l_param LPARAM。
     * @param handled 出参,标记消息是否被本类处理。
     * @return 当 handled 为 true 时,作为消息处理结果返回。
     */
    LRESULT Win32WindowContext::handleMessage(HWND native_window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled)
    {
        switch (message)
        {
            case WM_NCHITTEST: {
                const QPoint native_pos(GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param));
                handled = true;
                return toNativeHitTest(nativeHitTest(native_pos));
            }
            case WM_NCACTIVATE:
                // 抑制 DWM 在激活状态切换时对原生标题栏的重绘。
                // 返回 TRUE 保留窗口装饰,避免一帧的闪烁。
                if (usesSystemBorders())
                {
                    InvalidateRect(native_window, nullptr, FALSE);
                }
                handled = true;
                return TRUE;
            case WM_NCPAINT:
                // 边框由 DWM(或我们自定义的顶部描边)绘制,
                // 旧式 NC paint 无需处理。
                handled = true;
                return 0;
            case WM_SETICON:
            case WM_SETTEXT: {
                // 标题或图标变化时,DWM 会重绘原生标题栏,
                // 在 Windows 10 上会导致旧标题栏闪一帧。
                // Windows 11 不存在该问题,且摘除 WS_VISIBLE 会干扰
                // UI Automation / 屏幕阅读器,故仅在 Win10 走此分支。
                // suppressing_title_flicker_ 防止重入(嵌套 SendMessage、
                // 无障碍回调等)时把窗口错误地遗留在不可见风格。
                if (isWin11OrGreater() || suppressing_title_flicker_)
                {
                    break;
                }
                const LONG_PTR style = GetWindowLongPtrW(native_window, GWL_STYLE);
                suppressing_title_flicker_ = true;
                SetWindowLongPtrW(native_window, GWL_STYLE, style & ~WS_VISIBLE);
                const LRESULT result = hook_.callOriginal(message, w_param, l_param);
                SetWindowLongPtrW(native_window, GWL_STYLE, style);
                suppressing_title_flicker_ = false;
                handled = true;
                return result;
            }
            case WM_GETMINMAXINFO: {
                if (auto *info = reinterpret_cast<MINMAXINFO *>(l_param))
                {
                    // Win32Context 保持原生窗口过程的控制权,只读取 QWindow
                    // 提供的逻辑尺寸并自行换算为包含当前非客户区的原生尺寸。
                    if (window())
                    {
                        const QSize minimum_size = nativeWindowSize(window(), native_window, window()->minimumSize());
                        if (minimum_size.width() > 0)
                        {
                            info->ptMinTrackSize.x = std::max(info->ptMinTrackSize.x, static_cast<LONG>(minimum_size.width()));
                        }
                        if (minimum_size.height() > 0)
                        {
                            info->ptMinTrackSize.y = std::max(info->ptMinTrackSize.y, static_cast<LONG>(minimum_size.height()));
                        }

                        const QSize maximum_size = window()->maximumSize();
                        const QSize native_maximum_size = nativeWindowSize(window(), native_window, maximum_size);
                        if (maximum_size.width() > 0 && maximum_size.width() < kMaximumWindowSize && native_maximum_size.width() > 0)
                        {
                            info->ptMaxTrackSize.x = info->ptMaxTrackSize.x > 0 ? std::min(info->ptMaxTrackSize.x, static_cast<LONG>(native_maximum_size.width())) : static_cast<LONG>(native_maximum_size.width());
                        }
                        if (maximum_size.height() > 0 && maximum_size.height() < kMaximumWindowSize && native_maximum_size.height() > 0)
                        {
                            info->ptMaxTrackSize.y = info->ptMaxTrackSize.y > 0 ? std::min(info->ptMaxTrackSize.y, static_cast<LONG>(native_maximum_size.height())) : static_cast<LONG>(native_maximum_size.height());
                        }
                    }

                    // 将最大化几何约束到所在显示器工作区,避免多显示器
                    // / 混合 DPI 下覆盖任务栏或欠缺一像素。
                    HMONITOR monitor = MonitorFromWindow(native_window, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO monitor_info{};
                    monitor_info.cbSize = sizeof(monitor_info);
                    if (monitor && GetMonitorInfoW(monitor, &monitor_info))
                    {
                        info->ptMaxPosition.x = monitor_info.rcWork.left - monitor_info.rcMonitor.left;
                        info->ptMaxPosition.y = monitor_info.rcWork.top - monitor_info.rcMonitor.top;
                        info->ptMaxSize.x = monitor_info.rcWork.right - monitor_info.rcWork.left;
                        info->ptMaxSize.y = monitor_info.rcWork.bottom - monitor_info.rcWork.top;
                    }
                }
                handled = true;
                return 0;
            }
            case WM_DPICHANGED: {
                if (const auto *suggested = reinterpret_cast<const RECT *>(l_param))
                {
                    SetWindowPos(native_window, nullptr,
                                 suggested->left, suggested->top,
                                 suggested->right - suggested->left,
                                 suggested->bottom - suggested->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                refreshFrame();
                handled = true;
                return 0;
            }
            case WM_THEMECHANGED:
            case WM_DWMCOMPOSITIONCHANGED:
            case WM_DISPLAYCHANGE:
                refreshFrame();
                break;
            case WM_SETTINGCHANGE:
                // ImmersiveColorSet 在用户切换明暗或强调色时触发。
                // 重新应用缓存属性,使框架跟随新系统主题,无需手动调用。
                if (l_param && std::wcscmp(reinterpret_cast<const wchar_t *>(l_param), L"ImmersiveColorSet") == 0)
                {
                    refreshFrame();
                }
                break;
            case WM_ENTERSIZEMOVE:
                in_size_move_ = true;
                break;
            case WM_EXITSIZEMOVE:
                in_size_move_ = false;
                break;
            case WM_PAINT:
                if (usesSystemBorders())
                {
                    // 让 Qt 的后备存储先冲刷,然后再在客户区顶部覆盖绘制
                    // 1px 强调色描边。
                    const LRESULT result = hook_.callOriginal(message, w_param, l_param);
                    paintTopBorder(native_window);
                    handled = true;
                    return result;
                }
                break;
            case WM_ACTIVATE:
                if (usesSystemBorders())
                {
                    InvalidateRect(native_window, nullptr, FALSE);
                }
                break;
            case WM_WINDOWPOSCHANGING: {
                auto window_pos = reinterpret_cast<WINDOWPOS *>(l_param);
                if (!usesSystemBorders() && window_pos && !(window_pos->flags & SWP_NOSIZE))
                {
                    window_pos->flags |= SWP_NOCOPYBITS;
                }
                break;
            }
            case WM_NCMOUSEMOVE:
                if (Win32NonClientEventHelper::isCaptionButtonHit(w_param))
                {
                    TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, native_window, 0};
                    TrackMouseEvent(&tracking);
                    tracking_caption_button_ = true;
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                }
                else if (tracking_caption_button_)
                {
                    tracking_caption_button_ = false;
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), WM_NCMOUSELEAVE, 0, 0);
                }
                break;
            case WM_NCMOUSELEAVE:
                if (tracking_caption_button_)
                {
                    tracking_caption_button_ = false;
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                }
                break;
            case WM_NCLBUTTONDOWN:
            case WM_NCLBUTTONDBLCLK:
                if (Win32NonClientEventHelper::isCaptionButtonHit(w_param))
                {
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                    handled = true;
                    return 0;
                }
                break;
            case WM_NCLBUTTONUP:
                if (Win32NonClientEventHelper::isCaptionButtonHit(w_param))
                {
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                    handled = true;
                    return 0;
                }
                break;
            case WM_NCRBUTTONDOWN:
            case WM_NCRBUTTONDBLCLK:
            case WM_NCMBUTTONDOWN:
            case WM_NCMBUTTONUP:
            case WM_NCMBUTTONDBLCLK:
            case WM_NCXBUTTONDOWN:
            case WM_NCXBUTTONUP:
            case WM_NCXBUTTONDBLCLK:
                if (Win32NonClientEventHelper::isCaptionButtonHit(w_param))
                {
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                    handled = true;
                    return 0;
                }
                break;
            case WM_NCRBUTTONUP:
                if (Win32NonClientEventHelper::isCaptionButtonHit(w_param))
                {
                    Win32NonClientEventHelper::forwardMouseMessage(hook_.window(), message, w_param, l_param);
                    handled = true;
                    return 0;
                }
                if (w_param == HTCAPTION || w_param == HTSYSMENU)
                {
                    showNativeSystemMenu(QPoint(GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)));
                    handled = true;
                    return 0;
                }
                break;
            case WM_POINTERDOWN:
            case WM_POINTERUP: {
                // 转发命中到系统按钮上的触摸/笔指针事件,以便客户端做出
                // 响应(例如波纹高亮、轻触关闭)。鼠标指针事件不走这里,
                // 因为 Windows 已经合成 WM_LBUTTON* 经由常规
                // WM_NCLBUTTON 流程到达。
                POINTER_INFO info{};
                const UINT32 pointer_id = GET_POINTERID_WPARAM(w_param);
                if (GetPointerInfo(pointer_id, &info) && info.pointerType != PT_MOUSE)
                {
                    POINT client_pt{info.ptPixelLocation.x, info.ptPixelLocation.y};
                    ScreenToClient(hook_.window(), &client_pt);
                    const UINT client_msg = (message == WM_POINTERDOWN) ? WM_LBUTTONDOWN : WM_LBUTTONUP;
                    SendMessageW(hook_.window(), client_msg, (message == WM_POINTERDOWN) ? MK_LBUTTON : 0,
                                 MAKELPARAM(client_pt.x, client_pt.y));
                }
                break;
            }
            case WM_SYSKEYDOWN:
                if (w_param == VK_SPACE && (GetKeyState(VK_MENU) & 0x8000))
                {
                    RECT rect{};
                    GetWindowRect(native_window, &rect);
                    showNativeSystemMenu(QPoint(rect.left, rect.top + nativeCaptionHeight()));
                    handled = true;
                    return 0;
                }
                break;
            case WM_NCDESTROY: {
                const LRESULT result = hook_.callOriginal(message, w_param, l_param);
                tracking_caption_button_ = false;
                style_window_ = nullptr;
                original_style_ = 0;
                hook_.uninstall();
                handled = true;
                return result;
            }
            default:
                break;
        }
        return 0;
    }

    /**
     * @brief 原生坐标下的命中测试,把窗口坐标命中结果与拉伸边缘合并。
     * @param native_global_pos 原生屏幕坐标。
     * @return 命中区域枚举。
     */
    HitTestResult Win32WindowContext::nativeHitTest(const QPoint &native_global_pos) const
    {
        const QPoint logical_global_pos = nativeToLogicalGlobal(native_global_pos);
        const QPoint window_pos = itemDelegate()->mapFromGlobal(logical_global_pos);
        const HitTestResult item_hit = const_cast<Win32WindowContext *>(this)->hitTest(window_pos);
        if (Win32NonClientEventHelper::isCaptionButtonHit(toNativeHitTest(item_hit)) && hook_.window())
        {
            RECT window_rect{};
            if (GetWindowRect(hook_.window(), &window_rect))
            {
                const int caption_button_resize_border = captionButtonResizeBorder();
                Qt::Edges button_edges;
                if (native_global_pos.x() < window_rect.left + caption_button_resize_border)
                {
                    button_edges |= Qt::LeftEdge;
                }
                if (native_global_pos.x() >= window_rect.right - caption_button_resize_border)
                {
                    button_edges |= Qt::RightEdge;
                }
                if (native_global_pos.y() < window_rect.top + caption_button_resize_border)
                {
                    button_edges |= Qt::TopEdge;
                }
                if (!canResize(Qt::LeftEdge | Qt::RightEdge))
                {
                    button_edges &= ~(Qt::LeftEdge | Qt::RightEdge);
                }
                if (!canResize(Qt::TopEdge | Qt::BottomEdge))
                {
                    button_edges &= ~Qt::TopEdge;
                }
                if (button_edges)
                {
                    return edgesToHitTest(button_edges);
                }
            }
            return item_hit;
        }

        const Qt::Edges native_edges = nativeResizeEdgesAt(native_global_pos);
        if (native_edges)
        {
            return edgesToHitTest(native_edges);
        }

        const Qt::Edges edges = resizeEdgesAt(window_pos, borderThickness()) & Qt::TopEdge;
        if (edges)
        {
            return edgesToHitTest(edges);
        }
        return item_hit;
    }

    /**
     * @brief 计算原生坐标位于窗口边缘的可拉伸方向。
     * @param native_global_pos 原生屏幕坐标。
     * @return 可拉伸的边缘组合。
     */
    Qt::Edges Win32WindowContext::nativeResizeEdgesAt(const QPoint &native_global_pos) const
    {
        if (!hook_.window() || !window() || window()->windowState() == Qt::WindowMaximized || window()->windowState() == Qt::WindowFullScreen)
        {
            return {};
        }

        RECT window_rect{};
        if (!GetWindowRect(hook_.window(), &window_rect))
        {
            return {};
        }

        const UINT dpi = GetDpiForWindow(hook_.window());
        const int frame_x = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        const int frame_y = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        Qt::Edges edges;
        if (native_global_pos.x() >= window_rect.left && native_global_pos.x() < window_rect.left + frame_x)
        {
            edges |= Qt::LeftEdge;
        }
        if (native_global_pos.x() < window_rect.right && native_global_pos.x() >= window_rect.right - frame_x)
        {
            edges |= Qt::RightEdge;
        }
        if (native_global_pos.y() >= window_rect.top && native_global_pos.y() < window_rect.top + frame_y)
        {
            edges |= Qt::TopEdge;
        }
        if (native_global_pos.y() < window_rect.bottom && native_global_pos.y() >= window_rect.bottom - frame_y)
        {
            edges |= Qt::BottomEdge;
        }

        if (!canResize(Qt::LeftEdge | Qt::RightEdge))
        {
            edges &= ~(Qt::LeftEdge | Qt::RightEdge);
        }
        if (!canResize(Qt::TopEdge | Qt::BottomEdge))
        {
            edges &= ~(Qt::TopEdge | Qt::BottomEdge);
        }
        return edges;
    }

    /**
     * @brief 原生屏幕坐标转换为逻辑全局坐标。
     * @param native_global_pos 原生屏幕坐标。
     * @return 逻辑全局坐标。
     */
    QPoint Win32WindowContext::nativeToLogicalGlobal(const QPoint &native_global_pos) const
    {
        if (!hook_.window() || !window())
        {
            return native_global_pos;
        }
        // 已知限制:此处用目标窗口的单一 devicePixelRatio 做缩放。
        // 当待换算点落在另一块不同 DPI 的显示器上(跨屏拖动、菜单弹到
        // 另一屏)时,标量与实际坐标系不一致,可能引入数像素偏移。
        // 如需精确换算可改用 PhysicalToLogicalPointForPerMonitorDPI。
        POINT native_client_pos{native_global_pos.x(), native_global_pos.y()};
        ScreenToClient(hook_.window(), &native_client_pos);
        const qreal scale = window()->devicePixelRatio();
        return window()->mapToGlobal(QPoint(qRound(native_client_pos.x / scale), qRound(native_client_pos.y / scale)));
    }

    /**
     * @brief 逻辑全局坐标转换为原生屏幕坐标。
     * @param logical_global_pos 逻辑全局坐标。
     * @return 原生屏幕坐标。
     */
    QPoint Win32WindowContext::logicalToNativeGlobal(const QPoint &logical_global_pos) const
    {
        if (!hook_.window() || !window())
        {
            return logical_global_pos;
        }
        // 已知限制:与 nativeToLogicalGlobal 对称,使用单一 devicePixelRatio,
        // 跨不同 DPI 显示器时可能有数像素偏移。
        // 如需精确换算可改用 LogicalToPhysicalPointForPerMonitorDPI。
        const QPoint logical_client_pos = window()->mapFromGlobal(logical_global_pos);
        const qreal scale = window()->devicePixelRatio();
        POINT native_client_pos{qRound(logical_client_pos.x() * scale), qRound(logical_client_pos.y() * scale)};
        ClientToScreen(hook_.window(), &native_client_pos);
        return QPoint(native_client_pos.x, native_client_pos.y);
    }

    /**
     * @brief 当前 DPI 下的逻辑边框厚度。
     * @return 边框厚度(逻辑像素)。
     */
    int Win32WindowContext::borderThickness() const
    {
        if (!hook_.window())
        {
            return 8;
        }
        const UINT dpi = GetDpiForWindow(hook_.window());
        const int native_size = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
        return std::max(1, qRound(native_size / (window() ? window()->devicePixelRatio() : 1.0)));
    }

    /**
     * @brief 当前 DPI 下的逻辑标题栏高度。
     * @return 标题栏高度(逻辑像素)。
     */
    int Win32WindowContext::captionHeight() const
    {
        if (!hook_.window())
        {
            return 30;
        }
        const int native_size = nativeCaptionHeight();
        return std::max(1, qRound(native_size / (window() ? window()->devicePixelRatio() : 1.0)));
    }

    /**
     * @brief 当前 DPI 下的原生标题栏高度。
     * @return 标题栏高度(原生像素)。
     */
    int Win32WindowContext::nativeCaptionHeight() const
    {
        if (!hook_.window())
        {
            return 30;
        }
        const UINT dpi = GetDpiForWindow(hook_.window());
        // 与 borderThickness() 口径保持一致:把 SM_CXPADDEDBORDER 计入顶部框架,
        // 否则 Alt+Space 系统菜单落点会偏高。
        return GetSystemMetricsForDpi(SM_CYCAPTION, dpi) + GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    }

    /**
     * @brief 系统按钮顶部用于触发窗口拉伸的边带宽度。
     * @return 边带宽度(原生像素)。
     */
    int Win32WindowContext::captionButtonResizeBorder() const
    {
        if (!hook_.window())
        {
            return 2;
        }
        const UINT dpi = GetDpiForWindow(hook_.window());
        return GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
    }

    /**
     * @brief 应用/取消 DWM 沉浸式暗色模式。
     * @param enabled true 启用,false 关闭。
     * @return 应用成功返回 true,失败或不支持返回 false。
     */
    bool Win32WindowContext::applyDarkMode(bool enabled)
    {
        if (!hook_.window() || !isImmersiveDarkModeSupported())
        {
            return false;
        }
        BOOL value = enabled;
        // Build 18985 起改用属性 20 (DWMWA_USE_IMMERSIVE_DARK_MODE),
        // 旧的 1809-19H1 仍使用临时属性 19。
        HRESULT result = DwmSetWindowAttribute(hook_.window(), 20, &value, sizeof(value));
        if (FAILED(result))
        {
            result = DwmSetWindowAttribute(hook_.window(), 19, &value, sizeof(value));
        }
        return SUCCEEDED(result);
    }

    /**
     * @brief 应用 DWM 系统背景类型(Mica/Acrylic/Mica Alt/无)。
     * @param backdrop_type DWMSBT_* 枚举值。
     * @return 应用成功返回 true,失败或不支持返回 false。
     */
    bool Win32WindowContext::applyBackdrop(int backdrop_type)
    {
#ifdef HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS
        if (!hook_.window() || !isMicaSupported())
        {
            return false;
        }
        // backdrop_type: 1 = 无/自动, 2 = Mica, 3 = Acrylic(瞬态),
        // 4 = Mica Alt (Tabbed)。调用 DWM API 前先按构建号校验支持性。
        switch (backdrop_type)
        {
            case 2:
                if (!isMicaSupported())
                {
                    return false;
                }
                break;
            case 3:
                if (!isAcrylicBackdropSupported())
                {
                    return false;
                }
                break;
            case 4:
                if (!isMicaAltSupported())
                {
                    return false;
                }
                break;
            default:
                break;
        }
        return SUCCEEDED(DwmSetWindowAttribute(hook_.window(), 38, &backdrop_type, sizeof(backdrop_type)));
#else
        Q_UNUSED(backdrop_type)
        return false;
#endif
    }

    /**
     * @brief 应用旧式 DWM 模糊效果。
     * @param enabled true 启用,false 关闭。
     * @return 应用成功返回 true,失败返回 false。
     */
    bool Win32WindowContext::applyBlur(bool enabled)
    {
#ifdef HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS
        DWM_BLURBEHIND blur{};
        blur.dwFlags = DWM_BB_ENABLE;
        blur.fEnable = enabled;
        return hook_.window() && SUCCEEDED(DwmEnableBlurBehindWindow(hook_.window(), &blur));
#else
        Q_UNUSED(enabled)
        return false;
#endif
    }

    /**
     * @brief 应用 DwmExtendFrameIntoClientArea 的额外边距。
     * @param margins 逻辑像素的额外边距。
     * @return 应用成功返回 true,失败返回 false。
     */
    bool Win32WindowContext::applyExtraMargins(const QMargins &margins)
    {
        if (!hook_.window())
        {
            return false;
        }
        const qreal scale = window() ? window()->devicePixelRatio() : 1.0;
        MARGINS native_margins{qRound(margins.left() * scale), qRound(margins.right() * scale), qRound(margins.top() * scale), qRound(margins.bottom() * scale)};
        return SUCCEEDED(DwmExtendFrameIntoClientArea(hook_.window(), &native_margins));
    }

    /**
     * @brief 在客户区顶部绘制一像素强调色描边,弥补 Win10 无顶部边框的问题。
     * @param native_window 目标原生窗口。
     */
    void Win32WindowContext::paintTopBorder(HWND native_window)
    {
        // 在 Windows 10 上,DWM 只为扩展框架窗口绘制左右下三条边框。
        // 这里在客户区顶部绘制 1px 当前主题色描边,
        // 使窗口仍有清晰的顶部边界;窗口失活时退回到灰色。
        if (!native_window)
        {
            return;
        }
        RECT client{};
        if (!GetClientRect(native_window, &client))
        {
            return;
        }
        if (client.right <= client.left)
        {
            return;
        }
        HDC hdc = GetDC(native_window);
        if (!hdc)
        {
            return;
        }
        const bool active = GetActiveWindow() == native_window;
        COLORREF color = RGB(127, 127, 127);
        if (active)
        {
            DWORD colorization = 0;
            BOOL opaque = FALSE;
            if (SUCCEEDED(DwmGetColorizationColor(&colorization, &opaque)))
            {
                // DWM 颜色被打包为 0xAARRGGBB;提取字节再用 RGB() 重新打包
                // 成 COLORREF (0x00BBGGRR)。
                const BYTE r = static_cast<BYTE>((colorization >> 16) & 0xFF);
                const BYTE g = static_cast<BYTE>((colorization >> 8) & 0xFF);
                const BYTE b = static_cast<BYTE>(colorization & 0xFF);
                color = RGB(r, g, b);
            }
        }
        HBRUSH brush = CreateSolidBrush(color);
        if (brush)
        {
            RECT top{client.left, 0, client.right, 1};
            FillRect(hdc, &top, brush);
            DeleteObject(brush);
        }
        ReleaseDC(native_window, hdc);
    }

}// namespace HandyWindow::Internal
