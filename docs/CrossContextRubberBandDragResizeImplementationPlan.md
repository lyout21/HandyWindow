# 全 Context 橡皮筋拖动 / 缩放代码实现方案

> 本文档描述把“橡皮筋(Outline)拖动 / 缩放”升级为 HandyWindow 全 Context 能力的实现方案。
>
> 目标:所有 Context 都识别同一个运行时开关;Win32 / Qt fallback / Linux X11 支持移动与缩放 outline;macOS 先支持移动 outline,暂不处理 resize;Wayland 暂不支持应用层自绘 outline。

---

## 结论

建议实现,但必须保持默认关闭。

橡皮筋模式本质上会改变拖拽路径:一旦由应用自绘轮廓,就不能再进入系统 size/move loop。Windows 下这会失去 Aero Snap / Shake / Snap Assist;Linux X11 和 macOS 上也会失去窗口管理器/系统拖拽路径里的部分行为。因此它应作为明确 opt-in 的性能/远程桌面兼容功能,而不是默认交互。

一期支持范围:

| Context | 移动 outline | 缩放 outline | 说明 |
| --- | --- | --- | --- |
| `Win32WindowContext` | 支持 | 支持 | 自己接管 `WM_NCLBUTTONDOWN` 后的拖拽循环。 |
| `QtWindowContext` | 支持 | 支持 | 扩展现有 manipulator。 |
| `LinuxWindowContext` X11 | 支持 | 支持 | 复用 `QtWindowContext` 手动路径。 |
| `LinuxWindowContext` Wayland | 不支持 | 不支持 | Wayland 不允许客户端随意定位顶层窗口。 |
| `CocoaWindowContext` macOS | 支持 | 暂不支持 | 先复用标题栏移动路径;原生 resize 另案处理。 |

---

## 用户可见 API

新增公共属性键:

```cpp
namespace HandyWindow::Attribute
{
    inline constexpr auto kDragOutlineMode = "drag-outline-mode";
}
```

属性值建议支持三态:

| 值 | 含义 |
| --- | --- |
| `"off"` | 默认值。完全保持现有行为。 |
| `"system"` | 只使用系统本来提供的轮廓行为;系统不画轮廓时仍走现有实时拖拽。 |
| `"force"` | 应用要求 outline。若系统本来会画轮廓,交给系统;否则改走应用手动 outline。 |

兼容输入:

- `bool false` 等价于 `"off"`。
- `bool true` 等价于 `"force"`。
- 字符串 `"on"` 等价于 `"force"`。

推荐 public 调用:

```cpp
agent.setWindowAttribute(HandyWindow::Attribute::kDragOutlineMode, "force");
```

可选新增只读能力属性:

```cpp
inline constexpr auto kDragOutlineSupport = "drag-outline-support";
```

返回值建议:

- `"full"`:移动与缩放都支持应用层 outline。
- `"move-only"`:仅移动支持应用层 outline。
- `"system-only"`:只能交给系统,不能应用层自绘。
- `"none"`:当前 Context 不支持 outline。

该只读属性不是一期必须项,但建议加,便于 Demo 和上层 UI 展示能力。

---

## 公共状态与属性解析

新增内部枚举:

```cpp
enum class DragOutlineMode
{
    Off,
    System,
    Force,
};
```

建议位置:

- `src/Core/DragOutlineMode.h`
- `src/Core/DragOutlineMode.cpp`

职责:

- `DragOutlineMode dragOutlineModeFromVariant(const QVariant &value, bool *ok);`
- `QString dragOutlineModeToString(DragOutlineMode mode);`

`AbstractWindowContext` 持有公共状态:

```cpp
DragOutlineMode drag_outline_mode_ = DragOutlineMode::Off;
```

并在基类统一处理属性:

```cpp
QVariant AbstractWindowContext::windowAttribute(const QString &key) const
{
    if (key == QStringLiteral("drag-outline-mode")) {
        return dragOutlineModeToString(drag_outline_mode_);
    }
    return attributes_.value(key);
}

bool AbstractWindowContext::setWindowAttribute(const QString &key, const QVariant &value)
{
    if (key == QStringLiteral("drag-outline-mode")) {
        bool ok = false;
        const DragOutlineMode mode = dragOutlineModeFromVariant(value, &ok);
        if (!ok) {
            return false;
        }
        drag_outline_mode_ = mode;
        setCachedAttribute(key, dragOutlineModeToString(mode));
        return true;
    }
    return false;
}
```

