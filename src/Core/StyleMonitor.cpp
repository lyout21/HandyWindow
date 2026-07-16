#include <HandyWindow/StyleMonitor.h>

#include "QtCompat.h"
#include "StyleDetection.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPalette>
#include <QProcessEnvironment>
#include <QStyleHints>

#ifdef Q_OS_WIN
    #include <dwmapi.h>
    #include <windows.h>
#endif

#include <cwchar>

namespace HandyWindow
{
    namespace
    {
        /**
         * @brief 探测当前系统主题(暗色/亮色/高对比度)。
         * @return 当前系统的主题枚举。
         */
        StyleMonitor::SystemTheme detectSystemTheme()
        {
#ifdef Q_OS_WIN
            HIGHCONTRASTW high_contrast{};
            high_contrast.cbSize = sizeof(high_contrast);
            if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high_contrast), &high_contrast, 0) && (high_contrast.dwFlags & HCF_HIGHCONTRASTON))
            {
                return StyleMonitor::SystemTheme::HighContrast;
            }

            DWORD light_theme = 1;
            DWORD value_size = sizeof(light_theme);
            if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light_theme, &value_size) == ERROR_SUCCESS)
            {
                return light_theme == 0 ? StyleMonitor::SystemTheme::Dark : StyleMonitor::SystemTheme::Light;
            }
#endif
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
            if (QGuiApplication::instance() && QGuiApplication::styleHints())
            {
                switch (QGuiApplication::styleHints()->colorScheme())
                {
                    case Qt::ColorScheme::Light:
                        return StyleMonitor::SystemTheme::Light;
                    case Qt::ColorScheme::Dark:
                        return StyleMonitor::SystemTheme::Dark;
                    case Qt::ColorScheme::Unknown:
                    default:
                        break;
                }
            }
#endif
#ifdef Q_OS_LINUX
            const auto linux_theme = Internal::detectLinuxSystemTheme(QProcessEnvironment::systemEnvironment());
            if (linux_theme != StyleMonitor::SystemTheme::Unknown)
            {
                return linux_theme;
            }
#endif
            if (!QGuiApplication::instance())
            {
                return StyleMonitor::SystemTheme::Unknown;
            }
            const QColor window_color = QGuiApplication::palette().color(QPalette::Window);
            return window_color.lightness() < 128 ? StyleMonitor::SystemTheme::Dark : StyleMonitor::SystemTheme::Light;
        }

        /**
         * @brief 探测当前系统的强调色。
         * @return 强调色对应的 QColor。
         */
        QColor detectAccentColor()
        {
#ifdef Q_OS_WIN
            DWORD colorization = 0;
            BOOL opaque = FALSE;
            if (SUCCEEDED(DwmGetColorizationColor(&colorization, &opaque)))
            {
                const int a = static_cast<int>((colorization >> 24) & 0xFF);
                const int r = static_cast<int>((colorization >> 16) & 0xFF);
                const int g = static_cast<int>((colorization >> 8) & 0xFF);
                const int b = static_cast<int>(colorization & 0xFF);
                return QColor(r, g, b, a);
            }
#endif
            if (QGuiApplication::instance())
            {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
                return QGuiApplication::palette().color(QPalette::Accent);
#else
                return QGuiApplication::palette().color(QPalette::Highlight);
#endif
            }
            return {};
        }

        /**
         * @brief 探测系统推荐的标题栏高度(像素)。
         * @return 推荐的标题栏高度。
         */
        int detectPreferredCaptionHeight()
        {
#ifdef Q_OS_WIN
            UINT dpi = 96;
            using GetDpiForSystemFn = UINT(WINAPI *)();
            if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
            {
                if (auto fn = reinterpret_cast<GetDpiForSystemFn>(GetProcAddress(user32, "GetDpiForSystem")))
                {
                    dpi = fn();
                }
            }
            const int caption = GetSystemMetricsForDpi(SM_CYCAPTION, dpi);
            const int frame = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi);
            return caption + 2 * frame;
#else
            return 30;
#endif
        }
    }// namespace

    /**
     * @brief StyleMonitor 的私有实现,负责快照样式信息并监听系统事件。
     */
    class StyleMonitorPrivate :
#ifdef Q_OS_WIN
        public QAbstractNativeEventFilter,
