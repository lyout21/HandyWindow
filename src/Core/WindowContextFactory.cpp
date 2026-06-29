#include "WindowContextFactory.h"

#include "WindowItemDelegate.h"

#if defined(Q_OS_WIN) && defined(HANDY_WINDOW_ENABLE_WIN32_CONTEXT)
    #include "Platform/Windows/Win32WindowContext.h"
#elif defined(Q_OS_MACOS)
    #include "Platform/MacOS/CocoaWindowContext.h"
#elif defined(Q_OS_LINUX)
    #include "Platform/Linux/LinuxWindowContext.h"
#else
    #include "Platform/Qt/QtWindowContext.h"
#endif

namespace HandyWindow::Internal
{
    /**
     * @brief 根据编译期平台开关创建对应的窗口上下文实例。
     * @param item_delegate 与宿主对象交互的窗口项代理(取得所有权)。
     * @return 新建的上下文,平台不支持时返回 nullptr。
     */
    std::unique_ptr<AbstractWindowContext> createWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate)
    {
#if defined(Q_OS_WIN) && defined(HANDY_WINDOW_ENABLE_WIN32_CONTEXT)
        return std::make_unique<Win32WindowContext>(std::move(item_delegate));
#elif defined(Q_OS_MACOS)
        return std::make_unique<CocoaWindowContext>(std::move(item_delegate));
#elif defined(Q_OS_LINUX)
        return std::make_unique<LinuxWindowContext>(std::move(item_delegate));
#elif defined(HANDY_WINDOW_ENABLE_QT_FALLBACK_CONTEXT)
        return std::make_unique<QtWindowContext>(std::move(item_delegate));
#else
        return nullptr;
#endif
    }
}// namespace HandyWindow::Internal
