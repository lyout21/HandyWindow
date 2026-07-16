#include "WidgetWindowDelegate.h"

#include <QWidget>
#include <QWindow>

namespace HandyWindow::Internal
{
    /**
     * @brief 使用宿主 QWidget 构造代理。
     * @param host_widget 宿主 QWidget,后续所有查询都基于该控件展开。
     */
    WidgetWindowDelegate::WidgetWindowDelegate(QWidget *host_widget)
        : host_widget_(host_widget)
    {
    }

    /**
     * @brief 返回宿主 QWidget。
     * @return 宿主 QWidget 指针,可能为 nullptr。
     */
    QObject *WidgetWindowDelegate::hostObject() const
    {
        return host_widget_;
    }

    /**
     * @brief 返回宿主 QWidget 对应的 QWindow。
     * @return QWindow 指针,可能为 nullptr。
     */
    QWindow *WidgetWindowDelegate::hostWindow() const
    {
        return host_widget_ ? host_widget_->windowHandle() : nullptr;
    }

    /**
     * @brief 返回宿主 QWidget 的内部 WinId。
     * @return 原生窗口句柄,无效时返回 0。
     */
    WId WidgetWindowDelegate::nativeWindowId() const
    {
        return host_widget_ ? host_widget_->internalWinId() : 0;
    }

    /**
     * @brief 判断对象是否是位于指定窗口下的 QWidget。
     * @param item 待判断对象。
     * @param window 目标窗口。
     * @return 属于该窗口的 QWidget 返回 true,否则返回 false。
     */
    bool WidgetWindowDelegate::belongsToWindow(const QObject *item, const QWindow *window) const
    {
        const auto widget = qobject_cast<const QWidget *>(item);
        return widget && host_widget_ && widget->window() == host_widget_ && host_widget_->windowHandle() == window;
    }

    /**
     * @brief 判断对象是否在宿主 QWidget 内可见。
     * @param item 待判断对象。
     * @return 可见返回 true,否则返回 false。
     */
    bool WidgetWindowDelegate::isVisible(const QObject *item) const
    {
        const auto widget = qobject_cast<const QWidget *>(item);
        return widget && host_widget_ && widget->isVisibleTo(host_widget_);
    }

    /**
     * @brief 判断对象是否可用(enabled)。
     * @param item 待判断对象。
     * @return 可用返回 true,否则返回 false。
     */
    bool WidgetWindowDelegate::isEnabled(const QObject *item) const
    {
        const auto widget = qobject_cast<const QWidget *>(item);
        return widget && widget->isEnabled();
    }

    /**
     * @brief 返回对象相对宿主 QWidget 的几何矩形。
     * @param item 目标对象。
     * @return 对象在宿主窗口坐标系下的矩形,无效时返回空矩形。
     */
    QRect WidgetWindowDelegate::geometryInWindow(const QObject *item) const
    {
        const auto widget = qobject_cast<const QWidget *>(item);
        if (!widget || !host_widget_)
        {
            return {};
        }
        const QPoint top_left = widget->mapTo(host_widget_, QPoint(0, 0));
        return QRect(top_left, widget->size());
    }

    /**
     * @brief 将全局坐标映射为宿主 QWidget 内坐标。
     * @param global_pos 屏幕全局坐标。
     * @return 宿主控件局部坐标。
     */
    QPoint WidgetWindowDelegate::mapFromGlobal(const QPoint &global_pos) const
    {
        return host_widget_ ? host_widget_->mapFromGlobal(global_pos) : QPoint();
    }
}// namespace HandyWindow::Internal
