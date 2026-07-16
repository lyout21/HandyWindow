#pragma once

#include <HandyWindow/HandyWindowGlobal.h>
#include <HandyWindow/StyleMonitor.h>

#include <QProcessEnvironment>

namespace HandyWindow::Internal
{
    /**
     * @brief 从 Linux 桌面环境提示中解析系统主题。
     * @param environment 待解析的环境变量集合。
     * @return 解析成功返回主题,无法判断时返回 Unknown。
     */
    HANDY_WINDOW_CORE_EXPORT StyleMonitor::SystemTheme detectLinuxSystemTheme(const QProcessEnvironment &environment);
}// namespace HandyWindow::Internal