同时新增 protected 查询:

```cpp
DragOutlineMode dragOutlineMode() const;
```

注意:现有平台类有些未知 key 没有回退父类,需要修正:

- `Win32WindowContext::setWindowAttribute()` 未识别 key 时返回 `AbstractWindowContext::setWindowAttribute(key, value)`。
- `CocoaWindowContext::setWindowAttribute()` 未识别 key 时返回 `QtWindowContext::setWindowAttribute(key, value)`。
- `LinuxWindowContext` 已经回退 `QtWindowContext`,继续保持。

---

## 共享组件

### 1. `OutlineOverlay`

新增文件:

- `src/Core/OutlineOverlay.h`
- `src/Core/OutlineOverlay.cpp`

Core 目标已经链接 `Qt::Gui`,所以可以使用 `QRasterWindow` / `QPainter`,不引入 `QtWidgets`。

类草案:

```cpp
class OutlineOverlay final : public QRasterWindow
{
public:
    explicit OutlineOverlay(QWindow *transient_parent = nullptr);

    void showOutline(const QRect &global_rect);
    void moveOutline(const QRect &global_rect);
    void hideOutline();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int border_width_ = 3;
    QColor border_color_;
};
```

窗口标志:

```cpp
Qt::FramelessWindowHint
| Qt::WindowStaysOnTopHint
| Qt::Tool
| Qt::WindowTransparentForInput
| Qt::WindowDoesNotAcceptFocus
| Qt::NoDropShadowWindowHint
```

实现要点:

- `setTransientParent(target_window)` 保持与目标窗口的层级关系。
- `showOutline()` / `moveOutline()` 使用 Qt 逻辑全局坐标。
- `paintEvent()` 只画内部描边,不填充中间区域。
- 如果某平台输入穿透不可靠,后续可替换为“四条细边 overlay 窗口”实现。

### 2. 几何约束 helper

现有 `WindowResizeManipulator::constrainedGeometry()` 同时会被 Qt manipulator 和 Win32 outline 使用。建议抽到 Core:

- `src/Core/WindowGeometryHelper.h`
- `src/Core/WindowGeometryHelper.cpp`

接口:

```cpp
QRect constrainedResizeGeometry(const QRect &initial_geometry,
                                Qt::Edges edges,
                                const QPoint &delta,
                                const QSize &minimum_size,
                                const QSize &maximum_size);
```

然后:

- `WindowResizeManipulator` 改为调用 helper。
- `Win32WindowContext` 自绘 resize 也调用 helper。
- 现有 `ResizeConstraintTest` 迁移到 helper,避免扩大 manipulator ABI。

### 3. 是否使用应用层 outline 的解析

不要把所有平台逻辑塞进基类。基类只存 mode;各 Context 根据平台能力解析:

```cpp
enum class DragOutlineAction
{
    Normal,        // 保持现有路径。
    UseSystem,     // 交给系统;系统会画 outline。
    UseApplication // 应用自绘 outline。
};
```

推荐每个 Context 内部提供类似方法:

```cpp
DragOutlineAction resolveMoveOutlineAction() const;
DragOutlineAction resolveResizeOutlineAction() const;
```

公共规则:

- `Off`: `Normal`。
- `System`:只有系统本来会画 outline 时才 `UseSystem`,否则 `Normal`。
- `Force`:系统本来会画 outline 时 `UseSystem`,否则如果本 Context 支持应用手动路径则 `UseApplication`,不支持则 `Normal`。

---

## QtWindowContext 实现

### Manipulator 扩展

`WindowMoveManipulator` 增加模式:

```cpp
enum class MoveMode
{
    Live,
    Outline,
};

void start(QWindow *window, const QPoint &global_pos, MoveMode mode, OutlineOverlay *overlay);
```

新增成员:

```cpp
MoveMode mode_ = MoveMode::Live;
OutlineOverlay *overlay_ = nullptr;
QPoint pending_pos_;
bool has_pending_pos_ = false;
```

行为:

- `Live`:保持现状,`update()` 直接 `setPosition()`。
- `Outline`:`start()` 显示初始窗口矩形;`update()` 只移动 overlay 并缓存 `pending_pos_`;`stop()` 提交 `setPosition(pending_pos_)`。
- 新增 `cancel()` 或 `stop(bool commit)`,用于 ESC / deactivate 不提交。

