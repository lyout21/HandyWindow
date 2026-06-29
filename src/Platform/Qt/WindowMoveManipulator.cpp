#include "WindowMoveManipulator.h"

#include <QWindow>

namespace HandyWindow::Internal
{
    /**
     * @brief 开始一次手动移动操作,记录初始位置。
     * @param window 待移动窗口。
     * @param global_pos 起始全局鼠标坐标。
     */
    void WindowMoveManipulator::start(QWindow *window, const QPoint &global_pos)
    {
        window_ = window;
        initial_global_pos_ = global_pos;
        initial_window_pos_ = window ? window->position() : QPoint();
    }

    /**
     * @brief 根据当前全局坐标更新窗口位置。
     * @param global_pos 当前全局鼠标坐标。
     */
    void WindowMoveManipulator::update(const QPoint &global_pos)
    {
        if (window_)
        {
            window_->setPosition(initial_window_pos_ + global_pos - initial_global_pos_);
        }
    }

    /**
     * @brief 结束当前的手动移动操作。
     */
    void WindowMoveManipulator::stop()
    {
        window_.clear();
    }

    /**
     * @brief 判断是否处于活动的手动移动状态。
     * @return 活动返回 true,否则返回 false。
     */
    bool WindowMoveManipulator::isActive() const
    {
        return window_;
    }
}// namespace HandyWindow::Internal