#endif
        public QObject
    {
    public:
        /**
         * @brief 构造私有实现,采集首批样式快照并安装事件过滤器。
         * @param owner 外部的 StyleMonitor 实例。
         */
        explicit StyleMonitorPrivate(StyleMonitor *owner)
            : QObject(owner)
            , q(owner)
            , theme(detectSystemTheme())
            , accent(detectAccentColor())
            , caption_height(detectPreferredCaptionHeight())
        {
            if (qGuiApp)
            {
                qGuiApp->installEventFilter(this);
            }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
            if (qGuiApp && qGuiApp->styleHints())
            {
                connect(qGuiApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) { refresh(); });
            }
#endif
#ifdef Q_OS_WIN
            if (QCoreApplication::instance())
            {
                QCoreApplication::instance()->installNativeEventFilter(this);
            }
#endif
        }

        /**
         * @brief 析构时移除原生事件过滤器。
         */
        ~StyleMonitorPrivate() override
        {
#ifdef Q_OS_WIN
            if (QCoreApplication::instance())
            {
                QCoreApplication::instance()->removeNativeEventFilter(this);
            }
#endif
        }

        /**
         * @brief 重新探测样式,并在变化时通过外部对象发出信号。
         */
        void refresh()
        {
            const auto current_theme = detectSystemTheme();
            if (current_theme != theme)
            {
                theme = current_theme;
                emit q->systemThemeChanged(theme);
            }
            const QColor current_accent = detectAccentColor();
            if (current_accent != accent)
            {
                accent = current_accent;
                emit q->accentColorChanged(accent);
            }
            const int current_height = detectPreferredCaptionHeight();
            if (current_height != caption_height)
            {
                caption_height = current_height;
                emit q->preferredCaptionHeightChanged(caption_height);
            }
        }

        /**
         * @brief 监听 Qt 调色板变化事件以触发样式刷新。
         * @param watched 被观察的对象。
         * @param event 事件指针。
         * @return 始终交回父类,返回是否吸收该事件。
         */
        bool eventFilter(QObject *watched, QEvent *event) override
        {
            if (watched == qGuiApp && event->type() == QEvent::ApplicationPaletteChange)
            {
                refresh();
            }
            return QObject::eventFilter(watched, event);
        }

#ifdef Q_OS_WIN
        /**
         * @brief 监听 Windows 主题、DWM 颜色、ImmersiveColorSet 等消息以触发刷新。
         * @param event_type 原生事件类型字符串。
         * @param message 原生消息指针(MSG*)。
         * @param result 原生过程的返回值出参。
         * @return 是否拦截事件,这里始终返回 false 以保留 Qt 的处理。
         */
        bool nativeEventFilter(const QByteArray &event_type, void *message, Internal::NativeEventResult *result) override
        {
            Q_UNUSED(event_type)
            Q_UNUSED(result)
            if (!message)
            {
                return false;
            }
            const auto *native_message = static_cast<const MSG *>(message);
            switch (native_message->message)
            {
                case WM_THEMECHANGED:
                case WM_DWMCOLORIZATIONCOLORCHANGED:
                case WM_SYSCOLORCHANGE:
                    refresh();
                    break;
                case WM_SETTINGCHANGE:
                    // ImmersiveColorSet 在切换明暗或强调色时广播。
                    // 直接整体刷新一遍,避免对来源做细分。
                    if (native_message->lParam && std::wcscmp(reinterpret_cast<const wchar_t *>(native_message->lParam), L"ImmersiveColorSet") == 0)
                    {
                        refresh();
                    }
                    break;
                default:
                    break;
            }
            return false;
        }
#endif

        StyleMonitor *q;
        StyleMonitor::SystemTheme theme;
        QColor accent;
        int caption_height;
    };

    /**
     * @brief 构造样式代理对象。
     * @param parent Qt 父对象。
     */
    StyleMonitor::StyleMonitor(QObject *parent)
        : QObject(parent)
        , d_(std::make_unique<StyleMonitorPrivate>(this))
    {
    }

    /**
     * @brief 析构样式代理对象。
     */
    StyleMonitor::~StyleMonitor() = default;

    /**
     * @brief 获取当前系统主题。
     * @return 当前检测到的 SystemTheme 枚举值。
     */
    StyleMonitor::SystemTheme StyleMonitor::systemTheme() const
    {
        return d_->theme;
    }

    /**
     * @brief 获取系统当前的强调色。
     * @return 系统强调色对应的 QColor。
     */
    QColor StyleMonitor::accentColor() const
    {
        return d_->accent;
    }

    /**
     * @brief 获取当前系统推荐的标题栏高度(逻辑像素)。
     * @return 推荐的标题栏高度。
     */
    int StyleMonitor::preferredCaptionHeight() const
    {
        return d_->caption_height;
    }
}// namespace HandyWindow
