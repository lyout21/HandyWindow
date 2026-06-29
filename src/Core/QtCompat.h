#pragma once

#include <QMouseEvent>
#include <QtGlobal>

namespace HandyWindow::Internal
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    using NativeEventResult = qintptr;
#else
    using NativeEventResult = long;
#endif

    /**
     * @brief 返回鼠标事件的全局位置,兼容 Qt5 与 Qt6 的不同 API。
     * @param event 鼠标事件指针。
     * @return 全局屏幕坐标。
     */
    inline QPoint mouseGlobalPosition(const QMouseEvent *event)
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        return event->globalPosition().toPoint();
#else
        return event->globalPos();
#endif
    }

    /**
     * @brief 返回鼠标事件的局部位置,兼容 Qt5 与 Qt6 的不同 API。
     * @param event 鼠标事件指针。
     * @return 事件接收对象的局部坐标。
     */
    inline QPoint mouseLocalPosition(const QMouseEvent *event)
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        return event->position().toPoint();
#else
        return event->pos();
#endif
    }
}// namespace HandyWindow::Internal
