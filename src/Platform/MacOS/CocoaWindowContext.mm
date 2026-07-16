#include "CocoaWindowContext.h"

#include <QEvent>
#include <QTimer>
#include <QWindow>

#import <AppKit/AppKit.h>

namespace HandyWindow::Internal
{
    namespace
    {
        /**
         * @brief 从 QWindow 获取对应的 NSWindow 指针。
         * @param window 关联的 QWindow。
         * @return NSWindow 指针,无法获取时返回 nil。
         */
        NSWindow *nativeWindow(QWindow *window)
        {
            if (!window)
            {
                return nil;
            }
            NSView *view = reinterpret_cast<NSView *>(window->winId());
            return view.window;
        }
    }// namespace

    /**
     * @brief 使用给定的窗口项代理构造 Cocoa 上下文。
     * @param item_delegate 窗口项代理(取得所有权)。
     * @param parent Qt 父对象。
     */
    CocoaWindowContext::CocoaWindowContext(std::unique_ptr<WindowDelegate> item_delegate, QObject *parent)
        : QtWindowContext(std::move(item_delegate), parent)
    {
    }

    /**
     * @brief 析构,并触发平台层清理。
     */
    CocoaWindowContext::~CocoaWindowContext()
    {
        teardownPlatform();
    }

    /**
     * @brief 查询 macOS 平台特有属性。
     * @param key 属性键名。
     * @return 属性值,未识别的键交回父类。
     */
    QVariant CocoaWindowContext::windowAttribute(const QString &key) const
    {
        if (key == QStringLiteral("no-caption-buttons"))
        {
            return no_caption_buttons_;
        }
        if (key == QStringLiteral("blur-effect"))
        {
            return blur_effect_;
        }
        if (key == QStringLiteral("caption-button-offset"))
        {
            NSWindow *native_window = nativeWindow(window());
            NSButton *close_button = [native_window standardWindowButton:NSWindowCloseButton];
            NSView *caption_area = close_button.superview;
            return close_button && caption_area ? QPoint(qRound(NSMinX(close_button.frame)), qRound(NSHeight(caption_area.bounds) - NSMaxY(close_button.frame))) : QPoint();
        }
        if (key == QStringLiteral("caption-height"))
        {
            NSWindow *native_window = nativeWindow(window());
            NSButton *close_button = [native_window standardWindowButton:NSWindowCloseButton];
            return close_button.superview ? qRound(NSHeight(close_button.superview.bounds)) : 0;
        }
        return QtWindowContext::windowAttribute(key);
    }

    /**
     * @brief 设置 macOS 平台特有属性。
     * @param key 属性键名。
     * @param value 属性值。
     * @return 设置成功返回 true,失败返回 false。
     */
    bool CocoaWindowContext::setWindowAttribute(const QString &key, const QVariant &value)
    {
        NSWindow *native_window = nativeWindow(window());
        if (!native_window)
        {
            return false;
        }
        if (key == QStringLiteral("no-caption-buttons") && value.canConvert<bool>())
        {
            const bool old_value = no_caption_buttons_;
            no_caption_buttons_ = value.toBool();
            if (!applyCaptionButtonVisibility())
            {
                no_caption_buttons_ = old_value;
                return false;
            }
            return true;
        }
        if (key == QStringLiteral("blur-effect"))
        {
            const QString effect = value.type() == QVariant::Bool ? (value.toBool() ? QStringLiteral("system") : QStringLiteral("none")) : value.toString().toLower();
            if (effect != QStringLiteral("none") && effect != QStringLiteral("system") && effect != QStringLiteral("light") && effect != QStringLiteral("dark"))
            {
                return false;
            }
            if (!applyBlurEffect(effect))
            {
                return false;
            }
            blur_effect_ = effect;
            return true;
        }
        if (key == QStringLiteral("caption-button-offset") && value.canConvert<QPoint>())
        {
            NSButton *close_button = [native_window standardWindowButton:NSWindowCloseButton];
            NSButton *minimize_button = [native_window standardWindowButton:NSWindowMiniaturizeButton];
            NSButton *zoom_button = [native_window standardWindowButton:NSWindowZoomButton];
            if (!close_button || !minimize_button || !zoom_button)
            {
                return false;
            }
            caption_button_offset_ = value.toPoint();
            caption_button_offset_set_ = true;
            if (!applyCaptionButtonOffset())
            {
                caption_button_offset_set_ = false;
                return false;
            }
            return true;
        }
        return false;
    }

    /**
     * @brief 在父类初始化之上配置 NSWindow 的标题栏与全尺寸内容视图。
     * @return 初始化成功返回 true,失败返回 false。
     */
    bool CocoaWindowContext::attachToPlatform()
    {
        if (!QtWindowContext::attachToPlatform())
        {
            return false;
        }
        if (!configureNativeWindow())
        {
            QtWindowContext::teardownPlatform();
            return false;
        }
        return true;
    }