`WindowResizeManipulator` 同理增加:

```cpp
enum class ResizeMode
{
    Live,
    Outline,
};

void start(QWindow *window, Qt::Edges edges, const QPoint &global_pos, ResizeMode mode, OutlineOverlay *overlay);
```

新增成员:

```cpp
ResizeMode mode_ = ResizeMode::Live;
OutlineOverlay *overlay_ = nullptr;
QRect pending_geometry_;
bool has_pending_geometry_ = false;
```

### QtWindowContext 成员

新增:

```cpp
std::unique_ptr<OutlineOverlay> outline_overlay_;
```

私有方法:

```cpp
OutlineOverlay *ensureOutlineOverlay();
DragOutlineAction resolveQtMoveOutlineAction() const;
DragOutlineAction resolveQtResizeOutlineAction() const;
bool systemWillDrawOutline() const;
```

Windows 下 `systemWillDrawOutline()` 读取:

```cpp
SystemParametersInfoW(SPI_GETDRAGFULLWINDOWS, 0, &drag_full, 0);
return !drag_full && SystemWindowHelper::supportsSystemMoveResize();
```

非 Windows 默认返回 false。

`SystemWindowHelper` 新增:

```cpp
static bool supportsSystemMoveResize();
```

### Qt eventFilter 改动

移动启动:

1. `PendingMove` 首次 `MouseMove` 时重新 hit test。
2. 解析 action。
3. `UseSystem` / `Normal`:按现有逻辑优先 `startSystemMove()`。
4. `UseApplication`:跳过 `startSystemMove()`,直接 `move_manipulator_.start(..., MoveMode::Outline, ensureOutlineOverlay())`。

缩放启动:

1. `MouseButtonPress` 命中 resize edges。
2. 解析 action。
3. `UseSystem` / `Normal`:按现有逻辑优先 `startSystemResize()`。
4. `UseApplication`:跳过 `startSystemResize()`,直接 `resize_manipulator_.start(..., ResizeMode::Outline, ensureOutlineOverlay())`。

取消路径:

- `MouseButtonRelease`:提交。
- `WindowDeactivate` / `WindowStateChange`:取消并隐藏 overlay。
- 可选一期实现 `KeyPress Escape`:取消并隐藏 overlay。

---

## LinuxWindowContext 实现

Linux X11 复用 `QtWindowContext` 的应用层 outline。

Wayland 禁用应用层 outline:

- `allowManualMoveResize()` 当前已在 Wayland 返回 false。
- `resolveQtMoveOutlineAction()` / `resolveQtResizeOutlineAction()` 在 `allowManualMoveResize() == false` 时不能返回 `UseApplication`。
- Wayland 上仍可让 `startSystemMove()` / `startSystemResize()` 走系统/合成器路径。

如果新增 `drag-outline-support`:

- X11 返回 `"full"`。
- Wayland 返回 `"system-only"` 或 `"none"`,取决于当前 Qt 平台是否支持 `startSystemMove/Resize`。

---

## CocoaWindowContext 实现

一期只支持移动 outline。

需要改动:

- `CocoaWindowContext::setWindowAttribute()` 未识别 key 回退 `QtWindowContext::setWindowAttribute(key, value)`。
- 标题栏移动继续经过 `QtWindowContext::eventFilter`,所以可以复用 move manipulator 的 outline 模式。
- `handlesResizeEdges()` 仍返回 false,resize 不进入 Qt 手动 resize。

行为:

- `drag-outline-mode = force`:标题栏拖动可以显示 outline 并在松手后提交位置。
- resize 暂时保持原生系统行为,不显示应用层 outline。

如果新增 `drag-outline-support`,macOS 返回 `"move-only"`。

---

## Win32WindowContext 实现

Win32 是本方案的主要新增工作。它当前走原生非客户区命中测试与系统 size/move loop。应用层 outline 必须在进入系统循环前截获。

### 新增状态

建议在 `Win32WindowContext` 中新增:

```cpp
enum class NativeOutlineOperation
{
    None,
    Move,
    Resize,
};

NativeOutlineOperation outline_operation_ = NativeOutlineOperation::None;
Qt::Edges outline_edges_;
QPoint outline_initial_global_pos_;
QRect outline_initial_geometry_;
QRect outline_pending_geometry_;
bool outline_has_pending_geometry_ = false;
std::unique_ptr<OutlineOverlay> outline_overlay_;
```

