#pragma once

#include <windows.h>

namespace HandyWindow::Internal::Win32NonClientEventHelper
{
    /**
     * @brief 判断给定的非客户区命中测试值是否对应系统按钮。
     * @param hit_test NC 命中测试值。
     * @return 属于系统按钮返回 true,否则返回 false。
     */
    bool isCaptionButtonHit(WPARAM hit_test);

    /**
     * @brief 将非客户区鼠标消息转发到客户区。
     * @param window 目标客户端窗口。
     * @param message 原始 NC 消息号。
     * @param nc_w_param 原始 NC 消息的 WPARAM,携带命中测试值及
     *                   XButton 标识等需要继续传递的信息。
     * @param l_param 原始 NC 消息的 LPARAM(屏幕坐标)。
     * @return 成功转发返回 true,失败返回 false。
     */
    bool forwardMouseMessage(HWND window, UINT message, WPARAM nc_w_param, LPARAM l_param);
}// namespace HandyWindow::Internal::Win32NonClientEventHelper
