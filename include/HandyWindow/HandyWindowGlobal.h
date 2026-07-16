#pragma once

#include <QtCore/qglobal.h>

#if defined(HANDY_WINDOW_STATIC)
    #define HANDY_WINDOW_CORE_EXPORT
    #define HANDY_WINDOW_EXPORT
    #define HANDY_WINDOW_QUICK_EXPORT
#else
    #if defined(HANDY_WINDOW_CORE_LIBRARY)
        #define HANDY_WINDOW_CORE_EXPORT Q_DECL_EXPORT
    #else
        #define HANDY_WINDOW_CORE_EXPORT Q_DECL_IMPORT
    #endif
    #if defined(HANDY_WINDOW_WIDGETS_LIBRARY)
        #define HANDY_WINDOW_EXPORT Q_DECL_EXPORT
    #else
        #define HANDY_WINDOW_EXPORT Q_DECL_IMPORT
    #endif
    #if defined(HANDY_WINDOW_QUICK_LIBRARY)
        #define HANDY_WINDOW_QUICK_EXPORT Q_DECL_EXPORT
    #else
        #define HANDY_WINDOW_QUICK_EXPORT Q_DECL_IMPORT
    #endif
#endif

#define HANDY_WINDOW_DISABLE_COPY(ClassName)     \
    ClassName(const ClassName &) = delete;       \
    ClassName &operator=(const ClassName &) = delete;

namespace HandyWindow::WindowAttribute
{
    inline constexpr auto kDarkMode = "dark-mode";
    inline constexpr auto kBorderThickness = "border-thickness";
    inline constexpr auto kCaptionHeight = "caption-height";
    inline constexpr auto kMica = "mica";
    inline constexpr auto kMicaAlt = "mica-alt";
    inline constexpr auto kAcrylicMaterial = "acrylic-material";
    inline constexpr auto kDwmBlur = "dwm-blur";
    inline constexpr auto kExtraMargins = "extra-margins";
    inline constexpr auto kNoCaptionButtons = "no-caption-buttons";
    inline constexpr auto kBlurEffect = "blur-effect";
    inline constexpr auto kCaptionButtonOffset = "caption-button-offset";
    inline constexpr auto kWindowSystem = "window-system";
    inline constexpr auto kManualPositionFallback = "manual-position-fallback";
}// namespace HandyWindow::WindowAttribute
