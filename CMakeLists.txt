cmake_minimum_required(VERSION 3.16)

project(HandyWindow VERSION 0.1.0 LANGUAGES CXX)

if(WIN32)
    if(MINGW)
        get_filename_component(HANDY_WINDOW_COMPILER_DIRECTORY "${CMAKE_CXX_COMPILER}" DIRECTORY)
        set(CMAKE_RC_COMPILER "${HANDY_WINDOW_COMPILER_DIRECTORY}/windres.exe" CACHE FILEPATH "Resource compiler" FORCE)
    endif()
    enable_language(RC)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(HANDY_WINDOW_BUILD_STATIC "Build static libraries" OFF)
option(HANDY_WINDOW_BUILD_EXAMPLES "Build examples" ON)
option(HANDY_WINDOW_BUILD_TESTS "Build tests" OFF)
option(HANDY_WINDOW_BUILD_QUICK "Build Qt Quick shell" OFF)
option(HANDY_WINDOW_ENABLE_WIN32_CONTEXT "Enable Win32 native context" ON)
option(HANDY_WINDOW_ENABLE_QT_FALLBACK_CONTEXT "Enable Qt fallback context" ON)
option(HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS "Enable Windows DWM effects" OFF)
option(HANDY_WINDOW_FORCE_MANUAL_MOVE_RESIZE "Force manual (Qt) window move/resize instead of QWindow::startSystemMove/Resize" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 CONFIG REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt${QT_VERSION_MAJOR} CONFIG REQUIRED COMPONENTS Core Gui Widgets)

if(HANDY_WINDOW_BUILD_QUICK)
    find_package(Qt${QT_VERSION_MAJOR} CONFIG REQUIRED COMPONENTS Quick Qml)
endif()

if(HANDY_WINDOW_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} CONFIG REQUIRED COMPONENTS Test)
elseif(HANDY_WINDOW_BUILD_TESTS)
    message(WARNING "HANDY_WINDOW_BUILD_TESTS is ON, but tests/CMakeLists.txt is missing; skipping tests")
endif()

set(HANDY_WINDOW_LIBRARY_TYPE SHARED)
if(HANDY_WINDOW_BUILD_STATIC)
    set(HANDY_WINDOW_LIBRARY_TYPE STATIC)
endif()

add_subdirectory(src)

if(HANDY_WINDOW_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(HANDY_WINDOW_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/HandyWindowConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/HandyWindowConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/HandyWindowConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandyWindow"
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/HandyWindowConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/HandyWindowConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandyWindow"
)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
