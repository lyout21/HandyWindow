#include "Win11SnapLayoutBridge.h"

#include "Win32NonClientEventHelper.h"

#include <QWindow>

#include <windowsx.h>

namespace HandyWindow::Internal
{
    /**
     * @brief 析构,确保已卸载钩子。
     */
    Win11SnapLayoutBridge::~Win11SnapLayoutBridge()
    {
        teardown();
    }

    /**
     * @brief 判断当前操作系统是否支持 Win11 Snap Layout(Build >= 22000)。
     * @return 支持返回 true,否则返回 false。
     */
    bool Win11SnapLayoutBridge::isSupported()
    {
        using RtlGetVersionFunction = LONG(WINAPI *)(OSVERSIONINFOW *);
        static const bool supported = [] {
            const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            const auto rtl_get_version = ntdll ? reinterpret_cast<RtlGetVersionFunction>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
            if (!rtl_get_version)
            {
                return false;
            }
            OSVERSIONINFOW version_info{};
            version_info.dwOSVersionInfoSize = sizeof(version_info);
            return rtl_get_version(&version_info) >= 0 && version_info.dwMajorVersion >= 10 && version_info.dwBuildNumber >= 22000;
        }();
        return supported;
    }

    /**
     * @brief 绑定 QWindow 与对应原生句柄,安装钩子并应用 Snap 所需窗口风格。
     * @param window 关联的 QWindow。
     * @param window_id 原生窗口 WId。
     * @param hit_test_callback 命中测试回调。
     * @param can_maximize_callback 最大化能力查询回调。
     * @return 安装成功返回 true,失败返回 false。
     */
    bool Win11SnapLayoutBridge::setup(QWindow *window, WId window_id, HitTestCallback hit_test_callback, CanMaximizeCallback can_maximize_callback)
    {
        if (!isSupported() || !window || !window_id || !hit_test_callback || !can_maximize_callback)
        {
            return false;
        }
        teardown();
        window_ = window;
        native_window_ = reinterpret_cast<HWND>(window_id);
        hit_test_callback_ = std::move(hit_test_callback);
        can_maximize_callback_ = std::move(can_maximize_callback);
        if (!installHook())
        {
            window_.clear();
            native_window_ = nullptr;
            hit_test_callback_ = {};
            can_maximize_callback_ = {};
            return false;
        }
        ensureSnapStyle();
        return true;
    }

    /**
     * @brief 卸载钩子、清理回调并恢复窗口风格。
     */
    void Win11SnapLayoutBridge::teardown()
    {
        hook_.uninstall();
        tracking_maximize_button_ = false;
        restoreWindowStyle();
        window_.clear();
        native_window_ = nullptr;
        hit_test_callback_ = {};
        can_maximize_callback_ = {};
    }

    /**
     * @brief 切换到新的 QWindow / WId 上,通常由 WinIdChange 触发。
     * @param window 新的 QWindow。
     * @param window_id 新的原生窗口 WId。
     */
    void Win11SnapLayoutBridge::rebind(QWindow *window, WId window_id)
    {
        const auto native_window = reinterpret_cast<HWND>(window_id);
        if (window_ == window && native_window_ == native_window)
        {
            return;
        }
        tracking_maximize_button_ = false;
        hook_.uninstall();
        restoreWindowStyle();
        window_ = window;
        native_window_ = native_window;
        if (installHook())
        {
            ensureSnapStyle();
        }
    }

    /**
     * @brief 在 native_window_ 上安装窗口过程钩子。
     * @return 安装成功返回 true,失败返回 false。
     */
    bool Win11SnapLayoutBridge::installHook()
    {
        if (!native_window_)
        {
            return false;
        }
        return hook_.install(native_window_, [this](HWND window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled) { return handleMessage(window, message, w_param, l_param, handled); }, Win32WindowHook::NonClientCalculationMode::DispatchToCallback);
    }

