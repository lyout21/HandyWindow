set(HANDY_WINDOW_CORE_SOURCES
    ${PROJECT_SOURCE_DIR}/include/HandyWindow/StyleMonitor.h
    Core/WindowContext.cpp
    Core/WindowContext.h
    Core/HitTestResult.h
    Core/QtCompat.h
    Core/StyleDetection.cpp
    Core/StyleDetection.h
    Core/StyleMonitor.cpp
    Core/SystemWindowHelper.cpp
    Core/SystemWindowHelper.h
    Core/WindowContextFactory.cpp
    Core/WindowContextFactory.h
    Core/WindowDelegate.h
    Platform/Qt/QtWindowContext.cpp
    Platform/Qt/QtWindowContext.h
    Platform/Qt/WindowMoveManipulator.cpp
    Platform/Qt/WindowMoveManipulator.h
    Platform/Qt/WindowResizeManipulator.cpp
    Platform/Qt/WindowResizeManipulator.h
)

if(WIN32)
    list(APPEND HANDY_WINDOW_CORE_SOURCES
        Platform/Windows/Win11SnapLayoutBridge.cpp
        Platform/Windows/Win11SnapLayoutBridge.h
        Platform/Windows/Win32NonClientEventHelper.cpp
        Platform/Windows/Win32NonClientEventHelper.h
        Platform/Windows/Win32WindowHook.cpp
        Platform/Windows/Win32WindowHook.h
    )
endif()

if(WIN32 AND HANDY_WINDOW_ENABLE_WIN32_CONTEXT)
    list(APPEND HANDY_WINDOW_CORE_SOURCES
        Platform/Windows/Win32SystemMenu.cpp
        Platform/Windows/Win32SystemMenu.h
        Platform/Windows/Win32WindowContext.cpp
        Platform/Windows/Win32WindowContext.h
    )
endif()

if(APPLE)
    enable_language(OBJCXX)
    list(APPEND HANDY_WINDOW_CORE_SOURCES
        Platform/MacOS/CocoaWindowContext.h
        Platform/MacOS/CocoaWindowContext.mm
    )
endif()

if(UNIX AND NOT APPLE)
    if(QT_VERSION_MAJOR EQUAL 6)
        find_package(Qt6 CONFIG REQUIRED COMPONENTS GuiPrivate)
    endif()
    list(APPEND HANDY_WINDOW_CORE_SOURCES
        Platform/Linux/LinuxPlatformApi.cpp
        Platform/Linux/LinuxPlatformApi.h
        Platform/Linux/LinuxSystemMenu.cpp
        Platform/Linux/LinuxSystemMenu.h
        Platform/Linux/LinuxWindowContext.cpp
        Platform/Linux/LinuxWindowContext.h
    )
endif()

add_library(HandyWindowCore ${HANDY_WINDOW_LIBRARY_TYPE} ${HANDY_WINDOW_CORE_SOURCES})
add_library(HandyWindow::Core ALIAS HandyWindowCore)
set_target_properties(HandyWindowCore PROPERTIES EXPORT_NAME Core OUTPUT_NAME HandyWindowCore)
target_compile_definitions(HandyWindowCore PRIVATE HANDY_WINDOW_CORE_LIBRARY)
if(HANDY_WINDOW_BUILD_STATIC)
    target_compile_definitions(HandyWindowCore PUBLIC HANDY_WINDOW_STATIC)
endif()
target_compile_definitions(HandyWindowCore PRIVATE
    $<$<BOOL:${HANDY_WINDOW_ENABLE_WIN32_CONTEXT}>:HANDY_WINDOW_ENABLE_WIN32_CONTEXT>
    $<$<BOOL:${HANDY_WINDOW_ENABLE_QT_FALLBACK_CONTEXT}>:HANDY_WINDOW_ENABLE_QT_FALLBACK_CONTEXT>
    $<$<BOOL:${HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS}>:HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS>
    $<$<BOOL:${HANDY_WINDOW_FORCE_MANUAL_MOVE_RESIZE}>:HANDY_WINDOW_FORCE_MANUAL_MOVE_RESIZE>
)
target_include_directories(HandyWindowCore
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(HandyWindowCore PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui)
if(UNIX AND NOT APPLE AND QT_VERSION_MAJOR EQUAL 6)
    target_link_libraries(HandyWindowCore PRIVATE Qt6::GuiPrivate)
endif()
if(WIN32)
    target_link_libraries(HandyWindowCore PRIVATE dwmapi user32)
endif()

add_library(HandyWindowWidgets ${HANDY_WINDOW_LIBRARY_TYPE}
    ${PROJECT_SOURCE_DIR}/include/HandyWindow/WidgetWindowShell.h
    Widgets/WidgetWindowShell.cpp
    Widgets/WidgetWindowDelegate.cpp
    Widgets/WidgetWindowDelegate.h
)
add_library(HandyWindow::Widgets ALIAS HandyWindowWidgets)
set_target_properties(HandyWindowWidgets PROPERTIES EXPORT_NAME Widgets OUTPUT_NAME HandyWindowWidgets)
target_compile_definitions(HandyWindowWidgets PRIVATE HANDY_WINDOW_WIDGETS_LIBRARY)
if(HANDY_WINDOW_BUILD_STATIC)
    target_compile_definitions(HandyWindowWidgets PUBLIC HANDY_WINDOW_STATIC)
endif()
target_include_directories(HandyWindowWidgets
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(HandyWindowWidgets PUBLIC HandyWindowCore Qt${QT_VERSION_MAJOR}::Widgets)

if(HANDY_WINDOW_BUILD_QUICK)
    add_library(HandyWindowQuick ${HANDY_WINDOW_LIBRARY_TYPE}
        ${PROJECT_SOURCE_DIR}/include/HandyWindow/QuickWindowShell.h
        Quick/QuickWindowDelegate.cpp
        Quick/QuickWindowDelegate.h
        Quick/QuickWindowShell.cpp
    )
    add_library(HandyWindow::Quick ALIAS HandyWindowQuick)
    set_target_properties(HandyWindowQuick PROPERTIES EXPORT_NAME Quick OUTPUT_NAME HandyWindowQuick)
    target_compile_definitions(HandyWindowQuick PRIVATE HANDY_WINDOW_QUICK_LIBRARY)
    if(HANDY_WINDOW_BUILD_STATIC)
        target_compile_definitions(HandyWindowQuick PUBLIC HANDY_WINDOW_STATIC)
    endif()
    target_include_directories(HandyWindowQuick
        PUBLIC
            $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(HandyWindowQuick PUBLIC HandyWindowCore Qt${QT_VERSION_MAJOR}::Quick Qt${QT_VERSION_MAJOR}::Qml)
endif()

install(TARGETS HandyWindowCore
    EXPORT HandyWindowCoreTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(EXPORT HandyWindowCoreTargets
    FILE HandyWindowCoreTargets.cmake
    NAMESPACE HandyWindow::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandyWindow"
)

install(TARGETS HandyWindowWidgets
    EXPORT HandyWindowWidgetsTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(EXPORT HandyWindowWidgetsTargets
    FILE HandyWindowWidgetsTargets.cmake
    NAMESPACE HandyWindow::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandyWindow"
)
if(TARGET HandyWindowQuick)
    install(TARGETS HandyWindowQuick
        EXPORT HandyWindowQuickTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )
    install(EXPORT HandyWindowQuickTargets
        FILE HandyWindowQuickTargets.cmake
        NAMESPACE HandyWindow::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandyWindow"
    )
endif()
