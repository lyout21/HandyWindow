#pragma once

namespace HandyWindow::Internal
{
    enum class HitTestResult
    {
        Client,
        Caption,
        SystemMenu,
        MinimizeButton,
        MaximizeButton,
        CloseButton,
        HelpButton,
        Left,
        Top,
        Right,
        Bottom,
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight,
    };

    enum class CaptionButton
    {
        Unknown,
        Icon,
        Help,
        Minimize,
        Maximize,
        Close,
    };
}// namespace HandyWindow::Internal
