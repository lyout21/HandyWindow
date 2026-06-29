#pragma once

#include <Qt>

class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 封装 Qt 系统级窗口操作(系统移动/系统拉伸)的兼容工具类。
     */
    class SystemWindowHelper
    {
    public:
        /**
         * @brief 请求系统接管窗口移动操作,需 Qt >= 5.15。
         * @param window 目标窗口。
         * @return 系统接受请求返回 true,否则返回 false。
         */
        static bool startSystemMove(QWindow *window);

        /**
         * @brief 请求系统接管窗口拉伸操作,需 Qt >= 5.15。
         * @param window 目标窗口。
         * @param edges 拉伸方向组合。
         * @return 系统接受请求返回 true,否则返回 false。
         */
        static bool startSystemResize(QWindow *window, Qt::Edges edges);
    };
}// namespace HandyWindow::Internal
