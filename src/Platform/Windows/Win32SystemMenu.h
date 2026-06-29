#pragma once

#include <QPoint>

#include <windows.h>

namespace HandyWindow::Internal
{
    /**
     * @brief 在 Win32 窗口上弹出系统菜单,并根据窗口能力开关菜单项的可用状态。
     */
    class Win32SystemMenu
    {
    public:
        /**
         * @brief 在指定位置显示系统菜单,并将选中命令转换为 WM_SYSCOMMAND。
         * @param window 目标原生窗口。
         * @param global_pos 菜单弹出位置(屏幕全局坐标)。
         * @param can_resize 是否允许调整尺寸。
         * @param can_maximize 是否允许最大化。
         * @param can_minimize 是否允许最小化。
         * @return 菜单成功显示返回 true,失败返回 false。
         */
        static bool show(HWND window, const QPoint &global_pos, bool can_resize, bool can_maximize, bool can_minimize);

    private:
        /**
         * @brief 根据窗口状态与能力刷新各菜单项的启用/禁用状态。
         * @param window 目标原生窗口。
         * @param menu 系统菜单句柄。
         * @param can_resize 是否允许调整尺寸。
         * @param can_maximize 是否允许最大化。
         * @param can_minimize 是否允许最小化。
         */
        static void updateState(HWND window, HMENU menu, bool can_resize, bool can_maximize, bool can_minimize);
    };
}// namespace HandyWindow::Internal
