#include "SystemWindowHelper.h"

#include <QWindow>

// 是否使用 QWindow::startSystemMove/Resize 把移动/拉伸交回系统:
// 需要 Qt >= 5.15,且未通过 HANDY_WINDOW_FORCE_MANUAL_MOVE_RESIZE 强制手动。
// 关闭后所有平台都退化到手动 manipulator 路径(等价于 Qt < 5.15 的行为),
// 牺牲原生 Aero Snap / 跨屏 DPI 拖动,换取在所有版本上完全一致的交互实现。
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0) && !defined(HANDY_WINDOW_FORCE_MANUAL_MOVE_RESIZE)
    #define HANDY_WINDOW_USE_SYSTEM_MOVE_RESIZE 1
#else
    #define HANDY_WINDOW_USE_SYSTEM_MOVE_RESIZE 0
#endif

namespace HandyWindow::Internal
{
    /**
     * @brief 请求系统接管窗口移动操作,需 Qt >= 5.15 且未强制手动。
     * @param window 目标窗口。
     * @return 系统接受请求返回 true;不支持或被编译开关关闭时返回 false。
     */
    bool SystemWindowHelper::startSystemMove(QWindow *window)
    {
#if HANDY_WINDOW_USE_SYSTEM_MOVE_RESIZE
        return window && window->startSystemMove();
#else
        Q_UNUSED(window)
        return false;
#endif
    }

    /**
     * @brief 请求系统接管窗口拉伸操作,需 Qt >= 5.15 且未强制手动。
     * @param window 目标窗口。
     * @param edges 拉伸方向组合。
     * @return 系统接受请求返回 true;不支持或被编译开关关闭时返回 false。
     */
    bool SystemWindowHelper::startSystemResize(QWindow *window, Qt::Edges edges)
    {
#if HANDY_WINDOW_USE_SYSTEM_MOVE_RESIZE
        return window && window->startSystemResize(edges);
#else
        Q_UNUSED(window)
        Q_UNUSED(edges)
        return false;
#endif
    }
}// namespace HandyWindow::Internal
