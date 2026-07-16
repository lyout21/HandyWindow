#include "Win32NonClientEventHelper.h"

#include <windowsx.h>

namespace HandyWindow::Internal::Win32NonClientEventHelper
{
    namespace
    {
        /**
         * @brief 根据键盘状态与具体 NC 消息计算转发到客户区时使用的鼠标按键状态位。
         * @param message 原始 NC 消息号。
         * @param nc_w_param 原始 NC 消息的 WPARAM。
         * @return 客户端鼠标消息所需的按键状态位组合。
         */
        WPARAM mouseKeyState(UINT message, WPARAM nc_w_param)
        {
            WPARAM state = 0;
            if (GetKeyState(VK_CONTROL) < 0)
            {
                state |= MK_CONTROL;
            }
            if (GetKeyState(VK_SHIFT) < 0)
            {
                state |= MK_SHIFT;
            }
            if (GetKeyState(VK_LBUTTON) < 0)
            {
                state |= MK_LBUTTON;
            }
            if (GetKeyState(VK_RBUTTON) < 0)
            {
                state |= MK_RBUTTON;
            }
            if (GetKeyState(VK_MBUTTON) < 0)
            {
                state |= MK_MBUTTON;
            }
            if (GetKeyState(VK_XBUTTON1) < 0)
            {
                state |= MK_XBUTTON1;
            }
            if (GetKeyState(VK_XBUTTON2) < 0)
            {
                state |= MK_XBUTTON2;
            }

            switch (message)
            {
                case WM_NCLBUTTONDOWN:
                case WM_NCLBUTTONDBLCLK:
                    state |= MK_LBUTTON;
                    break;
                case WM_NCLBUTTONUP:
                    state &= ~MK_LBUTTON;
                    break;
                case WM_NCRBUTTONDOWN:
                case WM_NCRBUTTONDBLCLK:
                    state |= MK_RBUTTON;
                    break;
                case WM_NCRBUTTONUP:
                    state &= ~MK_RBUTTON;
                    break;
                case WM_NCMBUTTONDOWN:
                case WM_NCMBUTTONDBLCLK:
                    state |= MK_MBUTTON;
                    break;
                case WM_NCMBUTTONUP:
                    state &= ~MK_MBUTTON;
                    break;
                case WM_NCXBUTTONDOWN:
                case WM_NCXBUTTONDBLCLK: {
                    const WORD xbutton = GET_XBUTTON_WPARAM(nc_w_param);
                    state |= (xbutton == XBUTTON1) ? MK_XBUTTON1 : MK_XBUTTON2;
                    break;
                }
                case WM_NCXBUTTONUP: {
                    const WORD xbutton = GET_XBUTTON_WPARAM(nc_w_param);
                    state &= ~((xbutton == XBUTTON1) ? MK_XBUTTON1 : MK_XBUTTON2);
                    break;
                }
                default:
                    break;
            }
            return state;
        }

        /**
         * @brief 将非客户区鼠标消息号映射为对应的客户区鼠标消息号。
         * @param message 原始 NC 消息号。
         * @return 对应的客户区消息号,无映射返回 0。
         */
        UINT clientMouseMessage(UINT message)
        {
            switch (message)
            {
                case WM_NCMOUSEMOVE:
                    return WM_MOUSEMOVE;
                case WM_NCLBUTTONDOWN:
                    return WM_LBUTTONDOWN;
                case WM_NCLBUTTONUP:
                    return WM_LBUTTONUP;
                case WM_NCLBUTTONDBLCLK:
                    return WM_LBUTTONDBLCLK;
                case WM_NCRBUTTONDOWN:
                    return WM_RBUTTONDOWN;
                case WM_NCRBUTTONUP:
                    return WM_RBUTTONUP;
                case WM_NCRBUTTONDBLCLK:
                    return WM_RBUTTONDBLCLK;
                case WM_NCMBUTTONDOWN:
                    return WM_MBUTTONDOWN;
                case WM_NCMBUTTONUP:
                    return WM_MBUTTONUP;
                case WM_NCMBUTTONDBLCLK:
                    return WM_MBUTTONDBLCLK;
                case WM_NCXBUTTONDOWN:
                    return WM_XBUTTONDOWN;
                case WM_NCXBUTTONUP:
                    return WM_XBUTTONUP;
                case WM_NCXBUTTONDBLCLK:
                    return WM_XBUTTONDBLCLK;
                case WM_NCMOUSELEAVE:
                    return WM_MOUSELEAVE;
                default:
                    return 0;
            }
        }

        /**
         * @brief 判断消息是否属于 XButton 类型的鼠标事件。
         * @param message 消息号。
         * @return 是 XButton 消息返回 true,否则返回 false。
         */
        bool isXButtonMessage(UINT message)
        {
            return message == WM_NCXBUTTONDOWN || message == WM_NCXBUTTONUP || message == WM_NCXBUTTONDBLCLK;
        }
    }// namespace

    /**
     * @brief 判断给定的非客户区命中测试值是否对应系统按钮。
     * @param hit_test NC 命中测试值。
     * @return 属于系统按钮返回 true,否则返回 false。
     */
    bool isCaptionButtonHit(WPARAM hit_test)
    {
        return hit_test == HTSYSMENU || hit_test == HTHELP || hit_test == HTMINBUTTON || hit_test == HTMAXBUTTON || hit_test == HTCLOSE;
    }

    /**
     * @brief 将非客户区鼠标消息转发到客户区。
     * @param window 目标客户端窗口。
     * @param message 原始 NC 消息号。
     * @param nc_w_param 原始 NC 消息的 WPARAM。
     * @param l_param 原始 NC 消息的 LPARAM(屏幕坐标)。
     * @return 成功转发返回 true,失败返回 false。
     */
    bool forwardMouseMessage(HWND window, UINT message, WPARAM nc_w_param, LPARAM l_param)
    {
        if (!window)
        {
            return false;
        }
        const UINT client_message = clientMouseMessage(message);
        if (!client_message)
        {
            return false;
        }
        if (client_message == WM_MOUSELEAVE)
        {
            SendMessageW(window, client_message, 0, 0);
            return true;
        }
        POINT point{GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)};
        ScreenToClient(window, &point);
        WPARAM state = mouseKeyState(message, nc_w_param);
        WPARAM client_w_param = state;
        if (isXButtonMessage(message))
        {
            // 客户区 XBUTTON 消息把 XBUTTON 标识放在 HIWORD,
            // 把按键状态位放在 LOWORD。
            client_w_param = MAKEWPARAM(static_cast<WORD>(state), GET_XBUTTON_WPARAM(nc_w_param));
        }
        SendMessageW(window, client_message, client_w_param, MAKELPARAM(point.x, point.y));
        return true;
    }
}// namespace HandyWindow::Internal::Win32NonClientEventHelper
