#include <HandyWindow/WidgetWindowShell.h>

#include "Core/WindowContext.h"
#include "Core/WindowContextFactory.h"
#include "WidgetWindowDelegate.h"

#include <QLoggingCategory>
#include <QPointer>
#include <QWidget>
#include <QWindow>

Q_LOGGING_CATEGORY(lcHandyWindowShell, "handywindow.shell")

namespace
{
    constexpr auto kShellProperty = "_handy_window_shell";

    // 保持 Widgets 公开的 CaptionButton 与内部枚举二进制兼容。
    // 一旦新增枚举值,下方的 static_assert 会强制更新 toInternal(),
    // 避免在没人察觉的情况下静默映射为 Unknown。
    using PublicButton = HandyWindow::WidgetWindowShell::CaptionButton;
    using InternalButton = HandyWindow::Internal::CaptionButton;

    static_assert(static_cast<int>(PublicButton::Unknown) == static_cast<int>(InternalButton::Unknown), "CaptionButton::Unknown mismatch");
    static_assert(static_cast<int>(PublicButton::Icon) == static_cast<int>(InternalButton::Icon), "CaptionButton::Icon mismatch");
    static_assert(static_cast<int>(PublicButton::Help) == static_cast<int>(InternalButton::Help), "CaptionButton::Help mismatch");
    static_assert(static_cast<int>(PublicButton::Minimize) == static_cast<int>(InternalButton::Minimize), "CaptionButton::Minimize mismatch");
    static_assert(static_cast<int>(PublicButton::Maximize) == static_cast<int>(InternalButton::Maximize), "CaptionButton::Maximize mismatch");
    static_assert(static_cast<int>(PublicButton::Close) == static_cast<int>(InternalButton::Close), "CaptionButton::Close mismatch");

    /**
     * @brief 将公开 CaptionButton 转换为内部枚举。
     * @param button 公开 API 的枚举值。
     * @return 对应的内部 CaptionButton 枚举值。
     */
    InternalButton toInternal(PublicButton button)
    {
        switch (button)
        {
            case PublicButton::Icon:
                return InternalButton::Icon;
            case PublicButton::Help:
                return InternalButton::Help;
            case PublicButton::Minimize:
                return InternalButton::Minimize;
            case PublicButton::Maximize:
                return InternalButton::Maximize;
            case PublicButton::Close:
                return InternalButton::Close;
            case PublicButton::Unknown:
                return InternalButton::Unknown;
        }
        return InternalButton::Unknown;
    }
}// namespace

namespace HandyWindow
{
    /**
     * @brief WidgetWindowShell 的私有数据,保存绑定的窗口与平台上下文。
     */
    class WidgetWindowShellPrivate
    {
    public:
        QPointer<QWidget> window;
        std::unique_ptr<Internal::WindowContext> context;
    };

    /**
     * @brief 构造无边框窗口代理对象。
     * @param parent Qt 父对象。
     */
    WidgetWindowShell::WidgetWindowShell(QObject *parent)
        : QObject(parent)
        , d_(std::make_unique<WidgetWindowShellPrivate>())
    {
    }

    /**
     * @brief 析构对象,并在必要时清除窗口上的代理标记。
     */
    WidgetWindowShell::~WidgetWindowShell()
    {
        if (d_->window && d_->window->property(kShellProperty).value<QObject *>() == this)
        {
            d_->window->setProperty(kShellProperty, {});
        }
    }

    /**
     * @brief 将代理绑定到指定的顶层 QWidget,初始化平台窗口上下文。
     * @param window 需要被代理接管的顶层 QWidget。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool WidgetWindowShell::attachTo(QWidget *window)
    {
        if (!window || !window->isWindow())
        {
            qCWarning(lcHandyWindowShell) << "attachTo requires a top-level QWidget";
            return false;
        }
        if (d_->window)
        {
            return d_->window == window && isAttached();
        }

        QObject *installed_shell = window->property(kShellProperty).value<QObject *>();
        if (installed_shell && installed_shell != this)
        {
            qCWarning(lcHandyWindowShell) << "The window already has a HandyWindow shell";
            return false;
        }

        window->winId();
        QWindow *window_handle = window->windowHandle();
        if (!window_handle)
        {
            qCWarning(lcHandyWindowShell) << "Unable to create the native window handle";
            return false;
        }

        auto context = Internal::createWindowContext(std::make_unique<Internal::WidgetWindowDelegate>(window));
        if (!context || !context->attachTo(window_handle))
        {
            qCWarning(lcHandyWindowShell) << "Unable to initialize a platform window context";
            return false;
        }

        d_->window = window;
        d_->context = std::move(context);
        window->setProperty(kShellProperty, QVariant::fromValue<QObject *>(this));
        connect(window, &QObject::destroyed, this, [this] {
            d_->context.reset();
            d_->window.clear();
            emit attachedChanged(false);
        });
        emit attachedChanged(true);
        return true;
    }

    /**
     * @brief 判断代理是否已成功初始化并可用。
     * @return 可用返回 true,否则返回 false。
     */
    bool WidgetWindowShell::isAttached() const
    {
        return d_->window && d_->context && d_->context->isAttached();
    }

