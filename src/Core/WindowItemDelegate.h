#pragma once

#include <QPoint>
#include <QRect>
#include <QtGui/qwindowdefs.h>

class QObject;
class QWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief 抽象出 QWidget / QQuickWindow 之间的差异,供窗口上下文以统一接口访问宿主对象。
     */
    class WindowItemDelegate
    {
    public:
        /**
         * @brief 虚析构,默认实现。
         */
        virtual ~WindowItemDelegate() = default;

        /**
         * @brief 返回宿主对象指针(QWidget 或 QQuickWindow)。
         * @return 宿主对象指针,可能为 nullptr。
         */
        virtual QObject *hostObject() const = 0;

        /**
         * @brief 返回宿主对象对应的 QWindow。
         * @return QWindow 指针,可能为 nullptr。
         */
        virtual QWindow *hostWindow() const = 0;

        /**
         * @brief 返回宿主对象的原生窗口句柄(WId)。
         * @return 原生窗口句柄,无效时返回 0。
         */
        virtual WId nativeWindowId() const = 0;

        /**
         * @brief 判断对象是否属于指定的 QWindow。
         * @param item 待判断对象。
         * @param window 目标窗口。
         * @return 属于该窗口返回 true,否则返回 false。
         */
        virtual bool belongsToWindow(const QObject *item, const QWindow *window) const = 0;

        /**
         * @brief 判断对象是否可见。
         * @param item 待判断对象。
         * @return 可见返回 true,否则返回 false。
         */
        virtual bool isVisible(const QObject *item) const = 0;

        /**
         * @brief 判断对象是否可用(enabled)。
         * @param item 待判断对象。
         * @return 可用返回 true,否则返回 false。
         */
        virtual bool isEnabled(const QObject *item) const = 0;

        /**
         * @brief 返回对象相对窗口的几何矩形。
         * @param item 目标对象。
         * @return 对象在窗口坐标系下的矩形,无效时返回空矩形。
         */
        virtual QRect geometryInWindow(const QObject *item) const = 0;

        /**
         * @brief 将全局坐标映射为窗口坐标。
         * @param global_pos 全局屏幕坐标。
         * @return 窗口坐标。
         */
        virtual QPoint mapFromGlobal(const QPoint &global_pos) const = 0;
    };
}// namespace HandyWindow::Internal