    /**
     * @brief 还原 NSWindow 配置,并卸载父类资源。
     */
    void CocoaWindowContext::teardownPlatform()
    {
        QtWindowContext::teardownPlatform();
        restoreNativeWindow();
    }

    /**
     * @brief 在父类事件处理之外响应 WinIdChange / WindowStateChange 重新应用配置。
     * @param watched 事件接收对象。
     * @param event 事件指针。
     * @return 已吸收事件返回 true,否则交回父类。
     */
    bool CocoaWindowContext::eventFilter(QObject *watched, QEvent *event)
    {
        const bool result = QtWindowContext::eventFilter(watched, event);
        if (watched == hostObject() && event->type() == QEvent::WinIdChange)
        {
            configureNativeWindow();
        }
        else if (watched == hostObject() && event->type() == QEvent::WindowStateChange)
        {
            QTimer::singleShot(0, this, [this] { reapplyWindowAttributes(); });
        }
        return result;
    }

    /**
     * @brief Cocoa 不使用 Qt::FramelessWindowHint,由原生窗口接管装饰。
     * @return 始终返回 false。
     */
    bool CocoaWindowContext::usesFramelessWindowHint() const
    {
        return false;
    }

    /**
     * @brief Cocoa 不处理拉伸边缘命中,交由原生窗口处理。
     * @return 始终返回 false。
     */
    bool CocoaWindowContext::handlesResizeEdges() const
    {
        return false;
    }

    /**
     * @brief 配置当前 NSWindow,保存原始状态并应用透明标题栏等设置。
     * @return 配置成功返回 true,失败返回 false。
     */
    bool CocoaWindowContext::configureNativeWindow()
    {
        NSWindow *native_window = nativeWindow(window());
        if (!native_window)
        {
            restoreNativeWindow();
            return false;
        }
        if (configured_window_ == native_window && native_state_saved_)
        {
            reapplyWindowAttributes();
            return true;
        }

        restoreNativeWindow();
        configured_window_ = native_window;
        original_style_mask_ = static_cast<quint64>(native_window.styleMask);
        original_titlebar_transparent_ = native_window.titlebarAppearsTransparent;
        original_title_visibility_ = static_cast<qintptr>(native_window.titleVisibility);
        original_movable_by_background_ = native_window.movableByWindowBackground;
        original_opaque_ = native_window.opaque;
        original_background_color_ = [native_window.backgroundColor retain];
        for (NSUInteger index = 0; index < 3; ++index)
        {
            NSButton *button = [native_window standardWindowButton:static_cast<NSWindowButton>(NSWindowCloseButton + index)];
            original_caption_button_hidden_[index] = button ? button.hidden : false;
            if (button)
            {
                const NSRect frame = button.frame;
                original_caption_button_frames_[index] = QRectF(NSMinX(frame), NSMinY(frame), NSWidth(frame), NSHeight(frame));
            }
        }
        native_state_saved_ = true;

        native_window.styleMask |= NSWindowStyleMaskFullSizeContentView;
        native_window.titlebarAppearsTransparent = YES;
        native_window.titleVisibility = window() && window()->windowState() == Qt::WindowFullScreen ? NSWindowTitleVisible : NSWindowTitleHidden;
        native_window.movableByWindowBackground = NO;
        reapplyWindowAttributes();
        return true;
    }

    /**
     * @brief 恢复 configureNativeWindow 保存的原始 NSWindow 状态。
     */
    void CocoaWindowContext::restoreNativeWindow()
    {
        releaseVisualEffectView();
        NSWindow *current_window = nativeWindow(window());
        if (native_state_saved_ && configured_window_ && configured_window_ == current_window)
        {
            NSWindow *native_window = static_cast<NSWindow *>(configured_window_);
            native_window.styleMask = static_cast<NSWindowStyleMask>(original_style_mask_);
            native_window.titlebarAppearsTransparent = original_titlebar_transparent_;
            native_window.titleVisibility = static_cast<NSWindowTitleVisibility>(original_title_visibility_);
            native_window.movableByWindowBackground = original_movable_by_background_;
            native_window.opaque = original_opaque_;
            native_window.backgroundColor = static_cast<NSColor *>(original_background_color_);
            for (NSUInteger index = 0; index < 3; ++index)
            {
                NSButton *button = [native_window standardWindowButton:static_cast<NSWindowButton>(NSWindowCloseButton + index)];
                button.hidden = original_caption_button_hidden_[index];
                const QRectF frame = original_caption_button_frames_[index];
                button.frame = NSMakeRect(frame.x(), frame.y(), frame.width(), frame.height());
            }
        }
        if (original_background_color_)
        {
            [static_cast<NSColor *>(original_background_color_) release];
        }
        original_background_color_ = nullptr;
        configured_window_ = nullptr;
        native_state_saved_ = false;
    }

