#pragma once

#include "Core/AbstractWindowContext.h"

#include "WindowMoveManipulator.h"
#include "WindowResizeManipulator.h"

namespace HandyWindow::Internal
{
#ifdef Q_OS_WIN
    class Win11SnapLayoutBridge;
#endif

    /**
     * @brief 纯 Qt 实现的窗口上下文,用作各平台原生上下文的基类及无原生实现时的回退。
     */
    class QtWindowContext : public AbstractWindowContext
    {
        Q_OBJECT

    public:
        /**
         * @brief 使用给定的窗口项代理构造 Qt 上下文。
         * @param item_delegate 窗口项代理(取得所有权)。
         * @param parent Qt 父对象。
         */
        explicit QtWindowContext(std::unique_ptr<WindowItemDelegate> item_delegate, QObject *parent = nullptr);

        /**
         * @brief 析构,并触发平台层清理。
         */
        ~QtWindowContext() override;

    protected:
        /**
         * @brief 平台初始化:安装事件过滤器、按需启用无边框,并设置 Win11 Snap 桥接。
         * @return 初始化成功返回 true,失败返回 false。
         */
        bool setupPlatform() override;

        /**
         * @brief 平台清理:卸载事件过滤器并恢复原始窗口标志。
         */
        void teardownPlatform() override;

        /**
         * @brief 处理鼠标事件,提供拖动、拉伸、双击最大化、上下文菜单等行为。
         * @param watched 事件接收对象。
         * @param event 事件指针。
         * @return 已吸收事件返回 true,否则交回父类。
         */
        bool eventFilter(QObject *watched, QEvent *event) override;

        /**
         * @brief 是否允许通过事件回退手动实现移动/拉伸,平台子类可关闭。
         * @return 允许返回 true,默认返回 true。
         */
        virtual bool allowManualMoveResize() const;

        /**
         * @brief 是否使用 Qt::FramelessWindowHint 移除原生边框,平台子类可关闭。
         * @return 启用返回 true,默认返回 true。
         */
        virtual bool usesFramelessWindowHint() const;

        /**
         * @brief 是否由本类负责拉伸边缘的命中测试,平台子类可关闭(交由原生)。
         * @return 接管返回 true,默认返回 true。
         */
        virtual bool handlesResizeEdges() const;

    private:
        /**
         * @brief 根据当前边缘组合更新光标形状。
         * @param edges 当前命中的边缘组合。
         */
        void updateCursor(Qt::Edges edges);

        /**
         * @brief 清除之前设置的覆盖光标。
         */
        void clearCursor();

        /**
         * @brief 判断对象是否属于宿主对象或其子孙。
         * @param object 待判断对象。
         * @return 属于返回 true,否则返回 false。
         */
        bool belongsToHost(QObject *object) const;

        /**
         * @brief 在宿主对象及其所有子孙上递归安装事件过滤器,
         *        避免使用全局 QCoreApplication 过滤器遍历整个应用事件流。
         * @param root 安装的起点对象。
         */
        void installFilterRecursively(QObject *root);

        /**
         * @brief 与 installFilterRecursively 对应的递归卸载操作。
         * @param root 卸载的起点对象。
         */
        void removeFilterRecursively(QObject *root);

        /**
         * @brief 鼠标拖拽交互的状态机,集中表达 press/move/release 之间的关联。
         *        参考 QWindowKit 的实现,避免在系统接管期间继续处理 MouseMove,
         *        以及在 release 时漏判从而泄漏状态。
         */
        enum class InteractionState : uint8_t
        {
            Idle,           ///< 空闲。
            PendingMove,    ///< 已按下标题栏,等待首次移动后再调用 startSystemMove。
            SystemMoving,   ///< startSystemMove 已被系统接管。
            SystemResizing, ///< startSystemResize 已被系统接管。
            ManualMoving,   ///< 系统不支持时通过 manipulator 手动 move。
            ManualResizing, ///< 系统不支持时通过 manipulator 手动 resize。
        };

        WindowMoveManipulator move_manipulator_;
        WindowResizeManipulator resize_manipulator_;
        QPoint pending_move_global_pos_;
        Qt::WindowFlags original_window_flags_;
        Qt::CursorShape previous_cursor_ = Qt::ArrowCursor;
        InteractionState interaction_state_ = InteractionState::Idle;
        bool frameless_hint_applied_ = false;
        bool cursor_overridden_ = false;
        int resize_border_thickness_ = 8;
#ifdef Q_OS_WIN
        std::unique_ptr<Win11SnapLayoutBridge> snap_layout_bridge_;
#endif
    };
}// namespace HandyWindow::Internal
