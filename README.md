# HandyWindow

[![Qt](https://img.shields.io/badge/Qt-5.14%20%7C%205.15%20%7C%206.x-41cd52?logo=qt&logoColor=white)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/17)
[![Platforms](https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20macOS-blue)](#平台兼容性)

> 面向 Qt Widgets 与 Qt Quick 的轻量级无边框窗口代理库:保留原生窗口体验(阴影、缩放、Snap Layout、系统菜单、DWM 材质),同时允许业务把任意控件或 QML Item 注册为自定义标题栏。库只提供"窗口平台能力",不规定标题栏外观与按钮行为。

---

## 目录

- [核心特性](#核心特性)
- [平台兼容性](#平台兼容性)
- [项目结构](#项目结构)
- [构建](#构建)
- [集成](#集成)
- [窗口属性](#窗口属性)
- [构建选项](#构建选项)
- [架构概览](#架构概览)
- [致谢](#致谢)
- [许可证](#许可证)

---

## 核心特性

- **跨 Qt 版本支持** — 同一份代码可在 Qt 5.14、Qt 5.15 与 Qt 6.x 上构建。
- **同时面向 Widgets 与 Quick** — 提供 `WidgetWindowShell` 与 `QuickWindowShell` 两套 API,共享底层 Context。
- **Shell 模式,零侵入** — 无需继承新的基类,在已有 `QMainWindow` / `QQuickWindow` 上 `attachTo()` 即可接管。
- **原生体验保留** — Windows 上保留系统阴影、原生缩放、双击最大化、自动隐藏任务栏触发边缘、DPI 感知系统菜单。
- **Windows 11 Snap Layout** — Win32 Context 原生支持;Qt Context 在 build 22000+ 自动安装轻量 Snap Layout bridge。
- **自定义命中测试** — `setCaptionArea()` / `setCaptionButton()` / `setCaptionInteractive()` 三件套,精确控制可拖动、可点击区域。
- **系统按钮原生语义** — 把自绘按钮映射为 `Icon` / `Minimize` / `Maximize` / `Close` / `Help`,获得原生 hover 反馈。
- **DWM 视觉材质** — 可选启用 Mica / Mica Alt / Acrylic / DWM Blur(Windows 11)。
- **系统菜单与窗口操作** — `showSystemMenu()` / `centerOnScreen()` / `activateWindow()` 跨平台一致调用。
- **系统主题检测** — `StyleMonitor` 提供 Light / Dark / HighContrast 主题与系统强调色查询。
- **可裁剪** — 支持静态/动态库、可关闭 Quick 模块、可关闭 Win32 原生 Context 强制走 Qt fallback。

## 平台兼容性

| 平台 | 实现 | 能力概览 |
| --- | --- | --- |
| **Windows 10 / 11** | Win32 原生 Context | 原生命中、DPI 系统菜单、Snap Layout、最大化/全屏边缘补偿、DWM 材质(构建选项开启) |
| **Windows 11**(Qt Context) | Qt Context + Snap Layout Bridge | build 22000+ 自动安装轻量 bridge,最大化按钮返回 `HTMAXBUTTON`,支持 native handle 重建 |
| **Windows 10**(Qt Context) | 纯 Qt fallback | 不安装 Snap Layout bridge,其余行为与 Qt Context 一致 |
| **Linux / X11** | Qt Context | 通过 `_GTK_SHOW_WINDOW_MENU` 请求原生系统菜单; move/resize 失败回退到手动模拟 |
| **Linux / Wayland** | Qt Context | Qt 6.5+ 通过 `xdg_toplevel.show_window_menu` 请求原生菜单(需最近输入 serial); move/resize 依赖 compositor |
| **macOS** | Cocoa + Qt Context | full-size content view、原生红黄绿按钮显隐与重定位、基础透明背景 |
| **Qt Quick** | 与 Widgets 共用底层 Context | Qt 5.14 / 5.15 / 6 可选构建,渲染后端差异需按发布清单验证 |

> Qt 5.14 路径不会引用 Qt 5.15 才出现的系统移动/缩放 API。Quick 模块默认关闭,因此未安装 Qt Quick 的环境仍可单独构建 Core 与 Widgets。

## 项目结构

```text
HandyWindow/
├── CMakeLists.txt
├── cmake/                      # CMake package 配置模板
├── include/HandyWindow/        # 公开头文件
│   ├── WidgetWindowShell.h  # Widgets 代理
│   ├── QuickWindowShell.h      # Quick 代理
│   ├── StyleMonitor.h            # 系统主题/强调色
│   └── HandyWindowGlobal.h     # 导出宏与属性键名常量
├── src/
│   ├── Core/                   # 抽象 Context、命中测试、StyleMonitor、工厂
│   ├── Widgets/                # Widgets Shell 与 Item Delegate
│   ├── Quick/                  # Quick Shell 与 Item Delegate
│   └── Platform/
│       ├── Windows/            # Win32 Context、SnapLayout bridge、SystemMenu
│       ├── Qt/                 # 跨平台 Qt fallback Context
│       ├── MacOS/              # Cocoa Context (Objective-C++)
│       └── Linux/              # Linux Qt Context
└── examples/
    ├── WidgetsDemo/            # QMainWindow + 自定义标题栏示例
    └── QuickDemo/              # QML ApplicationWindow + WindowShell 示例
```

## 构建

### 依赖

- **CMake** ≥ 3.16
- **C++17** 编译器(MSVC / MinGW / GCC / Clang)
- **Qt** 5.14 / 5.15 / 6.x,需要 `Core`、`Gui`、`Widgets`(构建 Quick 时还需 `Quick`、`Qml`)
- Windows 平台需链接 `dwmapi` 和 `user32`(由构建脚本自动处理)

### 命令

```sh
cmake -S . -B build -DHANDY_WINDOW_BUILD_EXAMPLES=ON -DHANDY_WINDOW_BUILD_QUICK=ON
cmake --build build --parallel
cmake --install build --prefix install
```

## 集成

安装后通过 `find_package` 引入:

```cmake
find_package(HandyWindow COMPONENTS Widgets REQUIRED)
target_link_libraries(app PRIVATE HandyWindow::Widgets)
```

也可作为子项目使用 `add_subdirectory(third_party/HandyWindow)`。

提供的 imported target:

| Target | 说明 |
| --- | --- |
| `HandyWindow::Core` | 平台 Context、命中测试、`StyleMonitor` |
| `HandyWindow::Widgets` | `WidgetWindowShell`(依赖 `Core`) |
| `HandyWindow::Quick` | `QuickWindowShell`(依赖 `Core`,需启用 `HANDY_WINDOW_BUILD_QUICK`) |

## 窗口属性

通过 `windowAttribute()` 与 `setWindowAttribute()` 读写,未知键、只读写入、无效类型或系统不支持时返回 `false` / 无效 `QVariant`。键名常量定义在 `HandyWindow::WindowAttribute` 命名空间内。

| 属性键 | 类型 | 平台 | 说明 |
| --- | --- | --- | --- |
| `border-thickness` | `int`(只读) | All | 系统边框厚度(逻辑像素) |
| `caption-height` | `int`(只读) | All | 系统推荐标题栏高度 |
| `dark-mode` | `bool` | Windows | 启用沉浸式深色窗口框架(Windows 10 1809+) |
| `mica` | `bool` | Windows 11 | 启用 Mica 背景材质 |
| `mica-alt` | `bool` | Windows 11 22H2+ | 启用 Mica Alt (tabbed) 背景 |
| `acrylic-material` | `bool` | Windows 11 | 启用 Acrylic 背景材质 |
| `dwm-blur` | `bool` | Windows | 启用/关闭 DWM Accent blur |
| `blur-effect` | `bool` / `QString` | macOS | 控制 NSVisualEffectView (`"dark"` / `"light"` / `"none"`) |
| `extra-margins` | `QMargins` | Windows | 调整 DWM 扩展非客户区(高级用法) |
| `no-caption-buttons` | `bool` | macOS | 是否隐藏原生红黄绿按钮 |
| `caption-button-offset` | `QPoint` | macOS | 移动原生按钮位置 |
| `window-system` | `QString`(只读) | All | 返回当前激活的 Context 名称 |
| `manual-position-fallback` | `bool` | Linux/X11 | 当 `startSystemMove/Resize` 失败时是否回退到手动模拟 |

> 互斥关系:`mica` / `mica-alt` / `acrylic-material` / `dwm-blur` 同一时间只能启用其中一种,建议先关闭其他效果再启用目标效果。

## 构建选项

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `HANDY_WINDOW_BUILD_STATIC` | `OFF` | 构建静态库 |
| `HANDY_WINDOW_BUILD_EXAMPLES` | `ON` | 构建 Widgets / Quick 示例 |
| `HANDY_WINDOW_BUILD_QUICK` | `OFF` | 构建 `HandyWindow::Quick` |
| `HANDY_WINDOW_ENABLE_WIN32_CONTEXT` | `ON` | Windows 启用原生 Win32 Context;关闭后强制使用 Qt Context |
| `HANDY_WINDOW_ENABLE_QT_FALLBACK_CONTEXT` | `ON` | 启用 Qt fallback Context |
| `HANDY_WINDOW_ENABLE_WINDOWS_EFFECTS` | `OFF` | 启用 Windows DWM 视觉材质(Mica / Acrylic / Blur) |

## 架构概览

```text
QWidget / QMainWindow              QQuickWindow / QQuickItem
        │                                    │
        ▼                                    ▼
WidgetWindowShell                 QuickWindowShell
        │                                    │
        └────────────────┬───────────────────┘
                         ▼
                WindowContext
        公共状态、命中测试、QWindow 生命周期管理
                         │
        ┌────────────────┼────────────────┐
        ▼                ▼                ▼
 Win32WindowContext   QtWindowContext   CocoaWindowContext
        │                                    │
        └─── WidgetWindowDelegate / QuickWindowDelegate ───┘
              负责 QWidget / QQuickItem 几何与可见性映射
```

**命中测试优先级:**

1. 是否落在窗口缩放边/角(可缩放窗口优先)
2. 是否落在已注册的系统按钮上
3. 是否落在 `setCaptionInteractive(true)` 的控件 / Item 上
4. 是否落在可见的标题栏内(剩余区域 = 拖动区)
5. 其余 → 普通客户区

## 致谢

`HandyWindow` 的设计参考了 [stdware/qwindowkit](https://github.com/stdware/qwindowkit) 与 [wangwenx190/framelesshelper](https://github.com/wangwenx190/framelesshelper) 的窗口代理思路,并在此基础上做了精简与 API 调整。感谢上述项目作者的开源贡献。

## 许可证

本项目以 MIT License 发布。
