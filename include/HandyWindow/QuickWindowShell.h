#pragma once

#include <HandyWindow/HandyWindowGlobal.h>

#include <QObject>
#include <QPoint>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QVariant>

#include <memory>

namespace HandyWindow
{
    class QuickWindowShellPrivate;

    /**
     * @brief 为 QQuickWindow 提供无边框、自定义标题栏和命中测试能力的代理。
     */
    class HANDY_WINDOW_QUICK_EXPORT QuickWindowShell : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool attached READ isAttached NOTIFY attachedChanged)
        Q_PROPERTY(QQuickItem *captionArea READ captionArea WRITE setCaptionArea NOTIFY captionAreaChanged)

    public:
        enum class CaptionButton
        {
            Unknown,
            Icon,
            Help,
            Minimize,
            Maximize,
            Close,
        };
        Q_ENUM(CaptionButton)

        /**
         * @brief 构造 Quick 窗口代理对象。
         * @param parent Qt 父对象,用于自动内存回收。
         */
        explicit QuickWindowShell(QObject *parent = nullptr);

        /**
         * @brief 析构对象,并在必要时清除窗口上的代理标记。
         */
        ~QuickWindowShell() override;

        /**
         * @brief 将代理绑定到指定的 QQuickWindow,初始化平台窗口上下文。
         * @param window 需要被代理接管的 QQuickWindow。
         * @return 初始化成功返回 true,失败返回 false。
         */
        Q_INVOKABLE bool attachTo(QQuickWindow *window);

        /**
         * @brief 判断代理是否已成功初始化并可用。
         * @return 可用返回 true,否则返回 false。
         */
        bool isAttached() const;

        /**
         * @brief 获取当前已设置的标题栏项。
         * @return 标题栏 Item 指针,未设置返回 nullptr。
         */
        QQuickItem *captionArea() const;

        /**
         * @brief 设置作为标题栏的 Quick Item。
         * @param item 新的标题栏 Item,传入 nullptr 表示清除。
         */
        void setCaptionArea(QQuickItem *item);

        /**
         * @brief 获取指定系统按钮对应的 Quick Item。
         * @param button 系统按钮类型。
         * @return 关联的 Item 指针,未设置返回 nullptr。
         */
        Q_INVOKABLE QQuickItem *captionButton(CaptionButton button) const;

        /**
         * @brief 设置指定系统按钮对应的 Quick Item。
         * @param button 系统按钮类型。
         * @param item 新的关联 Item,传入 nullptr 表示清除。
         */
        Q_INVOKABLE void setCaptionButton(CaptionButton button, QQuickItem *item);

        /**
         * @brief 判断指定 Item 是否已被标记为命中测试可见。
         * @param item 待查询 Item。
         * @return 已注册为命中可见返回 true,否则返回 false。
         */
        Q_INVOKABLE bool isCaptionInteractive(const QQuickItem *item) const;

        /**
         * @brief 标记或取消标记 Item 为命中测试可见。
         * @param item 目标 Item。
         * @param visible true 注册,false 取消注册。
         */
        Q_INVOKABLE void setCaptionInteractive(QQuickItem *item, bool visible = true);

        /**
         * @brief 查询窗口属性。
         * @param key 属性键名。
         * @return 属性值,未识别的键返回无效 QVariant。
         */
        Q_INVOKABLE QVariant windowAttribute(const QString &key) const;

        /**
         * @brief 设置窗口属性。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 设置成功返回 true,失败返回 false。
         */
        Q_INVOKABLE bool setWindowAttribute(const QString &key, const QVariant &value);

    public slots:
        /**
         * @brief 在指定的全局位置显示原生系统菜单。
         * @param global_pos 菜单弹出位置(屏幕全局坐标)。
         */
        void showSystemMenu(const QPoint &global_pos);

        /**
         * @brief 将窗口居中显示在所在屏幕。
         */
        void centerOnScreen();

        /**
         * @brief 将窗口提升为前台并请求激活。
         */
        void activateWindow();

    signals:
        /**
         * @brief 代理可用状态发生变化时发出。
         * @param ready 当前是否可用。
         */
        void attachedChanged(bool ready);

        /**
         * @brief 标题栏 Item 被替换时发出。
         * @param item 新的标题栏 Item。
         */
        void captionAreaChanged(QQuickItem *item);

        /**
         * @brief 某个系统按钮 Item 发生变化时发出。
         * @param button 发生变化的按钮类型。
         * @param item 新的关联 Item。
         */
        void captionButtonChanged(CaptionButton button, QQuickItem *item);

        /**
         * @brief 窗口属性发生变化时发出。
         * @param key 属性键名。
         * @param value 属性新值。
         */
        void windowAttributeChanged(const QString &key, const QVariant &value);

    private:
        std::unique_ptr<QuickWindowShellPrivate> d_;
    };
}// namespace HandyWindow
