#pragma once

#include <QPoint>
#include <QtGui/qwindowdefs.h>

class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 使用 Linux 窗口系统协议请求显示原生系统菜单。
     */
    class LinuxSystemMenu
    {
    public:
        /**
         * @brief 请求窗口管理器显示系统菜单。
         * @param window Qt 窗口。
         * @param native_window_id 原生窗口句柄。
         * @param global_pos 菜单弹出位置(逻辑全局坐标)。
         * @return 请求已发送返回 true,当前会话不支持或请求失败返回 false。
         */
        static bool show(QWindow *window, WId native_window_id, const QPoint &global_pos);

    private:
        static bool showX11(QWindow *window, WId native_window_id, const QPoint &global_pos);
        static bool showWayland(QWindow *window, const QPoint &global_pos);
    };
}// namespace HandyWindow::Internal
