#pragma once

#include "Core/AbstractWindowContext.h"
#include "Core/QtCompat.h"

#include "Win32WindowHook.h"

#include <QAbstractNativeEventFilter>
#include <QMargins>

namespace HandyWindow::Internal
{
    /**
     * @brief Windows 平台的无边框窗口上下文实现,
     *        负责裁剪非客户区、转发命中测试、应用 DWM 暗色/Mica/Blur 等效果。
     */
    class Win32WindowContext final : public AbstractWindowContext, public QAbstractNativeEventFilter
    {
        Q_OBJECT

    public:
        /**
         * @brief 使用给定的窗口项代理构造 Win32 上下文。
         * @param item_delegate 窗口项代理(取得所有权)。
         * @param parent Qt 父对象。
         */
        explicit Win32WindowContext(std::unique_ptr<WindowItemDelegate> item_delegate, QObject *parent = nullptr);

        /**
         * @brief 析构,并触发平台层清理。
         */
        ~Win32WindowContext() override;

        /**
         * @brief 查询 Windows 平台特有属性,如边框厚度、Mica/Acrylic、额外边距等。
         * @param key 属性键名。
         * @return 属性值,未识别的键返回无效 QVariant。
         */
        QVariant windowAttribute(const QString &key) const override;

        /**
         * @brief 设置 Windows 平台特有属性,并在成功时缓存到内部状态。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setWindowAttribute(const QString &key, const QVariant &value) override;

        /**
         * @brief 弹出 Windows 原生系统菜单。
         * @param global_pos 弹出位置(逻辑全局坐标)。
         */
        void showSystemMenu(const QPoint &global_pos) override;

        /**
         * @brief 将窗口提升为前台并请求系统级激活。
         */
        void raiseWindow() override;

    protected:
        /**
         * @brief 安装事件过滤器与原生事件过滤器,绑定原生窗口。
         * @return 初始化成功返回 true,失败返回 false。
         */
        bool setupPlatform() override;

        /**
         * @brief 卸载事件过滤器、还原窗口风格、卸载窗口过程钩子。
         */
        void teardownPlatform() override;

        /**
         * @brief 监听 WinIdChange,在原生窗口变化时重新绑定钩子。
         * @param watched 事件接收对象。
         * @param event 事件指针。
         * @return 已吸收事件返回 true,否则交回父类。
         */
        bool eventFilter(QObject *watched, QEvent *event) override;

        /**
         * @brief 拦截 WM_NCCALCSIZE 以裁剪非客户区,并按需调用 DwmFlush 减少撕裂。
         * @param event_type 原生事件类型字符串。
         * @param message 原生消息指针(MSG*)。
         * @param result 原生过程的返回值出参。
         * @return 已处理 NCCALCSIZE 返回 true,否则返回 false。
         */
        bool nativeEventFilter(const QByteArray &event_type, void *message, NativeEventResult *result) override;

    private:
        /**
         * @brief 判断是否保留系统左右下边框(Widgets 模式默认保留)。
         * @return 保留返回 true,否则返回 false。
         */
        bool usesSystemBorders() const;

        /**
         * @brief 绑定原生窗口:修改风格、安装钩子、应用 DWM 边距。
         * @return 绑定成功返回 true,失败返回 false。
         */
        bool bindNativeWindow();

        /**
         * @brief 恢复 bindNativeWindow 修改前的窗口风格。
         */
        void restoreNativeWindowStyle();

        /**
         * @brief 重新应用所有缓存的窗口属性并强制刷新一次窗口框架。
         *        由 DPI、主题、显示拓扑变化触发,以保证暗色模式、材质、
         *        额外边距等在新系统状态下保持一致。
         */
        void refreshFrame();

        /**
         * @brief 窗口过程钩子的消息处理。
         * @param window 消息所属窗口。
         * @param message 消息号。
         * @param w_param WPARAM。
         * @param l_param LPARAM。
         * @param handled 出参,标记消息是否被本类处理。
         * @return 当 handled 为 true 时,作为消息处理结果返回。
         */
        LRESULT handleMessage(HWND window, UINT message, WPARAM w_param, LPARAM l_param, bool &handled);

