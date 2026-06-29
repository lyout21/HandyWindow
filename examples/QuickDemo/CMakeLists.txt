add_executable(HandyWindowQuickDemo WIN32
    Main.cpp
    QuickDemo.qrc
    ../WidgetsDemo/WindowsManifest.rc
)

target_link_libraries(HandyWindowQuickDemo PRIVATE HandyWindow::Quick Qt${QT_VERSION_MAJOR}::Quick Qt${QT_VERSION_MAJOR}::Qml)
