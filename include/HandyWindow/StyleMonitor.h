#pragma once

#include <HandyWindow/HandyWindowGlobal.h>

#include <QColor>
#include <QObject>

#include <memory>

namespace HandyWindow
{
    class StyleMonitorPrivate;

    /**
     * @brief 提供系统主题、强调色、标题栏推荐高度等样式信息的代理类。
     */
    class HANDY_WINDOW_CORE_EXPORT StyleMonitor : public QObject
    {
        Q_OBJECT

    public:
        enum class SystemTheme
        {
            Unknown,
            Light,
            Dark,
            HighContrast,
        };
        Q_ENUM(SystemTheme)

        /**
         * @brief 构造样式代理对象。
         * @param parent Qt 父对象,用于自动内存回收。
         */
        explicit StyleMonitor(QObject *parent = nullptr);

        /**
         * @brief 析构样式代理对象。
         */
        ~StyleMonitor() override;

        HANDY_WINDOW_DISABLE_COPY(StyleMonitor)

        /**
         * @brief 获取当前系统主题(明亮/暗色/高对比度等)。
         * @return 当前检测到的 SystemTheme 枚举值。
         */
        SystemTheme systemTheme() const;

        /**
         * @brief 获取系统当前的强调色。
         * @return 系统强调色对应的 QColor。
         */
        QColor accentColor() const;

        /**
         * @brief 获取当前系统推荐的标题栏高度(逻辑像素)。
         * @return 推荐的标题栏高度。
         */
        int preferredCaptionHeight() const;

    signals:
        /**
         * @brief 系统主题发生变化时发出。
         * @param theme 变化后的新主题。
         */
        void systemThemeChanged(SystemTheme theme);

        /**
         * @brief 系统强调色发生变化时发出。
         * @param color 变化后的新强调色。
         */
        void accentColorChanged(const QColor &color);

        /**
         * @brief 系统推荐的标题栏高度变化时发出。
         * @param height 变化后的标题栏高度(逻辑像素)。
         */
        void preferredCaptionHeightChanged(int height);

    private:
        std::unique_ptr<StyleMonitorPrivate> d_;
    };
}// namespace HandyWindow
