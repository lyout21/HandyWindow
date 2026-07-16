#pragma once

#include "Platform/Qt/QtWindowContext.h"

#include <QMargins>

namespace HandyWindow::Internal
{
    /**
     * @brief Linux 平台的窗口上下文实现,在 Qt 回退基础上探测桌面环境、合成器、会话类型,
     *        并提供 GTK 阴影、Wayland 系统菜单等扩展能力。
     */
    class LinuxWindowContext final : public QtWindowContext
    {
        Q_OBJECT

    public:
        /**
         * @brief 使用给定的窗口项代理构造 Linux 上下文。
         * @param item_delegate 窗口项代理(取得所有权)。
         * @param parent Qt 父对象。
         */
        explicit LinuxWindowContext(std::unique_ptr<WindowDelegate> item_delegate, QObject *parent = nullptr);

        /**
         * @brief 查询 Linux 平台特有属性,如桌面、合成器、会话类型、GTK 阴影等。
         * @param key 属性键名。
         * @return 属性值,未识别的键交回父类。
         */
        QVariant windowAttribute(const QString &key) const override;

        /**
         * @brief 设置 Linux 平台特有属性,目前主要用于 X11 上的 GTK 帧外延边距。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setWindowAttribute(const QString &key, const QVariant &value) override;

        /**
         * @brief 请求 Linux 窗口管理器显示原生系统菜单,不支持时安全返回。
         * @param global_pos 菜单弹出位置(屏幕全局坐标)。
         */
        void showSystemMenu(const QPoint &global_pos) override;

    protected:
        /**
         * @brief Wayland 会话下禁止手动移动/拉伸,避免与合成器冲突。
         * @return Wayland 下返回 false,其它情况返回 true。
         */
        bool allowManualMoveResize() const override;

    private:
        /**
         * @brief 探测当前桌面环境名称(如 gnome/kde/xfce)。
         * @return 桌面环境名称(小写)。
         */
        QString detectDesktop() const;

        /**
         * @brief 推断当前合成器名称(mutter/kwin/hyprland 等)。
         * @return 合成器名称,无法识别时返回 "unknown"。
         */
        QString detectCompositor() const;

        /**
         * @brief 推断当前会话类型(wayland/x11)。
         * @return 会话类型字符串。
         */
        QString detectSessionType() const;

        /**
         * @brief 判断当前是否运行在 Wayland 会话中。
         * @return 是返回 true,否则返回 false。
         */
        bool isWaylandSession() const;

        /**
         * @brief 判断当前是否运行在 X11 会话中。
         * @return 是返回 true,否则返回 false。
         */
        bool isX11Session() const;

        /**
         * @brief 在 X11 上设置 _GTK_FRAME_EXTENTS 属性(占位实现)。
         * @param margins 需要写入的帧外延边距(逻辑像素)。
         * @return 应用成功返回 true,占位实现始终返回 false。
         */
        bool applyGtkFrameExtents(const QMargins &margins);

        QMargins gtk_frame_extents_{};
        bool gtk_frame_extents_set_ = false;
    };
}// namespace HandyWindow::Internal
