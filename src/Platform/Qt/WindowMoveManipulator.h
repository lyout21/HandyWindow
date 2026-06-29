#pragma once

#include <QPoint>
#include <QPointer>

class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 在缺少系统级移动支持时,通过手动设置 QWindow 位置实现窗口拖动。
     */
    class WindowMoveManipulator
    {
    public:
        /**
         * @brief 开始一次手动移动操作,记录初始位置。
         * @param window 待移动窗口。
         * @param global_pos 起始全局鼠标坐标。
         */
        void start(QWindow *window, const QPoint &global_pos);

        /**
         * @brief 根据当前全局坐标更新窗口位置。
         * @param global_pos 当前全局鼠标坐标。
         */
        void update(const QPoint &global_pos);

        /**
         * @brief 结束当前的手动移动操作。
         */
        void stop();

        /**
         * @brief 判断是否处于活动的手动移动状态。
         * @return 活动返回 true,否则返回 false。
         */
        bool isActive() const;

    private:
        QPointer<QWindow> window_;
        QPoint initial_global_pos_;
        QPoint initial_window_pos_;
    };
}// namespace HandyWindow::Internal
