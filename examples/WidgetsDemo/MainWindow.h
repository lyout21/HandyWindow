#pragma once

#include <QMainWindow>

namespace HandyWindow
{
    class WidgetWindowShell;
}

/**
 * @brief Widgets 示例的主窗口,演示如何把 WidgetWindowShell
 *        绑定到 QMainWindow 并接管标题栏与系统按钮。
 */
class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief 构造主窗口,完成布局与代理初始化。
     */
    explicit MainWindow(QWidget *parent = nullptr);

private:
    HandyWindow::WidgetWindowShell *shell_ = nullptr;
};
