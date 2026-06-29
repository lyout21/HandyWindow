#include "Win32SystemMenu.h"

namespace HandyWindow::Internal
{
    /**
     * @brief 在指定位置显示系统菜单,并将选中命令转换为 WM_SYSCOMMAND。
     * @param window 目标原生窗口。
     * @param global_pos 菜单弹出位置(屏幕全局坐标)。
     * @param can_resize 是否允许调整尺寸。
     * @param can_maximize 是否允许最大化。
     * @param can_minimize 是否允许最小化。
     * @return 菜单成功显示返回 true,失败返回 false。
     */
    bool Win32SystemMenu::show(HWND window, const QPoint &global_pos, bool can_resize, bool can_maximize, bool can_minimize)
    {
        if (!window)
        {
            return false;
        }
        HMENU menu = GetSystemMenu(window, FALSE);
        if (!menu)
        {
            return false;
        }
        updateState(window, menu, can_resize, can_maximize, can_minimize);
        // 弹出菜单会短暂抢占前台焦点;主动把焦点拉回到自己的窗口,
        // 既避免关闭动画闪一下前一个所有者,也确保合成出的
        // WM_SYSCOMMAND 落到正确的窗口上。
        SetForegroundWindow(window);
        const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, global_pos.x(), global_pos.y(), 0, window, nullptr);
        if (command)
        {
            PostMessageW(window, WM_SYSCOMMAND, command, 0);
        }
        return true;
    }

    /**
     * @brief 根据窗口状态与能力刷新各菜单项的启用/禁用状态。
     * @param window 目标原生窗口。
     * @param menu 系统菜单句柄。
     * @param can_resize 是否允许调整尺寸。
     * @param can_maximize 是否允许最大化。
     * @param can_minimize 是否允许最小化。
     */
    void Win32SystemMenu::updateState(HWND window, HMENU menu, bool can_resize, bool can_maximize, bool can_minimize)
    {
        const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
        WINDOWPLACEMENT placement{};
        placement.length = sizeof(placement);
        GetWindowPlacement(window, &placement);
        const bool maximized = placement.showCmd == SW_SHOWMAXIMIZED;
        const bool minimized = placement.showCmd == SW_SHOWMINIMIZED;
        EnableMenuItem(menu, SC_RESTORE, MF_BYCOMMAND | ((maximized || minimized) ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, SC_MOVE, MF_BYCOMMAND | ((!maximized && !minimized) ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, SC_SIZE, MF_BYCOMMAND | ((!maximized && !minimized && can_resize) ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, SC_MINIMIZE, MF_BYCOMMAND | (((style & WS_MINIMIZEBOX) && can_minimize) ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, SC_MAXIMIZE, MF_BYCOMMAND | (((style & WS_MAXIMIZEBOX) && can_maximize && !maximized) ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, SC_CLOSE, MF_BYCOMMAND | MF_ENABLED);
    }
}// namespace HandyWindow::Internal
