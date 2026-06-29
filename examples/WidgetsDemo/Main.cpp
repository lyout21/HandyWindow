#include "MainWindow.h"

#include <QApplication>

/**
 * @brief Widgets 示例的入口,创建 MainWindow 并启动事件循环。
 */
int main(int argc, char *argv[])
{
    QGuiApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    QApplication application(argc, argv);
    MainWindow window;
    window.show();
    return application.exec();
}
