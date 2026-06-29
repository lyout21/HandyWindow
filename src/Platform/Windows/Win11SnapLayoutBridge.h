#pragma once

#include "Core/HitTestResult.h"
#include "Win32WindowHook.h"

#include <QPointer>
#include <QtGui/qwindowdefs.h>

#include <functional>

#include <windows.h>

class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 仅供内部使用的辅助类。为了不进入 DLL 导出表、保留演化空间,
     *        故意不加 HANDY_WINDOW_CORE_EXPORT。
     *
     *        通过钩子拦截 WM_NCHITTEST 等消息,使得自定义最大化按钮也能
     *        触发 Windows 11 的 Snap Layout 布局菜单。
     */
    class Win11SnapLayoutBridge final
    {
    public:
        using HitTestCallback = std::function<HitTestResult(const QPoint &)>;
        using CanMaximizeCallback = std::function<bool()>;

        /**
         * @brief 默认构造,不持有窗口。
         */
        Win11SnapLayoutBridge() = default;

        /**
         * @brief 析构,确保已卸载钩子。
         */
        ~Win11SnapLayoutBridge();

        /**
         * @brief 判断当前操作系统是否支持 Win11 Snap Layout(Build >= 22000)。
         * @return 支持返回 true,否则返回 false。
         */
        static bool isSupported();

        /**
         * @brief 绑定 QWindow 与对应原生句柄,安装钩子并应用 Snap 所需窗口风格。
         * @param window 关联的 QWindow。
         * @param window_id 原生窗口 WId。
         * @param hit_test_callback 命中测试回调。
         * @param can_maximize_callback 最大化能力查询回调。
         * @return 安装成功返回 true,失败返回 false。
         */
        bool setup(QWindow *window, WId window_id, HitTestCallback hit_test_callback, CanMaximizeCallback can_maximize_callback);

        /**
         * @brief 卸载钩子、清理回调并恢复窗口风格。
         */
        void teardown();

        /**
         * @brief 切换到新的 QWindow / WId 上,通常由 WinIdChange 触发。
         * @param window 新的 QWindow。
         * @param window_id 新的原生窗口 WId。
         */
        void rebind(QWindow *window, WId window_id);

    private:
        /**
         * @brief 在 native_window_ 上安装窗口过程钩子。
         * @return 安装成功返回 true,失败返回 false。
         */
        bool installHook();

        /**
         * @brief 钩子的消息处理实现。
         * @param window 消息所属窗口。
         * @param message 消息号。
         * @param w_param WPARAM。
         * @param l_param LPARAM。
         * @param handled 出参,标记消息是否被本类处理。
         * @return 当 handled 为 true 时,作为消息处理结果返回。
         */
        LRESULT handleMessage(HWND window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled);

        /**
         * @brief 为窗口补上 WS_THICKFRAME | WS_MAXIMIZEBOX,确保 Snap 触发条件。
         */
        void ensureSnapStyle();

        /**
         * @brief 还原 ensureSnapStyle 之前保存的原始窗口风格。
         */
        void restoreWindowStyle();

        /**
         * @brief 将原生屏幕坐标转换为窗口逻辑坐标。
         * @param native_global_pos 原生屏幕坐标。
         * @return 窗口逻辑坐标。
         */
        QPoint nativeToWindowPosition(const QPoint &native_global_pos) const;

        /**
         * @brief 判断原生屏幕坐标是否落在窗口的拉伸边框范围内。
         * @param native_global_pos 原生屏幕坐标。
         * @return 命中拉伸边框返回 true,否则返回 false。
         */
        bool isResizeBorder(const QPoint &native_global_pos) const;

        QPointer<QWindow> window_;
        HWND native_window_ = nullptr;
        LONG_PTR original_style_ = 0;
        Win32WindowHook hook_;
        HitTestCallback hit_test_callback_;
        CanMaximizeCallback can_maximize_callback_;
        bool style_saved_ = false;
        bool tracking_maximize_button_ = false;
    };
}// namespace HandyWindow::Internal
