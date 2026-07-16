#pragma once

#include "HitTestResult.h"

#include <HandyWindow/HandyWindowGlobal.h>

#include <QHash>
#include <QPointer>
#include <QSet>
#include <QVariant>
#include <QWindow>

#include <memory>

namespace HandyWindow::Internal
{
    class WindowDelegate;

    /**
     * @brief 平台无关的窗口上下文抽象基类,管理标题栏、系统按钮、命中测试与属性缓存。
     */
    class HANDY_WINDOW_CORE_EXPORT WindowContext : public QObject
    {
        Q_OBJECT

    public:
        /**
         * @brief 使用给定的窗口项代理构造上下文。
         * @param item_delegate 与宿主对象交互的窗口项代理(取得所有权)。
         * @param parent Qt 父对象。
         */
        explicit WindowContext(std::unique_ptr<WindowDelegate> item_delegate, QObject *parent = nullptr);

        /**
         * @brief 析构,并触发平台层清理。
         */
        ~WindowContext() override;

        /**
         * @brief 将上下文绑定到指定 QWindow,执行平台初始化。
         * @param window 待绑定的 QWindow。
         * @return 初始化成功返回 true,失败返回 false。
         */
        virtual bool attachTo(QWindow *window);

        /**
         * @brief 判断上下文是否已成功初始化。
         * @return 可用返回 true,否则返回 false。
         */
        bool isAttached() const;

        /**
         * @brief 获取当前绑定的 QWindow。
         * @return QWindow 指针,未绑定返回 nullptr。
         */
        QWindow *window() const;

        /**
         * @brief 获取宿主对象(QWidget 或 QQuickWindow)。
         * @return 宿主对象指针,未设置返回 nullptr。
         */
        QObject *hostObject() const;

        /**
         * @brief 获取当前标题栏对象。
         * @return 标题栏对象指针,未设置返回 nullptr。
         */
        QObject *captionArea() const;

        /**
         * @brief 设置标题栏对象,同时清空已注册的系统按钮和可命中项。
         * @param item 新的标题栏对象,传入 nullptr 表示清除。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setCaptionArea(QObject *item);

        /**
         * @brief 获取指定系统按钮关联的对象。
         * @param button 系统按钮类型。
         * @return 关联对象指针,未设置返回 nullptr。
         */
        QObject *captionButton(CaptionButton button) const;

        /**
         * @brief 设置或移除系统按钮关联对象。
         * @param button 系统按钮类型。
         * @param item 新的关联对象,传入 nullptr 表示移除。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setCaptionButton(CaptionButton button, QObject *item);

        /**
         * @brief 判断指定对象是否被标记为命中测试可见。
         * @param item 待查询对象。
         * @return 已注册为命中可见返回 true,否则返回 false。
         */
        bool isCaptionInteractive(const QObject *item) const;

        /**
         * @brief 标记/取消命中测试可见,以便在标题栏内仍可交互。
         * @param item 目标对象。
         * @param visible true 注册,false 取消注册。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setCaptionInteractive(QObject *item, bool visible);

        /**
         * @brief 在窗口坐标系下进行命中测试,返回命中区域类型。
         * @param window_pos 待测试位置(窗口逻辑坐标)。
         * @return 命中区域枚举。
         */
        HitTestResult hitTest(const QPoint &window_pos);

        /**
         * @brief 计算位于窗口边缘的可拉伸方向。
         * @param window_pos 鼠标位置(窗口逻辑坐标)。
         * @param border_thickness 边缘检测厚度(逻辑像素)。
         * @return 可拉伸的边缘组合,若不在拉伸区域返回空。
         */
        Qt::Edges resizeEdgesAt(const QPoint &window_pos, int border_thickness) const;

        /**
         * @brief 判断指定方向的边缘是否允许拉伸。
         * @param edges 需要判断的边缘组合,默认四条边。
         * @return 允许返回 true,否则返回 false。
         */
        bool canResize(Qt::Edges edges = Qt::LeftEdge | Qt::TopEdge | Qt::RightEdge | Qt::BottomEdge) const;

        /**
         * @brief 判断窗口当前是否允许最大化。
         * @return 允许返回 true,否则返回 false。
         */
        bool canMaximize() const;

        /**
         * @brief 查询窗口属性的默认实现,从内部缓存中读取。
         * @param key 属性键名。
         * @return 缓存的属性值,未命中返回无效 QVariant。
         */
        virtual QVariant windowAttribute(const QString &key) const;

        /**
         * @brief 设置窗口属性的默认实现,由派生类按平台覆盖。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 默认返回 false,派生类需在成功时返回 true。
         */
        virtual bool setWindowAttribute(const QString &key, const QVariant &value);

        /**
         * @brief 显示系统菜单的默认实现,由派生类按平台覆盖。
         * @param global_pos 菜单弹出位置(屏幕全局坐标)。
         */
        virtual void showSystemMenu(const QPoint &global_pos);

        /**
         * @brief 将窗口居中显示在所在屏幕。
         */
        virtual void centerOnScreen();

        /**
         * @brief 将窗口提升为前台并请求激活。
         */
        virtual void activateWindow();

    protected:
        /**
         * @brief 平台初始化的钩子,默认无操作,派生类覆盖以挂接平台资源。
         * @return 默认返回 true 表示无需额外初始化。
         */
        virtual bool attachToPlatform();

        /**
         * @brief 平台清理的钩子,默认无操作,派生类覆盖以释放平台资源。
         */
        virtual void teardownPlatform();

        /**
         * @brief 获取窗口项代理的原始指针。
         * @return 代理指针,可能为 nullptr。
         */
        WindowDelegate *itemDelegate() const;

        /**
         * @brief 从代理刷新当前关联的 QWindow。
         * @return 仍有有效窗口返回 true,否则返回 false。
         */
        bool refreshWindow();

        /**
         * @brief 写入属性缓存,供 windowAttribute() 读取。
         * @param key 属性键名。
         * @param value 属性值。
         */
        void setCachedAttribute(const QString &key, const QVariant &value);

    private:
        /**
         * @brief 判断对象是否属于当前窗口,用于过滤跨窗口对象。
         * @param item 待判断对象。
         * @return 属于当前窗口返回 true,否则返回 false。
         */
        bool acceptsItem(const QObject *item) const;

        /**
         * @brief 判断给定窗口坐标是否落在某可见可用对象的几何范围内。
         * @param item 目标对象。
         * @param window_pos 窗口坐标。
         * @return 命中返回 true,否则返回 false。
         */
        bool contains(const QObject *item, const QPoint &window_pos) const;

        /**
         * @brief 清理已被释放的弱引用对象。
         */
        void removeDeadItems();

        std::unique_ptr<WindowDelegate> item_delegate_;
        QPointer<QWindow> window_;
        QPointer<QObject> caption_area_;
        QHash<CaptionButton, QPointer<QObject>> caption_buttons_;
        QList<QPointer<QObject>> caption_interactive_items_;
        QHash<QString, QVariant> attributes_;
        bool is_ready_ = false;
    };
}// namespace HandyWindow::Internal
