#include "WindowResizeManipulator.h"

#include <QWindow>

#include <algorithm>

namespace HandyWindow::Internal
{
    namespace
    {
        constexpr int kMaximumWindowSize = 16777215;
    }

    /**
     * @brief 开始一次手动拉伸操作,记录初始几何与边缘。
     * @param window 待拉伸窗口。
     * @param edges 本次拉伸的边缘组合。
     * @param global_pos 起始全局鼠标坐标。
     */
    void WindowResizeManipulator::start(QWindow *window, Qt::Edges edges, const QPoint &global_pos)
    {
        window_ = window;
        edges_ = edges;
        initial_global_pos_ = global_pos;
        initial_geometry_ = window ? window->geometry() : QRect();
    }

    /**
     * @brief 根据当前全局坐标更新窗口几何。
     * @param global_pos 当前全局鼠标坐标。
     */
    void WindowResizeManipulator::update(const QPoint &global_pos)
    {
        if (!window_)
        {
            return;
        }
        window_->setGeometry(constrainedGeometry(initial_geometry_, edges_, global_pos - initial_global_pos_, window_->minimumSize(), window_->maximumSize()));
    }

    /**
     * @brief 结束当前的手动拉伸操作。
     */
    void WindowResizeManipulator::stop()
    {
        window_.clear();
        edges_ = {};
    }

    /**
     * @brief 判断是否处于活动的手动拉伸状态。
     * @return 活动返回 true,否则返回 false。
     */
    bool WindowResizeManipulator::isActive() const
    {
        return window_;
    }

    /**
     * @brief 根据初始几何与鼠标位移计算受最小/最大尺寸约束后的目标几何。
     * @param initial_geometry 初始窗口几何。
     * @param edges 拉伸的边缘组合。
     * @param delta 鼠标相对起点的位移。
     * @param minimum_size 窗口最小尺寸。
     * @param maximum_size 窗口最大尺寸(<=0 视为无上限)。
     * @return 受约束后的目标几何矩形。
     */
    QRect WindowResizeManipulator::constrainedGeometry(const QRect &initial_geometry, Qt::Edges edges, const QPoint &delta, const QSize &minimum_size, const QSize &maximum_size)
    {
        int left = initial_geometry.left();
        int top = initial_geometry.top();
        int right = initial_geometry.right() + 1;
        int bottom = initial_geometry.bottom() + 1;

        if (edges.testFlag(Qt::LeftEdge))
        {
            left += delta.x();
        }
        if (edges.testFlag(Qt::RightEdge))
        {
            right += delta.x();
        }
        if (edges.testFlag(Qt::TopEdge))
        {
            top += delta.y();
        }
        if (edges.testFlag(Qt::BottomEdge))
        {
            bottom += delta.y();
        }

        const int minimum_width = std::max(0, minimum_size.width());
        const int minimum_height = std::max(0, minimum_size.height());
        const int maximum_width = maximum_size.width() <= 0 ? kMaximumWindowSize : maximum_size.width();
        const int maximum_height = maximum_size.height() <= 0 ? kMaximumWindowSize : maximum_size.height();
        const int width = std::clamp(right - left, minimum_width, maximum_width);
        const int height = std::clamp(bottom - top, minimum_height, maximum_height);

        if (edges.testFlag(Qt::LeftEdge))
        {
            left = right - width;
        }
        else
        {
            right = left + width;
        }
        if (edges.testFlag(Qt::TopEdge))
        {
            top = bottom - height;
        }
        else
        {
            bottom = top + height;
        }
        return QRect(left, top, right - left, bottom - top);
    }
}// namespace HandyWindow::Internal
