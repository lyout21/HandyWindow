#pragma once

#include "Core/WindowItemDelegate.h"

#include <HandyWindow/HandyWindowGlobal.h>

#include <QPointer>

class QWidget;

namespace HandyWindow::Internal
{
    /**
     * @brief WindowItemDelegate 的 QWidget 实现,适配 QWidget 体系的命中测试与几何查询。
     */
    class HANDY_WINDOW_EXPORT WidgetItemDelegate final : public WindowItemDelegate
    {
    public:
        /**
         * @brief 使用宿主 QWidget 构造代理。
         * @param host_widget 宿主 QWidget,后续所有查询都基于该控件展开。
         */
        explicit WidgetItemDelegate(QWidget *host_widget);

        /**
         * @brief 返回宿主 QWidget。
         * @return 宿主 QWidget 指针,可能为 nullptr。
         */
        QObject *hostObject() const override;

        /**
         * @brief 返回宿主 QWidget 对应的 QWindow。
         * @return QWindow 指针,可能为 nullptr。
         */
        QWindow *hostWindow() const override;

        /**
         * @brief 返回宿主 QWidget 的内部 WinId。
         * @return 原生窗口句柄,无效时返回 0。
         */
        WId nativeWindowId() const override;

        /**
         * @brief 判断对象是否是位于指定窗口下的 QWidget。
         * @param item 待判断对象。
         * @param window 目标窗口。
         * @return 属于该窗口的 QWidget 返回 true,否则返回 false。
         */
        bool belongsToWindow(const QObject *item, const QWindow *window) const override;

        /**
         * @brief 判断对象是否在宿主 QWidget 内可见。
         * @param item 待判断对象。
         * @return 可见返回 true,否则返回 false。
         */
        bool isVisible(const QObject *item) const override;

        /**
         * @brief 判断对象是否可用(enabled)。
         * @param item 待判断对象。
         * @return 可用返回 true,否则返回 false。
         */
        bool isEnabled(const QObject *item) const override;

        /**
         * @brief 返回对象相对宿主 QWidget 的几何矩形。
         * @param item 目标对象。
         * @return 对象在宿主窗口坐标系下的矩形,无效时返回空矩形。
         */
        QRect geometryInWindow(const QObject *item) const override;

        /**
         * @brief 将全局坐标映射为宿主 QWidget 内坐标。
         * @param global_pos 屏幕全局坐标。
         * @return 宿主控件局部坐标。
         */
        QPoint mapFromGlobal(const QPoint &global_pos) const override;

    private:
        QPointer<QWidget> host_widget_;
    };
}// namespace HandyWindow::Internal