辅助方法:

```cpp
bool beginNativeOutlineMove(const QPoint &native_global_pos);
bool beginNativeOutlineResize(Qt::Edges edges, const QPoint &native_global_pos);
void updateNativeOutline(const QPoint &native_global_pos);
void finishNativeOutline(bool commit);
OutlineOverlay *ensureOutlineOverlay();
DragOutlineAction resolveWin32MoveOutlineAction() const;
DragOutlineAction resolveWin32ResizeOutlineAction() const;
bool systemWillDrawOutline() const;
```

### 入口:拦截 `WM_NCLBUTTONDOWN`

在 `handleMessage()` 中处理 `WM_NCLBUTTONDOWN`:

1. 如果 `w_param == HTCAPTION`,解析 move action。
2. 如果 `w_param` 是 `HTLEFT/HTTOP/...`,解析 resize action。
3. 若 action 为 `UseApplication`,不要调用原始窗口过程,直接:
   - 保存初始 geometry。
   - `SetCapture(native_window)`。
   - 显示 `OutlineOverlay`。
   - `handled = true; return 0;`
4. 若 action 为 `UseSystem` 或 `Normal`,保持现有系统路径。

`systemWillDrawOutline()`:

```cpp
BOOL drag_full = TRUE;
SystemParametersInfoW(SPI_GETDRAGFULLWINDOWS, 0, &drag_full, 0);
return !drag_full;
```

说明:

- Win32Context 是原生 Context,系统接管能力恒定可用。
- `Force` 模式下如果系统已经会画 outline,仍交给系统,保留 Snap。
- `Force` 模式下如果系统实时拖拽,才进入应用层 outline,同时失去 Aero Snap。

### 过程:捕获鼠标移动

捕获后处理:

- `WM_MOUSEMOVE`:更新 overlay。
- `WM_LBUTTONUP`:提交并结束。
- `WM_CAPTURECHANGED`:取消。
- `WM_CANCELMODE`:取消。
- `WM_KEYDOWN` / `WM_SYSKEYDOWN` 且 `VK_ESCAPE`:取消。
- `WM_WINDOWPOSCHANGED` / `WM_DESTROY`:确保隐藏 overlay 并清状态。

由于捕获后的 `WM_MOUSEMOVE` 坐标是客户区坐标,需转换:

```cpp
POINT point{GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)};
ClientToScreen(native_window, &point);
const QPoint native_global_pos(point.x, point.y);
```

再用现有 `nativeToLogicalGlobal()` 转为 Qt 逻辑全局坐标。

### 几何计算

内部统一使用 Qt 逻辑坐标:

- 初始 geometry: `window()->geometry()`。
- 鼠标位置: `nativeToLogicalGlobal(native_global_pos)`。
- move target: `initial_geometry_.translated(delta)`。
- resize target: `constrainedResizeGeometry(initial_geometry_, outline_edges_, delta, window()->minimumSize(), window()->maximumSize())`。

提交时一期使用:

```cpp
window()->setGeometry(outline_pending_geometry_);
```

若 Win32 后续验证发现 DPI 舍入或 native frame 偏差明显,再改为 `SetWindowPos()` native 坐标提交。

### resize edge 映射

新增 helper:

```cpp
Qt::Edges hitTestToEdges(WPARAM hit_test);
```

映射:

- `HTLEFT` -> `Qt::LeftEdge`
- `HTRIGHT` -> `Qt::RightEdge`
- `HTTOP` -> `Qt::TopEdge`
- `HTBOTTOM` -> `Qt::BottomEdge`
- `HTTOPLEFT` -> `Qt::TopEdge | Qt::LeftEdge`
- `HTTOPRIGHT` -> `Qt::TopEdge | Qt::RightEdge`
- `HTBOTTOMLEFT` -> `Qt::BottomEdge | Qt::LeftEdge`
- `HTBOTTOMRIGHT` -> `Qt::BottomEdge | Qt::RightEdge`

### 光标与状态

- Win32 系统本来会设置 resize 光标;应用层接管后也需要保持当前光标。
- 可在 begin 时根据 edge 调用 `SetCursor()`。
- outline session 活动期间不要继续处理系统按钮 hover 转发。
- 最大化 / 全屏状态下不进入 resize outline。

---

## CMake 改动

`src/CMakeLists.txt` 新增 core 源:

