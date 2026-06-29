#include <HandyWindow/FramelessWindowAgent.h>

#include "Core/AbstractWindowContext.h"
#include "Core/WindowContextFactory.h"
#include "WidgetItemDelegate.h"

#include <QLoggingCategory>
#include <QPointer>
#include <QWidget>
#include <QWindow>

Q_LOGGING_CATEGORY(lcHandyWindowAgent, "handywindow.agent")

namespace
{
    constexpr auto kAgentProperty = "_handy_window_agent";

    // 保持 Widgets 公开的 SystemButton 与内部枚举二进制兼容。
    // 一旦新增枚举值,下方的 static_assert 会强制更新 toInternal(),
    // 避免在没人察觉的情况下静默映射为 Unknown。
    using PublicButton = HandyWindow::FramelessWindowAgent::SystemButton;
    using InternalButton = HandyWindow::Internal::SystemButton;

    static_assert(static_cast<int>(PublicButton::Unknown) == static_cast<int>(InternalButton::Unknown), "SystemButton::Unknown mismatch");
    static_assert(static_cast<int>(PublicButton::WindowIcon) == static_cast<int>(InternalButton::WindowIcon), "SystemButton::WindowIcon mismatch");
    static_assert(static_cast<int>(PublicButton::Help) == static_cast<int>(InternalButton::Help), "SystemButton::Help mismatch");
    static_assert(static_cast<int>(PublicButton::Minimize) == static_cast<int>(InternalButton::Minimize), "SystemButton::Minimize mismatch");
    static_assert(static_cast<int>(PublicButton::Maximize) == static_cast<int>(InternalButton::Maximize), "SystemButton::Maximize mismatch");
    static_assert(static_cast<int>(PublicButton::Close) == static_cast<int>(InternalButton::Close), "SystemButton::Close mismatch");