        /**
         * @brief 原生坐标下的命中测试,把窗口坐标命中结果与拉伸边缘合并。
         * @param native_global_pos 原生屏幕坐标。
         * @return 命中区域枚举。
         */
        HitTestResult nativeHitTest(const QPoint &native_global_pos) const;

        /**
         * @brief 计算原生坐标位于窗口边缘的可拉伸方向。
         * @param native_global_pos 原生屏幕坐标。
         * @return 可拉伸的边缘组合。
         */
        Qt::Edges nativeResizeEdgesAt(const QPoint &native_global_pos) const;

        /**
         * @brief 原生屏幕坐标转换为逻辑全局坐标。
         * @param native_global_pos 原生屏幕坐标。
         * @return 逻辑全局坐标。
         */
        QPoint nativeToLogicalGlobal(const QPoint &native_global_pos) const;

        /**
         * @brief 逻辑全局坐标转换为原生屏幕坐标。
         * @param logical_global_pos 逻辑全局坐标。
         * @return 原生屏幕坐标。
         */
        QPoint logicalToNativeGlobal(const QPoint &logical_global_pos) const;

        /**
         * @brief 当前 DPI 下的逻辑边框厚度。
         * @return 边框厚度(逻辑像素)。
         */
        int borderThickness() const;

        /**
         * @brief 当前 DPI 下的逻辑标题栏高度。
         * @return 标题栏高度(逻辑像素)。
         */
        int titleBarHeight() const;

        /**
         * @brief 当前 DPI 下的原生标题栏高度。
         * @return 标题栏高度(原生像素)。
         */
        int nativeTitleBarHeight() const;

        /**
         * @brief 系统按钮顶部用于触发窗口拉伸的边带宽度。
         * @return 边带宽度(原生像素)。
         */
        int systemButtonResizeBorder() const;

        /**
         * @brief 应用/取消 DWM 沉浸式暗色模式。
         * @param enabled true 启用,false 关闭。
         * @return 应用成功返回 true,失败或不支持返回 false。
         */
        bool applyDarkMode(bool enabled);

        /**
         * @brief 应用 DWM 系统背景类型(Mica/Acrylic/Mica Alt/无)。
         * @param backdrop_type DWMSBT_* 枚举值。
         * @return 应用成功返回 true,失败或不支持返回 false。
         */
        bool applyBackdrop(int backdrop_type);

        /**
         * @brief 应用旧式 DWM 模糊效果。
         * @param enabled true 启用,false 关闭。
         * @return 应用成功返回 true,失败返回 false。
         */
        bool applyBlur(bool enabled);

        /**
         * @brief 应用 DwmExtendFrameIntoClientArea 的额外边距。
         * @param margins 逻辑像素的额外边距。
         * @return 应用成功返回 true,失败返回 false。
         */
        bool applyExtraMargins(const QMargins &margins);

        /**
         * @brief 在原生屏幕坐标下显示原生系统菜单。
         * @param native_global_pos 原生屏幕坐标。
         */
        void showNativeSystemMenu(const QPoint &native_global_pos);

        /**
         * @brief 在客户区顶部绘制一像素强调色描边,弥补 Win10 无顶部边框的问题。
         * @param native_window 目标原生窗口。
         */
        void paintTopBorder(HWND native_window);

        Win32WindowHook hook_;
        HWND style_window_ = nullptr;
        LONG_PTR original_style_ = 0;
        bool dark_mode_ = false;
        bool dark_mode_set_ = false;
        QString active_material_;
        QMargins extra_margins_;
        bool extra_margins_set_ = false;
        bool tracking_system_button_ = false;
        // 防止 WM_SETTEXT/WM_SETICON 的防闪烁技巧在重入(嵌套 SendMessage、
        // 无障碍回调等)时把窗口错误地遗留在"风格上不可见"状态。
        bool suppressing_title_flicker_ = false;
        // 当前是否处于交互式 size/move 循环。只有在用户拖拽期间才允许
        // DwmFlush(),以避免 SWP_FRAMECHANGED、显示拓扑变化等触发的
        // 非拉伸 NCCALCSIZE 高频消息阻塞合成器。
        bool in_size_move_ = false;
    };
}// namespace HandyWindow::Internal
