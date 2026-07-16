#pragma once

#include "Platform/Qt/QtWindowContext.h"

#include <QRectF>

namespace HandyWindow::Internal
{
    /**
     * @brief macOS 平台的窗口上下文实现,负责配置 NSWindow 的标题栏、系统按钮与
     *        NSVisualEffectView 模糊效果,并在状态变化后恢复属性。
     */
    class CocoaWindowContext final : public QtWindowContext
    {
        Q_OBJECT

    public:
        /**
         * @brief 使用给定的窗口项代理构造 Cocoa 上下文。
         * @param item_delegate 窗口项代理(取得所有权)。
         * @param parent Qt 父对象。
         */
        explicit CocoaWindowContext(std::unique_ptr<WindowDelegate> item_delegate, QObject *parent = nullptr);

        /**
         * @brief 析构,并触发平台层清理。
         */
        ~CocoaWindowContext() override;

        /**
         * @brief 查询 macOS 平台特有属性。
         * @param key 属性键名。
         * @return 属性值,未识别的键交回父类。
         */
        QVariant windowAttribute(const QString &key) const override;

        /**
         * @brief 设置 macOS 平台特有属性。
         * @param key 属性键名。
         * @param value 属性值。
         * @return 设置成功返回 true,失败返回 false。
         */
        bool setWindowAttribute(const QString &key, const QVariant &value) override;

    protected:
        /**
         * @brief 在父类初始化之上配置 NSWindow 的标题栏与全尺寸内容视图。
         * @return 初始化成功返回 true,失败返回 false。
         */
        bool attachToPlatform() override;

        /**
         * @brief 还原 NSWindow 配置,并卸载父类资源。
         */
        void teardownPlatform() override;

        /**
         * @brief 在父类事件处理之外响应 WinIdChange / WindowStateChange 重新应用配置。
         * @param watched 事件接收对象。
         * @param event 事件指针。
         * @return 已吸收事件返回 true,否则交回父类。
         */
        bool eventFilter(QObject *watched, QEvent *event) override;

        /**
         * @brief Cocoa 不使用 Qt::FramelessWindowHint,由原生窗口接管装饰。
         * @return 始终返回 false。
         */
        bool usesFramelessWindowHint() const override;

        /**
         * @brief Cocoa 不处理拉伸边缘命中,交由原生窗口处理。
         * @return 始终返回 false。
         */
        bool handlesResizeEdges() const override;

    private:
        /**
         * @brief 配置当前 NSWindow,保存原始状态并应用透明标题栏等设置。
         * @return 配置成功返回 true,失败返回 false。
         */
        bool configureNativeWindow();

        /**
         * @brief 恢复 configureNativeWindow 保存的原始 NSWindow 状态。
         */
        void restoreNativeWindow();

        /**
         * @brief 重新应用所有缓存的属性,通常在状态变化后调用。
         */
        void reapplyWindowAttributes();

        /**
         * @brief 根据 no_caption_buttons_ 隐藏或显示三枚原生系统按钮。
         * @return 应用成功返回 true,失败或目标窗口缺失返回 false。
         */
        bool applyCaptionButtonVisibility();

        /**
         * @brief 应用自定义的系统按钮偏移位置。
         * @return 应用成功返回 true,失败返回 false。
         */
        bool applyCaptionButtonOffset();

        /**
         * @brief 应用指定的模糊效果(none/system/light/dark)。
         * @param effect 模糊效果名,空字符串等同于 "none"。
         * @return 应用成功返回 true,失败返回 false。
         */
        bool applyBlurEffect(const QString &effect);

        /**
         * @brief 移除并释放当前的 NSVisualEffectView。
         */
        void releaseVisualEffectView();

        bool no_caption_buttons_ = false;
        QString blur_effect_;
        QPoint caption_button_offset_;
        void *visual_effect_view_ = nullptr;
        void *configured_window_ = nullptr;
        void *original_background_color_ = nullptr;
        quint64 original_style_mask_ = 0;
        qintptr original_title_visibility_ = 0;
        bool original_titlebar_transparent_ = false;
        bool original_movable_by_background_ = false;
        bool original_opaque_ = true;
        bool original_caption_button_hidden_[3] = {};
        QRectF original_caption_button_frames_[3];
        bool native_state_saved_ = false;
        bool caption_button_offset_set_ = false;
    };
}// namespace HandyWindow::Internal