```cmake
Core/DragOutlineMode.cpp
Core/DragOutlineMode.h
Core/OutlineOverlay.cpp
Core/OutlineOverlay.h
Core/WindowGeometryHelper.cpp
Core/WindowGeometryHelper.h
```

如果先不抽 geometry helper,至少需要把 `OutlineOverlay` 和 `DragOutlineMode` 加入 `HANDY_WINDOW_CORE_SOURCES`。

---

## 测试计划

### 单元测试

新增:

- `DragOutlineModeTest`
  - `false` -> `Off`
  - `true` -> `Force`
  - `"off"` -> `Off`
  - `"system"` -> `System`
  - `"force"` / `"on"` -> `Force`
  - 非法字符串返回 false

调整:

- `ResizeConstraintTest` 改测 `constrainedResizeGeometry()`。
- `WindowMoveManipulatorTest` 增加 outline 模式生命周期测试。
- `WindowResizeManipulatorTest` 可新增 outline 模式生命周期测试。

### 手工 / 集成测试

Qt fallback:

1. `drag-outline-mode = force`。
2. 拖动标题栏时真实窗口不动,outline 跟随,松手后窗口跳到最终位置。
3. 拖动边缘 resize 时真实窗口不变,outline 受 min/max 约束,松手提交。
4. ESC / 失焦取消时不提交。

Win32:

1. Windows “拖动时显示窗口内容”关闭 + `force`:应交给系统,系统画 outline,保留 Aero Snap。
2. Windows “拖动时显示窗口内容”开启 + `force`:应用自绘 outline,松手提交,确认无 Aero Snap。
3. `system`:只在系统设置关闭时出现系统 outline;系统设置开启时保持实时拖拽。
4. resize 八方向都验证 min/max。
5. 高 DPI 125% / 150%、双屏跨屏、RDP 下验证 overlay 与最终 geometry 对齐。

Linux:

1. X11 + `force`:move/resize outline 生效。
2. Wayland + `force`:不进入应用层 outline,不崩溃,保持系统可用路径。

macOS:

1. `force`:标题栏移动 outline 生效。
2. resize 保持原生行为,不出现应用层 outline。

回归:

1. 默认 `off` 时所有 Context 行为与现状一致。
2. `Win11SnapLayoutBridge` 的最大化按钮悬停 Snap Layout 不受影响。
3. `Win32WindowContext` 原生系统菜单、系统按钮 hover、双击最大化不受影响。

---

## 分阶段落地

### Phase 1: 公共属性与共享组件

- 新增 `DragOutlineMode`。
- `AbstractWindowContext` 统一处理 `drag-outline-mode`。
- 修复 Win32 / Cocoa 未识别属性不回退父类的问题。
- 新增 `OutlineOverlay`。
- 抽出 `WindowGeometryHelper`。

验收:

- 所有 agent 都能 `setWindowAttribute("drag-outline-mode", ...)` 成功。
- 默认 `off` 行为无变化。

### Phase 2: Qt / Linux X11 / macOS move

- 扩展 move/resize manipulator 的 `Live` / `Outline` 模式。
- `QtWindowContext` 接入 action 解析。
- Linux Wayland 禁用应用层 outline。
- Cocoa 只让 move outline 生效,resize 保持原生。

验收:

- Qt fallback 与 Linux X11 move/resize outline 生效。
- macOS move outline 生效。
- Wayland 不崩溃、不承诺应用层 outline。

### Phase 3: Win32 native outline session

- `WM_NCLBUTTONDOWN` 截获 move/resize。
- 捕获鼠标并处理 update / commit / cancel。
- 提交 geometry。
- 补齐 DPI / min-max / ESC / capture lost。

验收:

- Win32 `force` 在系统实时拖拽时应用层 outline 生效。
- Win32 `force` 在系统本来画 outline 时交给系统。
- 默认 `off` 不影响 Aero Snap / Snap Layout。

### Phase 4: 打磨与文档

- Demo 增加开关。
- 文档说明模式语义与平台支持表。
- 补手工测试记录。

---

## 不做项

一期不做:

- Wayland 应用层自绘 outline。
- macOS resize outline。
- 应用层模拟 Aero Snap / Linux WM snap / macOS tile。
- 复杂主题配置,例如自定义 outline 颜色、宽度、动画。

后续可选:

- `drag-outline-color`
- `drag-outline-width`
- `drag-outline-support`
- Win32 应用层 Snap 预览与贴边提交

