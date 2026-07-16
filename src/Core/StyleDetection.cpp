#include "StyleDetection.h"

#include <QStringList>

namespace HandyWindow::Internal
{
    namespace
    {
        /**
         * @brief 将桌面主题提示映射到公开主题枚举。
         * @param hint 桌面环境提供的主题名称或变体。
         * @return 解析成功返回主题,无法判断时返回 Unknown。
         */
        StyleMonitor::SystemTheme themeFromHint(const QString &hint)
        {
            const QString normalized_hint = hint.trimmed().toLower();
            if (normalized_hint.isEmpty())
            {
                return StyleMonitor::SystemTheme::Unknown;
            }
            if (normalized_hint.contains(QStringLiteral("highcontrast")) || normalized_hint.contains(QStringLiteral("high-contrast")))
            {
                return StyleMonitor::SystemTheme::HighContrast;
            }
            if (normalized_hint.contains(QStringLiteral("dark")))
            {
                return StyleMonitor::SystemTheme::Dark;
            }
            if (normalized_hint.contains(QStringLiteral("light")))
            {
                return StyleMonitor::SystemTheme::Light;
            }
            return StyleMonitor::SystemTheme::Unknown;
        }
    }// namespace

    /**
     * @brief 从 Linux 桌面环境提示中解析系统主题。
     * @param environment 待解析的环境变量集合。
     * @return 解析成功返回主题,无法判断时返回 Unknown。
     */
    StyleMonitor::SystemTheme detectLinuxSystemTheme(const QProcessEnvironment &environment)
    {
        const QStringList hints = {
                environment.value(QStringLiteral("QT_COLOR_SCHEME")),
                environment.value(QStringLiteral("GTK_THEME")),
                environment.value(QStringLiteral("KDE_COLOR_SCHEME")),
        };
        for (const QString &hint: hints)
        {
            const auto theme = themeFromHint(hint);
            if (theme != StyleMonitor::SystemTheme::Unknown)
            {
                return theme;
            }
        }
        return StyleMonitor::SystemTheme::Unknown;
    }
}// namespace HandyWindow::Internal
