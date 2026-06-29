#include <HandyWindow/StyleAgent.h>

#include "QtCompat.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPalette>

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
        StyleAgent::SystemTheme detectSystemTheme()
        {
#ifdef Q_OS_WIN
            HIGHCONTRASTW high_contrast{};
            high_contrast.cbSize = sizeof(high_contrast);
            if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high_contrast), &high_contrast, 0) && (high_contrast.dwFlags & HCF_HIGHCONTRASTON))
            {
                return StyleAgent::SystemTheme::HighContrast;
            }

            DWORD light_theme = 1;
            DWORD value_size = sizeof(light_theme);
            if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light_theme, &value_size) == ERROR_SUCCESS)
            {
                return light_theme == 0 ? StyleAgent::SystemTheme::Dark : StyleAgent::SystemTheme::Light;
            }
#endif
#ifdef Q_OS_LINUX
            return StyleAgent::SystemTheme::Unknown;
#endif
            if (!QGuiApplication::instance())
            {
                return StyleAgent::SystemTheme::Unknown;
            }
            const QColor window_color = QGuiApplication::palette().color(QPalette::Window);
            return window_color.lightness() < 128 ? StyleAgent::SystemTheme::Dark : StyleAgent::SystemTheme::Light;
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
                return QGuiApplication::palette().color(QPalette::Highlight);
            }
            return {};
        }

        /**
         * @brief 探测系统推荐的标题栏高度(像素)。
         * @return 推荐的标题栏高度。
         */
        int detectTitleBarPreferredHeight()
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
     * @brief StyleAgent 的私有实现,负责快照样式信息并监听系统事件。
     */
    class StyleAgentPrivate :
#ifdef Q_OS_WIN
            public QAbstractNativeEventFilter,
#endif
            public QObject
    {
    public:
        /**
         * @brief 构造私有实现,采集首批样式快照并安装事件过滤器。
         * @param owner 外部的 StyleAgent 实例。
         */
        explicit StyleAgentPrivate(StyleAgent *owner)
            : QObject(owner)
            , q(owner)
            , theme(detectSystemTheme())
            , accent(detectAccentColor())
            , title_bar_height(detectTitleBarPreferredHeight())
        {
            if (qGuiApp)
            {
                qGuiApp->installEventFilter(this);
            }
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
        ~StyleAgentPrivate() override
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
            const int current_height = detectTitleBarPreferredHeight();
            if (current_height != title_bar_height)
            {
                title_bar_height = current_height;
                emit q->titleBarPreferredHeightChanged(title_bar_height);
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

        StyleAgent *q;
        StyleAgent::SystemTheme theme;
        QColor accent;
        int title_bar_height;
    };

    /**
     * @brief 构造样式代理对象。
     * @param parent Qt 父对象。
     */
    StyleAgent::StyleAgent(QObject *parent)
        : QObject(parent)
        , d_(std::make_unique<StyleAgentPrivate>(this))
    {
    }

    /**
     * @brief 析构样式代理对象。
     */
    StyleAgent::~StyleAgent() = default;

    /**
     * @brief 获取当前系统主题。
     * @return 当前检测到的 SystemTheme 枚举值。
     */
    StyleAgent::SystemTheme StyleAgent::systemTheme() const
    {
        return d_->theme;
    }

    /**
     * @brief 获取系统当前的强调色。
     * @return 系统强调色对应的 QColor。
     */
    QColor StyleAgent::accentColor() const
    {
        return d_->accent;
    }

    /**
     * @brief 获取当前系统推荐的标题栏高度(逻辑像素)。
     * @return 推荐的标题栏高度。
     */
    int StyleAgent::titleBarPreferredHeight() const
    {
        return d_->title_bar_height;
    }
}// namespace HandyWindow
