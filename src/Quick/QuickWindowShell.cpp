#include <HandyWindow/QuickWindowShell.h>

#include "Core/WindowContext.h"
#include "Core/WindowContextFactory.h"
#include "QuickWindowDelegate.h"

#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

namespace
{
    constexpr auto kShellProperty = "_handy_window_shell";

    // 保持 Quick 公开的 CaptionButton 与内部枚举二进制兼容。
    // 一旦新增枚举值,下方的 static_assert 会强制更新 toInternal(),
    // 避免在没人察觉的情况下静默映射为 Unknown。
    using PublicButton = HandyWindow::QuickWindowShell::CaptionButton;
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
     * @brief QuickWindowShell 的私有数据,保存绑定的窗口与平台上下文。
     */
    class QuickWindowShellPrivate
    {
    public:
        QPointer<QQuickWindow> window;
        std::unique_ptr<Internal::WindowContext> context;
    };

    /**
     * @brief 构造 Quick 窗口代理对象。
     * @param parent Qt 父对象。
     */
    QuickWindowShell::QuickWindowShell(QObject *parent)
        : QObject(parent)
        , d_(std::make_unique<QuickWindowShellPrivate>())
    {
    }

    /**
     * @brief 析构对象,并在必要时清除窗口上的代理标记。
     */
    QuickWindowShell::~QuickWindowShell()
    {
        if (d_->window && d_->window->property(kShellProperty).value<QObject *>() == this)
        {
            d_->window->setProperty(kShellProperty, {});
        }
    }

    /**
     * @brief 将代理绑定到指定的 QQuickWindow,初始化平台窗口上下文。
     * @param window 需要被代理接管的 QQuickWindow。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool QuickWindowShell::attachTo(QQuickWindow *window)
    {
        if (!window)
        {
            return false;
        }
        if (d_->window)
        {
            return d_->window == window && isAttached();
        }
        QObject *installed_shell = window->property(kShellProperty).value<QObject *>();
        if (installed_shell && installed_shell != this)
        {
            return false;
        }
        window->create();
        auto context = Internal::createWindowContext(std::make_unique<Internal::QuickWindowDelegate>(window));
        if (!context || !context->attachTo(window))
        {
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
    bool QuickWindowShell::isAttached() const
    {
        return d_->window && d_->context && d_->context->isAttached();
    }

    /**
     * @brief 获取当前已设置的标题栏 Item。
     * @return 标题栏 Item 指针,未设置返回 nullptr。
     */
    QQuickItem *QuickWindowShell::captionArea() const
    {
        return d_->context ? qobject_cast<QQuickItem *>(d_->context->captionArea()) : nullptr;
    }

    /**
     * @brief 设置作为标题栏的 Item,变更后发出 captionAreaChanged 信号。
     * @param item 新的标题栏 Item,传入 nullptr 表示清除。
     */
    void QuickWindowShell::setCaptionArea(QQuickItem *item)
    {
        if (d_->context && d_->context->captionArea() != item && d_->context->setCaptionArea(item))
        {
            emit captionAreaChanged(item);
        }
    }

    /**
     * @brief 获取指定系统按钮对应的 Item。
     * @param button 系统按钮类型。
     * @return 关联的 Item 指针,未设置返回 nullptr。
     */
    QQuickItem *QuickWindowShell::captionButton(CaptionButton button) const
    {
        return d_->context ? qobject_cast<QQuickItem *>(d_->context->captionButton(toInternal(button))) : nullptr;
    }

    /**
     * @brief 设置指定系统按钮对应的 Item,变更后发出 captionButtonChanged 信号。
     * @param button 系统按钮类型。
     * @param item 新的关联 Item,传入 nullptr 表示清除。
     */
    void QuickWindowShell::setCaptionButton(CaptionButton button, QQuickItem *item)
    {
        if (d_->context && d_->context->captionButton(toInternal(button)) != item && d_->context->setCaptionButton(toInternal(button), item))
        {
            emit captionButtonChanged(button, item);
        }
    }

    /**
     * @brief 判断指定 Item 是否已被标记为命中测试可见。
     * @param item 待查询 Item。
     * @return 已注册为命中可见返回 true,否则返回 false。
     */
    bool QuickWindowShell::isCaptionInteractive(const QQuickItem *item) const
    {
        return d_->context && d_->context->isCaptionInteractive(item);
    }

    /**
     * @brief 标记或取消标记 Item 为命中测试可见。
     * @param item 目标 Item。
     * @param visible true 注册,false 取消注册。
     */
    void QuickWindowShell::setCaptionInteractive(QQuickItem *item, bool visible)
    {
        if (d_->context)
        {
            d_->context->setCaptionInteractive(item, visible);
        }
    }

    /**
     * @brief 查询窗口属性。
     * @param key 属性键名。
     * @return 属性值,未识别的键返回无效 QVariant。
     */
    QVariant QuickWindowShell::windowAttribute(const QString &key) const
    {
        return d_->context ? d_->context->windowAttribute(key) : QVariant();
    }

    /**
     * @brief 设置窗口属性,成功时发出 windowAttributeChanged 信号。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool QuickWindowShell::setWindowAttribute(const QString &key, const QVariant &value)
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
    void QuickWindowShell::showSystemMenu(const QPoint &global_pos)
    {
        if (d_->context)
        {
            d_->context->showSystemMenu(global_pos);
        }
    }

    /**
     * @brief 将窗口居中显示在所在屏幕。
     */
    void QuickWindowShell::centerOnScreen()
    {
        if (d_->context)
        {
            d_->context->centerOnScreen();
        }
    }

    /**
     * @brief 将窗口提升为前台并请求激活。
     */
    void QuickWindowShell::activateWindow()
    {
        if (d_->context)
        {
            d_->context->activateWindow();
        }
    }
}// namespace HandyWindow