    /**
     * @brief 将公开 SystemButton 转换为内部枚举。
     * @param button 公开 API 的枚举值。
     * @return 对应的内部 SystemButton 枚举值。
     */
    InternalButton toInternal(PublicButton button)
    {
        switch (button)
        {
            case PublicButton::WindowIcon:
                return InternalButton::WindowIcon;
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
     * @brief FramelessWindowAgent 的私有数据,保存绑定的窗口与平台上下文。
     */
    class FramelessWindowAgentPrivate
    {
    public:
        QPointer<QWidget> window;
        std::unique_ptr<Internal::AbstractWindowContext> context;
    };

    /**
     * @brief 构造无边框窗口代理对象。
     * @param parent Qt 父对象。
     */
    FramelessWindowAgent::FramelessWindowAgent(QObject *parent)
        : QObject(parent)
        , d_(std::make_unique<FramelessWindowAgentPrivate>())
    {
    }

    /**
     * @brief 析构对象,并在必要时清除窗口上的代理标记。
     */
    FramelessWindowAgent::~FramelessWindowAgent()
    {
        if (d_->window && d_->window->property(kAgentProperty).value<QObject *>() == this)
        {
            d_->window->setProperty(kAgentProperty, {});
        }
    }

    /**
     * @brief 将代理绑定到指定的顶层 QWidget,初始化平台窗口上下文。
     * @param window 需要被代理接管的顶层 QWidget。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool FramelessWindowAgent::setup(QWidget *window)
    {
        if (!window || !window->isWindow())
        {
            qCWarning(lcHandyWindowAgent) << "setup requires a top-level QWidget";
            return false;
        }
        if (d_->window)
        {
            return d_->window == window && isReady();
        }

        QObject *installed_agent = window->property(kAgentProperty).value<QObject *>();
        if (installed_agent && installed_agent != this)
        {
            qCWarning(lcHandyWindowAgent) << "The window already has a HandyWindow agent";
            return false;
        }

        window->winId();
        QWindow *window_handle = window->windowHandle();
        if (!window_handle)
        {
            qCWarning(lcHandyWindowAgent) << "Unable to create the native window handle";
            return false;
        }

        auto context = Internal::createWindowContext(std::make_unique<Internal::WidgetItemDelegate>(window));
        if (!context || !context->setup(window_handle))
        {
            qCWarning(lcHandyWindowAgent) << "Unable to initialize a platform window context";
            return false;
        }

        d_->window = window;
        d_->context = std::move(context);
        window->setProperty(kAgentProperty, QVariant::fromValue<QObject *>(this));
        connect(window, &QObject::destroyed, this, [this] {
            d_->context.reset();
            d_->window.clear();
            emit readyChanged(false);
        });
        emit readyChanged(true);
        return true;
    }

    /**
     * @brief 判断代理是否已成功初始化并可用。
     * @return 可用返回 true,否则返回 false。
     */
    bool FramelessWindowAgent::isReady() const
    {
        return d_->window && d_->context && d_->context->isReady();
    }

    /**
     * @brief 获取当前已设置的标题栏控件。
     * @return 标题栏控件指针,未设置返回 nullptr。
     */
    QWidget *FramelessWindowAgent::titleBar() const
    {
        return d_->context ? qobject_cast<QWidget *>(d_->context->titleBar()) : nullptr;
    }

    /**
     * @brief 设置作为标题栏的控件,变更后发出 titleBarChanged 信号。
     * @param widget 新的标题栏控件,传入 nullptr 表示清除。
     */
    void FramelessWindowAgent::setTitleBar(QWidget *widget)
    {
        if (!d_->context || d_->context->titleBar() == widget || !d_->context->setTitleBar(widget))
        {
            return;
        }
        emit titleBarChanged(widget);
    }

    /**
     * @brief 获取指定系统按钮对应的控件。
     * @param button 系统按钮类型。
     * @return 关联的控件指针,未设置返回 nullptr。
     */
    QWidget *FramelessWindowAgent::systemButton(SystemButton button) const
    {
        return d_->context ? qobject_cast<QWidget *>(d_->context->systemButton(toInternal(button))) : nullptr;
    }

    /**
     * @brief 设置指定系统按钮对应的控件,变更后发出 systemButtonChanged 信号。
     * @param button 系统按钮类型。
     * @param widget 新的关联控件,传入 nullptr 表示清除。
     */
    void FramelessWindowAgent::setSystemButton(SystemButton button, QWidget *widget)
    {
        if (!d_->context || d_->context->systemButton(toInternal(button)) == widget || !d_->context->setSystemButton(toInternal(button), widget))
        {
            return;
        }
        emit systemButtonChanged(button, widget);
    }

    /**
     * @brief 判断指定控件是否已被标记为命中测试可见。
     * @param widget 待查询控件。
     * @return 已注册为命中可见返回 true,否则返回 false。
     */
    bool FramelessWindowAgent::isHitTestVisible(const QWidget *widget) const
    {
        return d_->context && d_->context->isHitTestVisible(widget);
    }

    /**
     * @brief 标记或取消标记控件为命中测试可见。
     * @param widget 目标控件。
     * @param visible true 注册,false 取消注册。
     */
    void FramelessWindowAgent::setHitTestVisible(QWidget *widget, bool visible)
    {
        if (d_->context)
        {
            d_->context->setHitTestVisible(widget, visible);
        }
    }

    /**
     * @brief 查询窗口属性。
     * @param key 属性键名。
     * @return 属性值,未识别的键返回无效 QVariant。
     */
    QVariant FramelessWindowAgent::windowAttribute(const QString &key) const
    {
        return d_->context ? d_->context->windowAttribute(key) : QVariant();
    }

    /**
     * @brief 设置窗口属性,成功时发出 windowAttributeChanged 信号。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool FramelessWindowAgent::setWindowAttribute(const QString &key, const QVariant &value)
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
    void FramelessWindowAgent::showSystemMenu(const QPoint &global_pos)
    {
        if (d_->context)
        {
            d_->context->showSystemMenu(global_pos);
        }
    }

    /**
     * @brief 将窗口居中显示在所在屏幕。
     */
    void FramelessWindowAgent::centralize()
    {
        if (d_->context)
        {
            d_->context->centralize();
        }
    }

    /**
     * @brief 将窗口提升为前台并请求激活。
     */
    void FramelessWindowAgent::raiseWindow()
    {
        if (d_->context)
        {
            d_->context->raiseWindow();
        }
    }
}// namespace HandyWindow