    /**
     * @brief 钩子的消息处理实现。
     * @param window 消息所属窗口。
     * @param message 消息号。
     * @param w_param WPARAM。
     * @param l_param LPARAM。
     * @param handled 出参,标记消息是否被本类处理。
     * @return 当 handled 为 true 时,作为消息处理结果返回。
     */
    LRESULT Win11SnapLayoutBridge::handleMessage(HWND window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled)
    {
        if (!native_window_ || window != native_window_)
        {
            return 0;
        }

        switch (message)
        {
            case WM_NCCALCSIZE: {
                if (!l_param)
                {
                    break;
                }
                if (w_param)
                {
                    auto params = reinterpret_cast<NCCALCSIZE_PARAMS *>(l_param);
                    const RECT proposed_client_rect = params->rgrc[0];
                    hook_.callOriginal(message, w_param, l_param);
                    params->rgrc[0] = proposed_client_rect;
                }
                else
                {
                    auto client_rect = reinterpret_cast<RECT *>(l_param);
                    const RECT proposed_client_rect = *client_rect;
                    hook_.callOriginal(message, w_param, l_param);
                    *client_rect = proposed_client_rect;
                }
                handled = true;
                return 0;
            }
            case WM_NCHITTEST: {
                if (!can_maximize_callback_ || !can_maximize_callback_())
                {
                    break;
                }
                const QPoint native_global_pos(GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param));
                if (isResizeBorder(native_global_pos))
                {
                    break;
                }
                if (hit_test_callback_(nativeToWindowPosition(native_global_pos)) == HitTestResult::MaximizeButton)
                {
                    ensureSnapStyle();
                    handled = true;
                    return HTMAXBUTTON;
                }
                break;
            }
            case WM_NCMOUSEMOVE:
                if (w_param == HTMAXBUTTON)
                {
                    TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, native_window_, 0};
                    TrackMouseEvent(&tracking);
                    tracking_maximize_button_ = true;
                    Win32NonClientEventHelper::forwardMouseMessage(native_window_, message, w_param, l_param);
                }
                break;
            case WM_NCMOUSELEAVE:
                if (tracking_maximize_button_)
                {
                    tracking_maximize_button_ = false;
                    Win32NonClientEventHelper::forwardMouseMessage(native_window_, message, w_param, l_param);
                }
                break;
            case WM_NCLBUTTONDOWN:
            case WM_NCLBUTTONUP:
            case WM_NCLBUTTONDBLCLK:
                if (w_param == HTMAXBUTTON)
                {
                    Win32NonClientEventHelper::forwardMouseMessage(native_window_, message, w_param, l_param);
                    handled = true;
                    return 0;
                }
                break;
            case WM_NCDESTROY: {
                const LRESULT result = hook_.callOriginal(message, w_param, l_param);
                hook_.uninstall();
                native_window_ = nullptr;
                original_style_ = 0;
                style_saved_ = false;
                tracking_maximize_button_ = false;
                handled = true;
                return result;
            }
            default:
                break;
        }
        return 0;
    }

    /**
     * @brief 为窗口补上 WS_THICKFRAME | WS_MAXIMIZEBOX,确保 Snap 触发条件。
     */
    void Win11SnapLayoutBridge::ensureSnapStyle()
    {
        if (!native_window_ || !IsWindow(native_window_) || !can_maximize_callback_ || !can_maximize_callback_())
        {
            return;
        }
        const LONG_PTR style = GetWindowLongPtrW(native_window_, GWL_STYLE);
        if (!style_saved_)
        {
            original_style_ = style;
            style_saved_ = true;
        }
        const LONG_PTR snap_style = style | WS_THICKFRAME | WS_MAXIMIZEBOX;
        if (snap_style != style)
        {
            SetWindowLongPtrW(native_window_, GWL_STYLE, snap_style);
            SetWindowPos(native_window_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    /**
     * @brief 还原 ensureSnapStyle 之前保存的原始窗口风格。
     */
    void Win11SnapLayoutBridge::restoreWindowStyle()
    {
        if (style_saved_ && native_window_ && IsWindow(native_window_))
        {
            SetWindowLongPtrW(native_window_, GWL_STYLE, original_style_);
            SetWindowPos(native_window_, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        original_style_ = 0;
        style_saved_ = false;
    }

    /**
     * @brief 将原生屏幕坐标转换为窗口逻辑坐标。
     * @param native_global_pos 原生屏幕坐标。
     * @return 窗口逻辑坐标。
     */
    QPoint Win11SnapLayoutBridge::nativeToWindowPosition(const QPoint &native_global_pos) const
    {
        if (!native_window_ || !window_)
        {
            return native_global_pos;
        }
        POINT native_client_pos{native_global_pos.x(), native_global_pos.y()};
        ScreenToClient(native_window_, &native_client_pos);
        const qreal scale = window_->devicePixelRatio();
        return QPoint(qRound(native_client_pos.x / scale), qRound(native_client_pos.y / scale));
    }

    /**
     * @brief 判断原生屏幕坐标是否落在窗口的拉伸边框范围内。
     * @param native_global_pos 原生屏幕坐标。
     * @return 命中拉伸边框返回 true,否则返回 false。
     */
    bool Win11SnapLayoutBridge::isResizeBorder(const QPoint &native_global_pos) const
    {
        if (!native_window_)
        {
            return false;
        }
        POINT native_client_pos{native_global_pos.x(), native_global_pos.y()};
        ScreenToClient(native_window_, &native_client_pos);
        RECT client_rect{};
        if (!GetClientRect(native_window_, &client_rect))
        {
            return false;
        }
        constexpr LONG kResizeBorder = 2;
        return native_client_pos.x < client_rect.left + kResizeBorder || native_client_pos.x >= client_rect.right - kResizeBorder || native_client_pos.y < client_rect.top + kResizeBorder || native_client_pos.y >= client_rect.bottom - kResizeBorder;
    }
}// namespace HandyWindow::Internal
