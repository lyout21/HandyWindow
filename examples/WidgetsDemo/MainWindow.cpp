#include "MainWindow.h"

#include <HandyWindow/FramelessWindowAgent.h>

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
    , agent_(new HandyWindow::FramelessWindowAgent(this))
{
    setWindowTitle(tr("HandyWindow Widgets Demo"));
    resize(900, 560);

    auto central_widget = new QWidget(this);
    auto root_layout = new QVBoxLayout(central_widget);
    root_layout->setContentsMargins(0, 0, 0, 0);
    root_layout->setSpacing(0);

    auto title_bar = new QWidget(central_widget);
    title_bar->setFixedHeight(42);
    title_bar->setObjectName(QStringLiteral("titleBar"));
    auto title_layout = new QHBoxLayout(title_bar);
    title_layout->setContentsMargins(8, 0, 0, 0);

    auto icon_button = new QPushButton(title_bar);
    icon_button->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
    icon_button->setFixedSize(34, 34);
    auto title_label = new QLabel(windowTitle(), title_bar);
    auto settings_button = new QPushButton(tr("Settings"), title_bar);
    auto minimize_button = new QPushButton(QStringLiteral("—"), title_bar);
    auto maximize_button = new QPushButton(QStringLiteral("□"), title_bar);
    auto close_button = new QPushButton(QStringLiteral("×"), title_bar);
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
    root_layout->addWidget(title_bar);
    root_layout->addWidget(content, 1);
    setCentralWidget(central_widget);

    if (agent_->setup(this))
    {
        agent_->setTitleBar(title_bar);
        agent_->setSystemButton(HandyWindow::FramelessWindowAgent::SystemButton::WindowIcon, icon_button);
        agent_->setSystemButton(HandyWindow::FramelessWindowAgent::SystemButton::Minimize, minimize_button);
        agent_->setSystemButton(HandyWindow::FramelessWindowAgent::SystemButton::Maximize, maximize_button);
        agent_->setSystemButton(HandyWindow::FramelessWindowAgent::SystemButton::Close, close_button);
        agent_->setHitTestVisible(settings_button);
    }

    connect(icon_button, &QPushButton::clicked, this, [this, icon_button] { agent_->showSystemMenu(icon_button->mapToGlobal(QPoint(0, icon_button->height()))); });
    connect(minimize_button, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximize_button, &QPushButton::clicked, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
    connect(close_button, &QPushButton::clicked, this, &QWidget::close);
}
