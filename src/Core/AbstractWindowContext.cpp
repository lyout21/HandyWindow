#include "AbstractWindowContext.h"

#include "WindowItemDelegate.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QScreen>

Q_LOGGING_CATEGORY(lcHandyWindowContext, "handywindow.context")

namespace HandyWindow::Internal
{
    /**
     * @brief 使用给定的窗口项代理构造上下文。
     * @param item_delegate 与宿主对象交互的窗口项代理(取得所有权)。
     * @param parent Qt 父对象。
     */
    AbstractWindowContext::AbstractWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate, QObject *parent)
        : QObject(parent)
        , item_delegate_(std::move(item_delegate))
    {
    }

    /**
     * @brief 析构,并触发平台层清理。
     */
    AbstractWindowContext::~AbstractWindowContext()
    {
        teardownPlatform();
    }

    /**
     * @brief 将上下文绑定到指定 QWindow,执行平台初始化。
     * @param window 待绑定的 QWindow。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool AbstractWindowContext::setup(QWindow *window)
    {
        if (!window || is_ready_ || !item_delegate_)
        {
            return false;
        }

        window_ = window;
        if (!setupPlatform())
        {
            window_.clear();
            return false;
        }

        is_ready_ = true;
        QObject *lifetime_object = hostObject() ? hostObject() : window;
        connect(lifetime_object, &QObject::destroyed, this, [this] {
            teardownPlatform();
            is_ready_ = false;
            window_.clear();
            title_bar_.clear();
            system_buttons_.clear();
            hit_test_visible_items_.clear();
        });
        return true;
    }

    /**
     * @brief 判断上下文是否已成功初始化。
     * @return 可用返回 true,否则返回 false。
     */
    bool AbstractWindowContext::isReady() const
    {
        return is_ready_ && hostObject();
    }

    /**
     * @brief 获取当前绑定的 QWindow。
     * @return QWindow 指针,未绑定返回 nullptr。
     */
    QWindow *AbstractWindowContext::window() const
    {
        return window_;
    }

    /**
     * @brief 获取宿主对象(QWidget 或 QQuickWindow)。
     * @return 宿主对象指针,未设置返回 nullptr。
     */
    QObject *AbstractWindowContext::hostObject() const
    {
        return item_delegate_ ? item_delegate_->hostObject() : nullptr;
    }

    /**
     * @brief 获取当前标题栏对象。
     * @return 标题栏对象指针,未设置返回 nullptr。
     */
    QObject *AbstractWindowContext::titleBar() const
    {
        return title_bar_;
    }

    /**
     * @brief 设置标题栏对象,同时清空已注册的系统按钮和可命中项。
     * @param item 新的标题栏对象,传入 nullptr 表示清除。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool AbstractWindowContext::setTitleBar(QObject *item)
    {
        if (item && !acceptsItem(item))
        {
            qCWarning(lcHandyWindowContext) << "Rejected a title bar from another window";
            return false;
        }
        if (title_bar_ == item)
        {
            return true;
        }

        title_bar_ = item;
        system_buttons_.clear();
        hit_test_visible_items_.clear();
        return true;
    }

    /**
     * @brief 获取指定系统按钮关联的对象。
     * @param button 系统按钮类型。
     * @return 关联对象指针,未设置返回 nullptr。
     */
    QObject *AbstractWindowContext::systemButton(SystemButton button) const
    {
        return system_buttons_.value(button);
    }

    /**
     * @brief 设置或移除系统按钮关联对象。
     * @param button 系统按钮类型。
     * @param item 新的关联对象,传入 nullptr 表示移除。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool AbstractWindowContext::setSystemButton(SystemButton button, QObject *item)
    {
        if (button == SystemButton::Unknown || (item && !acceptsItem(item)))
        {
            return false;
        }
        if (item)
        {
            system_buttons_.insert(button, item);
        }
        else
        {
            system_buttons_.remove(button);
        }
        return true;
    }

    /**
     * @brief 判断指定对象是否被标记为命中测试可见。
     * @param item 待查询对象。
     * @return 已注册为命中可见返回 true,否则返回 false。
     */
    bool AbstractWindowContext::isHitTestVisible(const QObject *item) const
    {
        if (!item)
        {
            return false;
        }
        for (const auto &registered_item: hit_test_visible_items_)
        {
            if (registered_item == item)
            {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief 标记/取消命中测试可见,以便在标题栏内仍可交互。
     * @param item 目标对象。
     * @param visible true 注册,false 取消注册。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool AbstractWindowContext::setHitTestVisible(QObject *item, bool visible)
    {
        if (!item || !acceptsItem(item))
        {
            return false;
        }

        const bool registered = isHitTestVisible(item);
        if (visible && !registered)
        {
            hit_test_visible_items_.append(item);
        }
        else if (!visible && registered)
        {
            for (auto iterator = hit_test_visible_items_.begin(); iterator != hit_test_visible_items_.end();)
            {
                if (*iterator == item)
                {
                    iterator = hit_test_visible_items_.erase(iterator);
                }
                else
                {
                    ++iterator;
                }
            }
        }
        return true;
    }

    /**
     * @brief 在窗口坐标系下进行命中测试,返回命中区域类型。
     * @param window_pos 待测试位置(窗口逻辑坐标)。
     * @return 命中区域枚举。
     */
    HitTestResult AbstractWindowContext::hitTest(const QPoint &window_pos)
    {
        removeDeadItems();

        const struct
        {
            SystemButton button;
            HitTestResult result;
        } button_results[] = {
                {SystemButton::WindowIcon, HitTestResult::SystemMenu},
                {SystemButton::Help, HitTestResult::HelpButton},
                {SystemButton::Minimize, HitTestResult::MinimizeButton},
                {SystemButton::Maximize, HitTestResult::MaximizeButton},
                {SystemButton::Close, HitTestResult::CloseButton},
        };

        for (const auto &entry: button_results)
        {
            QObject *button = system_buttons_.value(entry.button);
            if (contains(button, window_pos))
            {
                return entry.result;
            }
        }

        for (const auto &item: hit_test_visible_items_)
        {
            if (contains(item, window_pos))
            {
                return HitTestResult::Client;
            }
        }

        if (contains(title_bar_, window_pos))
        {
            return HitTestResult::Caption;
        }
        return HitTestResult::Client;
    }

    /**
     * @brief 计算位于窗口边缘的可拉伸方向。
     * @param window_pos 鼠标位置(窗口逻辑坐标)。
     * @param border_thickness 边缘检测厚度(逻辑像素)。
     * @return 可拉伸的边缘组合,若不在拉伸区域返回空。
     */
    Qt::Edges AbstractWindowContext::resizeEdgesAt(const QPoint &window_pos, int border_thickness) const
    {
        if (!window_ || window_->windowState() == Qt::WindowMaximized || window_->windowState() == Qt::WindowFullScreen)
        {
            return {};
        }

        const QSize size = window_->size();
        Qt::Edges edges;
        if (window_pos.x() >= 0 && window_pos.x() < border_thickness)
        {
            edges |= Qt::LeftEdge;
        }
        if (window_pos.x() <= size.width() && window_pos.x() > size.width() - border_thickness)
        {
            edges |= Qt::RightEdge;
        }
        if (window_pos.y() >= 0 && window_pos.y() < border_thickness)
        {
            edges |= Qt::TopEdge;
        }
        if (window_pos.y() <= size.height() && window_pos.y() > size.height() - border_thickness)
        {
            edges |= Qt::BottomEdge;
        }

        if (!canResize(edges))
        {
            if (!canResize(Qt::LeftEdge | Qt::RightEdge))
            {
                edges &= ~(Qt::LeftEdge | Qt::RightEdge);
            }
            if (!canResize(Qt::TopEdge | Qt::BottomEdge))
            {
                edges &= ~(Qt::TopEdge | Qt::BottomEdge);
            }
        }
        return edges;
    }

    /**
     * @brief 判断指定方向的边缘是否允许拉伸。
     * @param edges 需要判断的边缘组合。
     * @return 允许返回 true,否则返回 false。
     */
    bool AbstractWindowContext::canResize(Qt::Edges edges) const
    {
        if (!window_)
        {
            return false;
        }
        const bool horizontal = edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge);
        const bool vertical = edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge);
        const bool width_resizable = window_->minimumWidth() < window_->maximumWidth();
        const bool height_resizable = window_->minimumHeight() < window_->maximumHeight();
        return (!horizontal || width_resizable) && (!vertical || height_resizable) && (horizontal || vertical);
    }

    /**
     * @brief 判断窗口当前是否允许最大化。
     * @return 允许返回 true,否则返回 false。
     */
    bool AbstractWindowContext::canMaximize() const
    {
        if (!window_ || window_->windowState() == Qt::WindowFullScreen)
        {
            return false;
        }
        return window_->flags().testFlag(Qt::WindowMaximizeButtonHint) && canResize(Qt::LeftEdge | Qt::TopEdge);
    }

    /**
     * @brief 查询窗口属性的默认实现,从内部缓存中读取。
     * @param key 属性键名。
     * @return 缓存的属性值,未命中返回无效 QVariant。
     */
    QVariant AbstractWindowContext::windowAttribute(const QString &key) const
    {
        return attributes_.value(key);
    }

    /**
     * @brief 设置窗口属性的默认实现,由派生类按平台覆盖。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 默认始终返回 false。
     */
    bool AbstractWindowContext::setWindowAttribute(const QString &key, const QVariant &value)
    {
        Q_UNUSED(key)
        Q_UNUSED(value)
        return false;
    }

    /**
     * @brief 显示系统菜单的默认实现,由派生类按平台覆盖。
     * @param global_pos 菜单弹出位置(屏幕全局坐标)。
     */
    void AbstractWindowContext::showSystemMenu(const QPoint &global_pos)
    {
        Q_UNUSED(global_pos)
    }

    /**
     * @brief 将窗口居中显示在所在屏幕。
     */
    void AbstractWindowContext::centralize()
    {
        if (!window_)
        {
            return;
        }
        QScreen *screen = window_->screen();
        if (!screen)
        {
            screen = QGuiApplication::primaryScreen();
        }
        if (!screen)
        {
            return;
        }
        const QRect available = screen->availableGeometry();
        window_->setPosition(available.center() - QPoint(window_->width() / 2, window_->height() / 2));
    }

    /**
     * @brief 将窗口提升为前台并请求激活。
     */
    void AbstractWindowContext::raiseWindow()
    {
        if (!window_)
        {
            return;
        }
        if (window_->windowState() == Qt::WindowMinimized)
        {
            window_->setWindowState(Qt::WindowNoState);
        }
        window_->show();
        window_->raise();
        window_->requestActivate();
    }

    /**
     * @brief 平台初始化钩子的默认实现,直接返回成功。
     * @return 始终返回 true。
     */
    bool AbstractWindowContext::setupPlatform()
    {
        return true;
    }

    /**
     * @brief 平台清理钩子的默认实现,空操作。
     */
    void AbstractWindowContext::teardownPlatform()
    {
    }

    /**
     * @brief 获取窗口项代理的原始指针。
     * @return 代理指针,可能为 nullptr。
     */
    WindowItemDelegate *AbstractWindowContext::itemDelegate() const
    {
        return item_delegate_.get();
    }

    /**
     * @brief 从代理刷新当前关联的 QWindow。
     * @return 仍有有效窗口返回 true,否则返回 false。
     */
    bool AbstractWindowContext::refreshWindow()
    {
        if (!item_delegate_)
        {
            return false;
        }
        QWindow *current_window = item_delegate_->hostWindow();
        if (!current_window)
        {
            window_.clear();
            return false;
        }
        window_ = current_window;
        return true;
    }

    /**
     * @brief 写入属性缓存,供 windowAttribute() 读取。
     * @param key 属性键名。
     * @param value 属性值。
     */
    void AbstractWindowContext::setCachedAttribute(const QString &key, const QVariant &value)
    {
        attributes_.insert(key, value);
    }

    /**
     * @brief 判断对象是否属于当前窗口,用于过滤跨窗口对象。
     * @param item 待判断对象。
     * @return 属于当前窗口返回 true,否则返回 false。
     */
    bool AbstractWindowContext::acceptsItem(const QObject *item) const
    {
        return item_delegate_ && window_ && item_delegate_->belongsToWindow(item, window_);
    }

    /**
     * @brief 判断给定窗口坐标是否落在某可见可用对象的几何范围内。
     * @param item 目标对象。
     * @param window_pos 窗口坐标。
     * @return 命中返回 true,否则返回 false。
     */
    bool AbstractWindowContext::contains(const QObject *item, const QPoint &window_pos) const
    {
        return item && item_delegate_->isVisible(item) && item_delegate_->isEnabled(item) && item_delegate_->geometryInWindow(item).contains(window_pos);
    }

    /**
     * @brief 清理已被释放的弱引用对象。
     */
    void AbstractWindowContext::removeDeadItems()
    {
        for (auto iterator = system_buttons_.begin(); iterator != system_buttons_.end();)
        {
            if (iterator.value().isNull())
            {
                iterator = system_buttons_.erase(iterator);
            }
            else
            {
                ++iterator;
            }
        }
        for (auto iterator = hit_test_visible_items_.begin(); iterator != hit_test_visible_items_.end();)
        {
            if (iterator->isNull())
            {
                iterator = hit_test_visible_items_.erase(iterator);
            }
            else
            {
                ++iterator;
            }
        }
    }
}// namespace HandyWindow::Internal
