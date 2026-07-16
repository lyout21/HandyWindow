#include <HandyWindow/QuickWindowShell.h>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <qqml.h>

/**
 * @brief Quick 示例的入口,注册 WindowShell 类型并加载 Main.qml。
 */
int main(int argc, char *argv[])
{
// #ifdef Q_OS_WIN
//     // D3D 实时拉伸的解决方案要求渲染帧立即提交、不与 VSync 同步,
//     // 以便 DWM 能够呈现每一次交互式拉伸的中间帧。
//     qputenv("QSG_NO_VSYNC", "1");
//     qputenv("QT_D3D_NO_VBLANK_THREAD", "1");
//     qputenv("QT_QPA_UPDATE_IDLE_TIME", "0");
//     qputenv("QSG_RHI_BACKEND", "d3d11");
//     qputenv("QT_QPA_DISABLE_REDIRECTION_SURFACE", "1");
// #endif
    QGuiApplication application(argc, argv);
    // QQuickWindow::setDefaultAlphaBuffer(true);
    qmlRegisterType<HandyWindow::QuickWindowShell>("HandyWindow", 1, 0, "WindowShell");
    QQmlApplicationEngine engine;
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    return engine.rootObjects().isEmpty() ? 1 : application.exec();
}