    /**
     * @brief 重新应用所有缓存的属性,通常在状态变化后调用。
     */
    void CocoaWindowContext::reapplyWindowAttributes()
    {
        NSWindow *native_window = nativeWindow(window());
        if (!native_window || configured_window_ != native_window)
        {
            return;
        }

        const bool full_screen = window() && window()->windowState() == Qt::WindowFullScreen;
        native_window.titleVisibility = full_screen ? NSWindowTitleVisible : NSWindowTitleHidden;
        if (!full_screen)
        {
            applyCaptionButtonVisibility();
            applyCaptionButtonOffset();
        }
        if (!blur_effect_.isEmpty())
        {
            applyBlurEffect(blur_effect_);
        }
    }

    /**
     * @brief 根据 no_caption_buttons_ 隐藏或显示三枚原生系统按钮。
     * @return 应用成功返回 true,失败或目标窗口缺失返回 false。
     */
    bool CocoaWindowContext::applyCaptionButtonVisibility()
    {
        NSWindow *native_window = nativeWindow(window());
        if (!native_window)
        {
            return false;
        }
        for (NSWindowButton button = NSWindowCloseButton; button <= NSWindowZoomButton; button = static_cast<NSWindowButton>(button + 1))
        {
            [native_window standardWindowButton:button].hidden = no_caption_buttons_;
        }
        return true;
    }

    /**
     * @brief 应用自定义的系统按钮偏移位置。
     * @return 应用成功返回 true,失败返回 false。
     */
    bool CocoaWindowContext::applyCaptionButtonOffset()
    {
        if (!caption_button_offset_set_)
        {
            return true;
        }
        NSWindow *native_window = nativeWindow(window());
        NSButton *close_button = [native_window standardWindowButton:NSWindowCloseButton];
        NSButton *minimize_button = [native_window standardWindowButton:NSWindowMiniaturizeButton];
        NSButton *zoom_button = [native_window standardWindowButton:NSWindowZoomButton];
        NSView *caption_area = close_button.superview;
        if (!close_button || !minimize_button || !zoom_button || !caption_area)
        {
            return false;
        }

        const CGFloat spacing = NSMinX(minimize_button.frame) - NSMinX(close_button.frame);
        for (NSUInteger index = 0; index < 3; ++index)
        {
            NSButton *button = index == 0 ? close_button : index == 1 ? minimize_button
                                                                      : zoom_button;
            NSRect frame = button.frame;
            frame.origin.x = caption_button_offset_.x() + spacing * index;
            frame.origin.y = NSHeight(caption_area.bounds) - caption_button_offset_.y() - NSHeight(frame);
            button.frame = frame;
        }
        return true;
    }

    /**
     * @brief 应用指定的模糊效果(none/system/light/dark)。
     * @param effect 模糊效果名,空字符串等同于 "none"。
     * @return 应用成功返回 true,失败返回 false。
     */
    bool CocoaWindowContext::applyBlurEffect(const QString &effect)
    {
        NSWindow *native_window = nativeWindow(window());
        if (!native_window)
        {
            return false;
        }

        releaseVisualEffectView();
        if (effect == QStringLiteral("none"))
        {
            if (native_state_saved_ && configured_window_ == native_window)
            {
                native_window.opaque = original_opaque_;
                native_window.backgroundColor = static_cast<NSColor *>(original_background_color_);
            }
            return true;
        }

        NSVisualEffectView *effect_view = [[NSVisualEffectView alloc] initWithFrame:native_window.contentView.bounds];
        effect_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        effect_view.blendingMode = NSVisualEffectBlendingModeBehindWindow;
        effect_view.material = NSVisualEffectMaterialUnderWindowBackground;
        effect_view.state = NSVisualEffectStateFollowsWindowActiveState;
        if (effect == QStringLiteral("dark"))
        {
            effect_view.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        }
        else if (effect == QStringLiteral("light"))
        {
            effect_view.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
        }
        [native_window.contentView addSubview:effect_view positioned:NSWindowBelow relativeTo:nil];
        visual_effect_view_ = effect_view;
        native_window.opaque = NO;
        native_window.backgroundColor = NSColor.clearColor;
        return true;
    }

    /**
     * @brief 移除并释放当前的 NSVisualEffectView。
     */
    void CocoaWindowContext::releaseVisualEffectView()
    {
        if (!visual_effect_view_)
        {
            return;
        }
        NSVisualEffectView *effect_view = static_cast<NSVisualEffectView *>(visual_effect_view_);
        [effect_view removeFromSuperview];
        [effect_view release];
        visual_effect_view_ = nullptr;
    }
}// namespace HandyWindow::Internal
