#include "QuickWindowDelegate.h"

#include <QQuickItem>
#include <QQuickWindow>

namespace HandyWindow::Internal
{
    /**
     * @brief 使用宿主 QQuickWindow 构造代理。
     * @param host_window 宿主 QQuickWindow,后续所有查询都基于该窗口展开。
     */
    QuickWindowDelegate::QuickWindowDelegate(QQuickWindow *host_window)
        : host_window_(host_window)
    {
    }

    /**
     * @brief 返回宿主 QQuickWindow。
     * @return 宿主 QQuickWindow 指针,可能为 nullptr。
     */
    QObject *QuickWindowDelegate::hostObject() const
    {
        return host_window_;
    }

    /**
     * @brief 返回宿主 QQuickWindow 自身作为 QWindow。
     * @return QWindow 指针,可能为 nullptr。
     */
    QWindow *QuickWindowDelegate::hostWindow() const
    {
        return host_window_;
    }

    /**
     * @brief 返回宿主窗口的 WinId。
     * @return 原生窗口句柄,无效时返回 0。
     */
    WId QuickWindowDelegate::nativeWindowId() const
    {
        return host_window_ ? host_window_->winId() : 0;
    }

    /**
     * @brief 判断对象是否是位于宿主窗口下的 QQuickItem。
     * @param item 待判断对象。
     * @param window 目标窗口。
     * @return 属于该窗口的 QQuickItem 返回 true,否则返回 false。
     */
    bool QuickWindowDelegate::belongsToWindow(const QObject *item, const QWindow *window) const
    {
        if (item == host_window_ && window == host_window_)
        {
            return true;
        }
        const auto quick_item = qobject_cast<const QQuickItem *>(item);
        return quick_item && quick_item->window() == host_window_ && window == host_window_;
    }

    /**
     * @brief 判断 Item 是否可见且具备不透明度。
     * @param item 待判断对象。
     * @return 可见返回 true,否则返回 false。
     */
    bool QuickWindowDelegate::isVisible(const QObject *item) const
    {
        const auto quick_item = qobject_cast<const QQuickItem *>(item);
        return quick_item && quick_item->isVisible() && quick_item->opacity() > 0.0;
    }

    /**
     * @brief 判断 Item 是否可用(enabled)。
     * @param item 待判断对象。
     * @return 可用返回 true,否则返回 false。
     */
    bool QuickWindowDelegate::isEnabled(const QObject *item) const
    {
        const auto quick_item = qobject_cast<const QQuickItem *>(item);
        return quick_item && quick_item->isEnabled();
    }

    /**
     * @brief 返回 Item 在场景坐标下的对齐矩形。
     * @param item 目标对象。
     * @return Item 在场景坐标系下的矩形,无效时返回空矩形。
     */
    QRect QuickWindowDelegate::geometryInWindow(const QObject *item) const
    {
        const auto quick_item = qobject_cast<const QQuickItem *>(item);
        if (!quick_item)
        {
            return {};
        }
        return quick_item->mapRectToScene(quick_item->boundingRect()).toAlignedRect();
    }

    /**
     * @brief 将全局坐标映射为宿主窗口内坐标。
     * @param global_pos 屏幕全局坐标。
     * @return 宿主窗口局部坐标。
     */
    QPoint QuickWindowDelegate::mapFromGlobal(const QPoint &global_pos) const
    {
        return host_window_ ? host_window_->mapFromGlobal(global_pos) : QPoint();
    }
}// namespace HandyWindow::Internal
