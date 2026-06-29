#include "QtWindowContext.h"

#include "Core/QtCompat.h"
#include "Core/SystemWindowHelper.h"
#include "Core/WindowItemDelegate.h"

#ifdef Q_OS_WIN
    #include "Platform/Windows/Win11SnapLayoutBridge.h"
#endif

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QWindow>

namespace HandyWindow::Internal
{
    /**
     * @brief 使用给定的窗口项代理构造 Qt 上下文。
     * @param item_delegate 窗口项代理(取得所有权)。
     * @param parent Qt 父对象。
     */
    QtWindowContext::QtWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate, QObject *parent)
        : AbstractWindowContext(std::move(item_delegate), parent)
    {
    }

    /**
     * @brief 析构,并触发平台层清理。
     */
    QtWindowContext::~QtWindowContext()
    {
        teardownPlatform();
    }

    /**
     * @brief 平台初始化:安装事件过滤器、按需启用无边框,并设置 Win11 Snap 桥接。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool QtWindowContext::setupPlatform()
    {
        if (!window() || !hostObject())
        {
            return false;
        }
        original_window_flags_ = window()->flags();
        if (usesFramelessWindowHint())
        {
            window()->setFlags(original_window_flags_ | Qt::FramelessWindowHint);
            frameless_hint_applied_ = true;
        }
        installFilterRecursively(hostObject());
#ifdef Q_OS_WIN
        if (Win11SnapLayoutBridge::isSupported())
        {
            auto bridge = std::make_unique<Win11SnapLayoutBridge>();
            if (bridge->setup(window(), itemDelegate()->nativeWindowId(), [this](const QPoint &window_pos) { return hitTest(window_pos); }, [this] { return canMaximize(); }))
            {
                snap_layout_bridge_ = std::move(bridge);
            }
        }
#endif
        return true;
    }

    /**
     * @brief 平台清理:卸载事件过滤器并恢复原始窗口标志。
     */
    void QtWindowContext::teardownPlatform()
    {
#ifdef Q_OS_WIN
        snap_layout_bridge_.reset();
#endif
        if (hostObject())
        {
            removeFilterRecursively(hostObject());
        }
        move_manipulator_.stop();
        resize_manipulator_.stop();
        interaction_state_ = InteractionState::Idle;
        clearCursor();
        if (frameless_hint_applied_ && window())
        {
            window()->setFlags(original_window_flags_);
        }
        frameless_hint_applied_ = false;
    }

    /**
     * @brief 处理鼠标事件,提供拖动、拉伸、双击最大化、上下文菜单等行为。
     * @param watched 事件接收对象。
     * @param event 事件指针。
     * @return 已吸收事件返回 true,否则交回父类。
     */
    bool QtWindowContext::eventFilter(QObject *watched, QEvent *event)
    {
        if (watched == hostObject() && event->type() == QEvent::WinIdChange)
        {
            refreshWindow();
            if (window() && usesFramelessWindowHint() && !window()->flags().testFlag(Qt::FramelessWindowHint))
            {
                window()->setFlags(window()->flags() | Qt::FramelessWindowHint);
            }
#ifdef Q_OS_WIN
            if (snap_layout_bridge_)
            {
                snap_layout_bridge_->rebind(window(), itemDelegate()->nativeWindowId());
            }
#endif
        }
        // 跟踪后续动态添加的子对象,使得 setup 之后再加入的标题栏控件
        // 也能命中事件过滤。
        if (event->type() == QEvent::ChildAdded)
        {
            auto *child_event = static_cast<QChildEvent *>(event);
            if (QObject *added = child_event->child())
            {
                installFilterRecursively(added);
            }
        }
        if (!window() || !belongsToHost(watched))
        {
            return AbstractWindowContext::eventFilter(watched, event);
        }

        switch (event->type())
        {
            case QEvent::MouseMove: {
                auto mouse_event = static_cast<QMouseEvent *>(event);
                const QPoint global_pos = mouseGlobalPosition(mouse_event);
                switch (interaction_state_)
                {
                    case InteractionState::PendingMove: {
                        if (!mouse_event->buttons().testFlag(Qt::LeftButton))
                        {
                            interaction_state_ = InteractionState::Idle;
                            break;
                        }
                        // 在按下到首次移动之间标题栏可能被隐藏或改变大小,
                        // 重新命中测试以放弃错误的拖动起点。
                        if (hitTest(itemDelegate()->mapFromGlobal(pending_move_global_pos_)) != HitTestResult::Caption)
                        {
                            interaction_state_ = InteractionState::Idle;
                            break;
                        }
                        if (SystemWindowHelper::startSystemMove(window()))
                        {
                            interaction_state_ = InteractionState::SystemMoving;
                            event->accept();
                            return true;
                        }
                        if (allowManualMoveResize())
                        {
                            move_manipulator_.start(window(), pending_move_global_pos_);
                            move_manipulator_.update(global_pos);
                            interaction_state_ = InteractionState::ManualMoving;
                            event->accept();
                            return true;
                        }
                        interaction_state_ = InteractionState::Idle;
                        return false;
                    }
                    case InteractionState::ManualMoving: {
                        move_manipulator_.update(global_pos);
                        event->accept();
                        return true;
                    }
                    case InteractionState::ManualResizing: {
                        resize_manipulator_.update(global_pos);
                        event->accept();
                        return true;
                    }
                    case InteractionState::SystemMoving:
                    case InteractionState::SystemResizing: {
                        // 系统已接管,丢弃 MouseMove 以避免重复执行命中测试
                        // 和反复设置覆盖光标导致的视觉抖动/卡顿。
                        event->accept();
                        return true;
                    }
                    case InteractionState::Idle:
                        break;
                }
                updateCursor(handlesResizeEdges() ? resizeEdgesAt(itemDelegate()->mapFromGlobal(global_pos), resize_border_thickness_) : Qt::Edges());
                break;
            }
            case QEvent::MouseButtonPress: {
                auto mouse_event = static_cast<QMouseEvent *>(event);
                if (mouse_event->button() != Qt::LeftButton)
                {
                    break;
                }
                const QPoint global_pos = mouseGlobalPosition(mouse_event);
                const QPoint window_pos = itemDelegate()->mapFromGlobal(global_pos);
                const Qt::Edges edges = handlesResizeEdges() ? resizeEdgesAt(window_pos, resize_border_thickness_) : Qt::Edges();
                if (edges)
                {
                    if (SystemWindowHelper::startSystemResize(window(), edges))
                    {
                        interaction_state_ = InteractionState::SystemResizing;
                        event->accept();
                        return true;
                    }
                    if (allowManualMoveResize())
                    {
                        resize_manipulator_.start(window(), edges, global_pos);
                        interaction_state_ = InteractionState::ManualResizing;
                        event->accept();
                        return true;
                    }
                    return false;
                }
                if (hitTest(window_pos) == HitTestResult::Caption)
                {
                    pending_move_global_pos_ = global_pos;
                    interaction_state_ = InteractionState::PendingMove;
                    event->accept();
                    return true;
                }
                break;
            }
            case QEvent::MouseButtonRelease: {
                const bool handled = interaction_state_ != InteractionState::Idle;
                interaction_state_ = InteractionState::Idle;
                move_manipulator_.stop();
                resize_manipulator_.stop();
                if (handled)
                {
                    // 系统/手动拖拽结束后,如果光标曾被强制为 resize 形状,
                    // 立即清理以避免回到 client 区时一帧延迟才恢复。
                    clearCursor();
                    event->accept();
                    return true;
                }
                break;
            }
            case QEvent::MouseButtonDblClick: {
                auto mouse_event = static_cast<QMouseEvent *>(event);
                interaction_state_ = InteractionState::Idle;
                move_manipulator_.stop();
                resize_manipulator_.stop();
                if (mouse_event->button() == Qt::LeftButton && hitTest(itemDelegate()->mapFromGlobal(mouseGlobalPosition(mouse_event))) == HitTestResult::Caption && canMaximize())
                {
                    if (window()->windowState() == Qt::WindowMaximized)
                    {
                        window()->showNormal();
                    }
                    else
                    {
                        window()->showMaximized();
                    }
                    event->accept();
                    return true;
                }
                break;
            }
            case QEvent::ContextMenu: {
                auto context_event = static_cast<QContextMenuEvent *>(event);
                if (hitTest(itemDelegate()->mapFromGlobal(context_event->globalPos())) == HitTestResult::Caption)
                {
                    showSystemMenu(context_event->globalPos());
                    event->accept();
                    return true;
                }
                break;
            }
            case QEvent::Leave:
            case QEvent::WindowStateChange:
            case QEvent::WindowDeactivate:
                clearCursor();
                if (event->type() == QEvent::WindowDeactivate)
                {
                    interaction_state_ = InteractionState::Idle;
                    move_manipulator_.stop();
                    resize_manipulator_.stop();
                }
                break;
            default:
                break;
        }
        return AbstractWindowContext::eventFilter(watched, event);
    }

    /**
     * @brief 根据当前边缘组合更新光标形状。
     * @param edges 当前命中的边缘组合。
     */
    void QtWindowContext::updateCursor(Qt::Edges edges)
    {
        Qt::CursorShape shape = Qt::ArrowCursor;
        if (edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge))
        {
            shape = Qt::SizeFDiagCursor;
        }
        else if (edges == (Qt::RightEdge | Qt::TopEdge) || edges == (Qt::LeftEdge | Qt::BottomEdge))
        {
            shape = Qt::SizeBDiagCursor;
        }
        else if (edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge))
        {
            shape = Qt::SizeHorCursor;
        }
        else if (edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge))
        {
            shape = Qt::SizeVerCursor;
        }

        if (shape == Qt::ArrowCursor)
        {
            clearCursor();
        }
        else
        {
            if (cursor_overridden_)
            {
                QGuiApplication::changeOverrideCursor(shape);
            }
            else
            {
                QGuiApplication::setOverrideCursor(shape);
                cursor_overridden_ = true;
            }
        }
    }

    /**
     * @brief 清除之前设置的覆盖光标。
     */
    void QtWindowContext::clearCursor()
    {
        if (cursor_overridden_)
        {
            QGuiApplication::restoreOverrideCursor();
            cursor_overridden_ = false;
        }
    }

    /**
     * @brief 判断对象是否属于宿主对象或其子孙。
     * @param object 待判断对象。
     * @return 属于返回 true,否则返回 false。
     */
    bool QtWindowContext::belongsToHost(QObject *object) const
    {
        return object == hostObject() || itemDelegate()->belongsToWindow(object, window());
    }

    /**
     * @brief 默认允许通过事件回退手动实现移动/拉伸。
     * @return 始终返回 true。
     */
    bool QtWindowContext::allowManualMoveResize() const
    {
        return true;
    }

    /**
     * @brief 默认使用 Qt::FramelessWindowHint 去除原生边框。
     * @return 始终返回 true。
     */
    bool QtWindowContext::usesFramelessWindowHint() const
    {
        return true;
    }

    /**
     * @brief 默认由本类处理拉伸边缘命中测试。
     * @return 始终返回 true。
     */
    bool QtWindowContext::handlesResizeEdges() const
    {
        return true;
    }

    /**
     * @brief 在指定根对象及其所有子孙上递归安装事件过滤器。
     * @param root 安装的起点对象。
     */
    void QtWindowContext::installFilterRecursively(QObject *root)
    {
        if (!root)
        {
            return;
        }
        root->installEventFilter(this);
        const QObjectList children = root->children();
        for (QObject *child: children)
        {
            installFilterRecursively(child);
        }
    }

    /**
     * @brief 在指定根对象及其所有子孙上递归移除事件过滤器。
     * @param root 卸载的起点对象。
     */
    void QtWindowContext::removeFilterRecursively(QObject *root)
    {
        if (!root)
        {
            return;
        }
        root->removeEventFilter(this);
        const QObjectList children = root->children();
        for (QObject *child: children)
        {
            removeFilterRecursively(child);
        }
    }
}// namespace HandyWindow::Internal
