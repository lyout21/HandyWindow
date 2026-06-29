#pragma once

#include "Core/WindowItemDelegate.h"

#include <QPointer>

class QQuickWindow;

namespace HandyWindow::Internal
{
    /**
     * @brief WindowItemDelegate 的 QQuickWindow 实现,适配 Quick 体系的命中测试与几何查询。
     */
    class QuickItemDelegate final : public WindowItemDelegate
    {
    public:
        /**
         * @brief 使用宿主 QQuickWindow 构造代理。
         * @param host_window 宿主 QQuickWindow,后续所有查询都基于该窗口展开。
         */
        explicit QuickItemDelegate(QQuickWindow *host_window);

        /**
         * @brief 返回宿主 QQuickWindow。
         * @return 宿主 QQuickWindow 指针,可能为 nullptr。
         */
        QObject *hostObject() const override;

        /**
         * @brief 返回宿主 QQuickWindow 自身作为 QWindow。
         * @return QWindow 指针,可能为 nullptr。
         */
        QWindow *hostWindow() const override;

        /**
         * @brief 返回宿主窗口的 WinId。
         * @return 原生窗口句柄,无效时返回 0。
         */
        WId nativeWindowId() const override;

        /**
         * @brief 判断对象是否是位于宿主窗口下的 QQuickItem。
         * @param item 待判断对象。
         * @param window 目标窗口。
         * @return 属于该窗口的 QQuickItem 返回 true,否则返回 false。
         */
        bool belongsToWindow(const QObject *item, const QWindow *window) const override;

        /**
         * @brief 判断 Item 是否可见且具备不透明度。
         * @param item 待判断对象。
         * @return 可见返回 true,否则返回 false。
         */
        bool isVisible(const QObject *item) const override;

        /**
         * @brief 判断 Item 是否可用(enabled)。
         * @param item 待判断对象。
         * @return 可用返回 true,否则返回 false。
         */
        bool isEnabled(const QObject *item) const override;

        /**
         * @brief 返回 Item 在场景坐标下的对齐矩形。
         * @param item 目标对象。
         * @return Item 在场景坐标系下的矩形,无效时返回空矩形。
         */
        QRect geometryInWindow(const QObject *item) const override;

        /**
         * @brief 将全局坐标映射为宿主窗口内坐标。
         * @param global_pos 屏幕全局坐标。
         * @return 宿主窗口局部坐标。
         */
        QPoint mapFromGlobal(const QPoint &global_pos) const override;

    private:
        QPointer<QQuickWindow> host_window_;
    };
}// namespace HandyWindow::Internal
