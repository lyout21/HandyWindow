add_executable(HandyWindowWidgetsDemo WIN32
    Main.cpp
    MainWindow.cpp
    MainWindow.h
    WindowsManifest.rc
)

target_link_libraries(HandyWindowWidgetsDemo PRIVATE HandyWindow::Widgets)
