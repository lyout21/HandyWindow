#pragma once

#include <QPoint>
#include <QPointer>
#include <QRect>
#include <Qt>

#include <HandyWindow/HandyWindowGlobal.h>

class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 在缺少系统级拉伸支持时,通过手动设置 QWindow 几何实现窗口拉伸。
     */
    class HANDY_WINDOW_CORE_EXPORT WindowResizeManipulator
    {
    public:
        /**
         * @brief 开始一次手动拉伸操作,记录初始几何与边缘。
         * @param window 待拉伸窗口。
         * @param edges 本次拉伸的边缘组合。
         * @param global_pos 起始全局鼠标坐标。
         */
        void start(QWindow *window, Qt::Edges edges, const QPoint &global_pos);

        /**
         * @brief 根据当前全局坐标更新窗口几何。
         * @param global_pos 当前全局鼠标坐标。
         */
        void update(const QPoint &global_pos);

        /**
         * @brief 结束当前的手动拉伸操作。
         */
        void stop();

        /**
         * @brief 判断是否处于活动的手动拉伸状态。
         * @return 活动返回 true,否则返回 false。
         */
        bool isActive() const;

        /**
         * @brief 根据初始几何与鼠标位移计算受最小/最大尺寸约束后的目标几何。
         * @param initial_geometry 初始窗口几何。
         * @param edges 拉伸的边缘组合。
         * @param delta 鼠标相对起点的位移。
         * @param minimum_size 窗口最小尺寸。
         * @param maximum_size 窗口最大尺寸(<=0 视为无上限)。
         * @return 受约束后的目标几何矩形。
         */
        static QRect constrainedGeometry(const QRect &initial_geometry, Qt::Edges edges, const QPoint &delta, const QSize &minimum_size, const QSize &maximum_size);

    private:
        QPointer<QWindow> window_;
        Qt::Edges edges_;
        QPoint initial_global_pos_;
        QRect initial_geometry_;
    };
}// namespace HandyWindow::Internal
