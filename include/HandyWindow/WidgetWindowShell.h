#pragma once

#include <HandyWindow/HandyWindowGlobal.h>

#include <QObject>
#include <QPoint>
#include <QString>
#include <QVariant>

#include <memory>

class QWidget;

namespace HandyWindow
{
    class WidgetWindowShellPrivate;

    /**
     * @brief 为 QWidget 顶层窗口提供无边框、自定义标题栏和命中测试能力的代理。
     */
    class HANDY_WINDOW_EXPORT WidgetWindowShell : public QObject
    {
        Q_OBJECT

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
         * @brief 构造无边框窗口代理对象。
         * @param parent Qt 父对象,用于自动内存回收。
         */
        explicit WidgetWindowShell(QObject *parent = nullptr);

        /**
         * @brief 析构对象,并在必要时清除窗口上的代理标记。
         */
        ~WidgetWindowShell() override;

        HANDY_WINDOW_DISABLE_COPY(WidgetWindowShell)

        /**
         * @brief 将代理绑定到指定的顶层 QWidget,初始化平台窗口上下文。
         * @param window 需要被代理接管的顶层 QWidget。
         * @return 初始化成功返回 true,失败返回 false。
         */
        bool attachTo(QWidget *window);

        /**
         * @brief 判断代理是否已成功初始化并可用。
         * @return 可用返回 true,否则返回 false。
         */
        bool isAttached() const;

        /**
         * @brief 获取当前已设置的标题栏控件。
         * @return 标题栏控件指针,未设置返回 nullptr。
         */
        QWidget *captionArea() const;

        /**
         * @brief 设置作为标题栏的控件(用于命中测试与拖动)。
         * @param widget 新的标题栏控件,传入 nullptr 表示清除。
         */
        void setCaptionArea(QWidget *widget);

        /**
         * @brief 获取指定系统按钮对应的控件。
         * @param button 系统按钮类型。
         * @return 关联的控件指针,未设置返回 nullptr。
         */
        QWidget *captionButton(CaptionButton button) const;

        /**
         * @brief 设置指定系统按钮对应的控件,以便接管命中测试。
         * @param button 系统按钮类型。
         * @param widget 新的关联控件,传入 nullptr 表示清除。
         */
        void setCaptionButton(CaptionButton button, QWidget *widget);

        /**
         * @brief 判断指定控件是否已被标记为命中测试可见。
         * @param widget 待查询控件。
         * @return 已注册为命中可见返回 true,否则返回 false。
         */
        bool isCaptionInteractive(const QWidget *widget) const;

        /**
         * @brief 标记或取消标记控件为命中测试可见,使其能在标题栏区域接收事件。
         * @param widget 目标控件。
         * @param visible true 注册,false 取消注册。
         */
        void setCaptionInteractive(QWidget *widget, bool visible = true);

        /**
         * @brief 查询窗口属性(如暗色模式、Mica、额外边距等)。
         * @param key 属性键名。
         * @return 属性值,未识别的键返回无效 QVariant。
         */
        QVariant windowAttribute(const QString &key) const;

        /**
         * @brief 设置窗口属性。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setWindowAttribute(const QString &key, const QVariant &value);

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
         * @brief 标题栏控件被替换时发出。
         * @param widget 新的标题栏控件。
         */
        void captionAreaChanged(QWidget *widget);

        /**
         * @brief 某个系统按钮控件发生变化时发出。
         * @param button 发生变化的按钮类型。
         * @param widget 新的关联控件。
         */
        void captionButtonChanged(CaptionButton button, QWidget *widget);

        /**
         * @brief 窗口属性发生变化时发出。
         * @param key 属性键名。
         * @param value 属性新值。
         */
        void windowAttributeChanged(const QString &key, const QVariant &value);

    private:
        std::unique_ptr<WidgetWindowShellPrivate> d_;
    };
}// namespace HandyWindow
