#include "MainWindow.h"

#include <HandyWindow/WidgetWindowShell.h>

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

/**
 * @brief 构造主窗口,完成布局与代理初始化。
 */
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , shell_(new HandyWindow::WidgetWindowShell(this))
{
    setWindowTitle(tr("HandyWindow Widgets Demo"));
    resize(900, 560);

    auto central_widget = new QWidget(this);
    auto root_layout = new QVBoxLayout(central_widget);
    root_layout->setContentsMargins(0, 0, 0, 0);
    root_layout->setSpacing(0);

    auto caption_area = new QWidget(central_widget);
    caption_area->setFixedHeight(42);
    caption_area->setObjectName(QStringLiteral("captionArea"));
    auto title_layout = new QHBoxLayout(caption_area);
    title_layout->setContentsMargins(8, 0, 0, 0);

    auto icon_button = new QPushButton(caption_area);
    icon_button->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
    icon_button->setFixedSize(34, 34);
    auto title_label = new QLabel(windowTitle(), caption_area);
    auto settings_button = new QPushButton(tr("Settings"), caption_area);
    auto minimize_button = new QPushButton(QStringLiteral("—"), caption_area);
    auto maximize_button = new QPushButton(QStringLiteral("□"), caption_area);
    auto close_button = new QPushButton(QStringLiteral("×"), caption_area);
    title_layout->addWidget(icon_button);
    title_layout->addWidget(title_label);
    title_layout->addStretch();
    title_layout->addWidget(settings_button);
    title_layout->addWidget(minimize_button);
    title_layout->addWidget(maximize_button);
    title_layout->addWidget(close_button);

    auto content = new QWidget(central_widget);
    auto content_layout = new QVBoxLayout(content);
    content_layout->addWidget(new QLabel(tr("System button actions are connected by the application."), content));
    content_layout->addWidget(new QLineEdit(tr("This input remains interactive inside the client area."), content));
    content_layout->addStretch();
    root_layout->addWidget(caption_area);
    root_layout->addWidget(content, 1);
    setCentralWidget(central_widget);

    if (shell_->attachTo(this))
    {
        shell_->setCaptionArea(caption_area);
        shell_->setCaptionButton(HandyWindow::WidgetWindowShell::CaptionButton::Icon, icon_button);
        shell_->setCaptionButton(HandyWindow::WidgetWindowShell::CaptionButton::Minimize, minimize_button);
        shell_->setCaptionButton(HandyWindow::WidgetWindowShell::CaptionButton::Maximize, maximize_button);
        shell_->setCaptionButton(HandyWindow::WidgetWindowShell::CaptionButton::Close, close_button);
        shell_->setCaptionInteractive(settings_button);
    }

    connect(icon_button, &QPushButton::clicked, this, [this, icon_button] { shell_->showSystemMenu(icon_button->mapToGlobal(QPoint(0, icon_button->height()))); });
    connect(minimize_button, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximize_button, &QPushButton::clicked, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    connect(close_button, &QPushButton::clicked, this, &QWidget::close);
}
