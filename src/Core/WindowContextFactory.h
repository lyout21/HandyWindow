#pragma once

#include <HandyWindow/HandyWindowGlobal.h>

#include <memory>

namespace HandyWindow::Internal
{
    class AbstractWindowContext;
    class WindowItemDelegate;

    /**
     * @brief 根据编译期平台开关创建对应的窗口上下文实例。
     * @param item_delegate 与宿主对象交互的窗口项代理(取得所有权)。
     * @return 新建的上下文,平台不支持时返回 nullptr。
     */
    HANDY_WINDOW_CORE_EXPORT std::unique_ptr<AbstractWindowContext> createWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate);
}// namespace HandyWindow::Internal