    /**
     * @brief 获取当前已设置的标题栏控件。
     * @return 标题栏控件指针,未设置返回 nullptr。
     */
    QWidget *WidgetWindowShell::captionArea() const
    {
        return d_->context ? qobject_cast<QWidget *>(d_->context->captionArea()) : nullptr;
    }

    /**
     * @brief 设置作为标题栏的控件,变更后发出 captionAreaChanged 信号。
     * @param widget 新的标题栏控件,传入 nullptr 表示清除。
     */
    void WidgetWindowShell::setCaptionArea(QWidget *widget)
    {
        if (!d_->context || d_->context->captionArea() == widget || !d_->context->setCaptionArea(widget))
        {
            return;
        }
        emit captionAreaChanged(widget);
    }

    /**
     * @brief 获取指定系统按钮对应的控件。
     * @param button 系统按钮类型。
     * @return 关联的控件指针,未设置返回 nullptr。
     */
    QWidget *WidgetWindowShell::captionButton(CaptionButton button) const
    {
        return d_->context ? qobject_cast<QWidget *>(d_->context->captionButton(toInternal(button))) : nullptr;
    }

    /**
     * @brief 设置指定系统按钮对应的控件,变更后发出 captionButtonChanged 信号。
     * @param button 系统按钮类型。
     * @param widget 新的关联控件,传入 nullptr 表示清除。
     */
    void WidgetWindowShell::setCaptionButton(CaptionButton button, QWidget *widget)
    {
        if (!d_->context || d_->context->captionButton(toInternal(button)) == widget || !d_->context->setCaptionButton(toInternal(button), widget))
        {
            return;
        }
        emit captionButtonChanged(button, widget);
    }

    /**
     * @brief 判断指定控件是否已被标记为命中测试可见。
     * @param widget 待查询控件。
     * @return 已注册为命中可见返回 true,否则返回 false。
     */
    bool WidgetWindowShell::isCaptionInteractive(const QWidget *widget) const
    {
        return d_->context && d_->context->isCaptionInteractive(widget);
    }

    /**
     * @brief 标记或取消标记控件为命中测试可见。
     * @param widget 目标控件。
     * @param visible true 注册,false 取消注册。
     */
    void WidgetWindowShell::setCaptionInteractive(QWidget *widget, bool visible)
    {
        if (d_->context)
        {
            d_->context->setCaptionInteractive(widget, visible);
        }
    }

    /**
     * @brief 查询窗口属性。
     * @param key 属性键名。
     * @return 属性值,未识别的键返回无效 QVariant。
     */
    QVariant WidgetWindowShell::windowAttribute(const QString &key) const
    {
        return d_->context ? d_->context->windowAttribute(key) : QVariant();
    }

    /**
     * @brief 设置窗口属性,成功时发出 windowAttributeChanged 信号。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool WidgetWindowShell::setWindowAttribute(const QString &key, const QVariant &value)
    {
        if (!d_->context || !d_->context->setWindowAttribute(key, value))
        {
            return false;
        }
        emit windowAttributeChanged(key, value);
        return true;
    }

    /**
     * @brief 在指定的全局位置显示原生系统菜单。
     * @param global_pos 菜单弹出位置(屏幕全局坐标)。
     */
    void WidgetWindowShell::showSystemMenu(const QPoint &global_pos)
    {
        if (d_->context)
        {
            d_->context->showSystemMenu(global_pos);
        }
    }

    /**
     * @brief 将窗口居中显示在所在屏幕。
     */
    void WidgetWindowShell::centerOnScreen()
    {
        if (d_->context)
        {
            d_->context->centerOnScreen();
        }
    }

    /**
     * @brief 将窗口提升为前台并请求激活。
     */
    void WidgetWindowShell::activateWindow()
    {
        if (d_->context)
        {
            d_->context->activateWindow();
        }
    }
}// namespace HandyWindow
