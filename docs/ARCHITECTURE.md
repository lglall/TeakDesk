# ARCHITECTURE — 架构设计

## 1. 原则

- **C++ 管系统与状态，QML 管表现**：窗口、托盘、设置、主题解析、语言解析、平台材质、开机自启全部在 C++；QML 只做布局、绑定和设计令牌映射。
- **单线程事件驱动**：全部逻辑在主线程，无后台线程、无轮询定时器、默认无窗口动画；可选特效层仅在特效开启且窗口活动时运行。
- **窗口按需创建**：设置窗口首次打开才创建、关闭即销毁；主窗口常驻单实例、关闭仅隐藏。
- **平台隔离**：所有原生 API 调用收敛在 `src/platform/<os>/`，上层只依赖 `MaterialBackend` 抽象。
- **可测性**：主题解析、语言解析、材质降级选择写成无副作用纯函数，便于单测与 CI 覆盖。

## 2. 分层与目录

```
┌─────────────────────────────────────────────────────┐
│ ui/ (QML)  MainWindow · SettingsWindow · Theme 单例 │
│            components/ TitleBar · SegmentedControl  │
├─────────────────────────────────────────────────────┤
│ app/ (C++) AppController · TrayController           │
│            WindowManager · SingleInstanceGuard      │
├─────────────────────────────────────────────────────┤
│ core/ (C++) AppSettings · ThemeManager              │
│             LanguageManager · MaterialBackend(抽象) │
├─────────────────────────────────────────────────────┤
│ platform/  win/ · mac/（ObjC++）· linux/（降级）     │
└─────────────────────────────────────────────────────┘
```

| 路径 | 类型 | 职责 |
|---|---|---|
| `src/main.cpp` | C++ | 设置应用名/版本、`setQuitOnLastWindowClosed(false)`、`QQuickStyle::setStyle("Basic")`、单实例判定、装配并启动 `AppController` |
| `src/app/AppController` | C++ | 持有引擎与各服务，按启动顺序初始化并连接跨模块信号 |
| `src/app/SingleInstanceGuard` | C++ | `QLocalServer` / `QLocalSocket` 单实例；已有实例收到激活消息后发出 `activated()` |
| `src/app/TrayController` | C++ | `QSystemTrayIcon` + `QMenu`；信号 `settingsRequested()`、`toggleMainRequested()`、`quitRequested()`；`retranslate()` 刷新菜单文案 |
| `src/app/WindowManager` | C++ | 创建/显示/隐藏/置前主窗口；按需创建并在关闭后销毁设置窗口；维护 `mainVisible` 状态通知托盘；材质切换两阶段过渡（`applyMaterial` / `applyTheme` + 单次 60 ms 定时器） |
| `src/core/AppSettings` | C++ | `QSettings`（IniFormat）读写六项设置（颜色模式、材质、特效、背景图片路径、语言、开机启动）；Q_PROPERTY + Changed 信号；非法值回退默认 |
| `src/core/ThemeManager` | C++ | 模式 → 有效明暗（`light` / `dark`）；暴露 Q_PROPERTY；纯函数 `resolveTheme(mode)` |
| `src/core/LanguageManager` | C++ | 安装/卸载 `QTranslator`，调用 `QQmlEngine::retranslate()`，发出 `languageChanged()`；纯函数 `resolveLanguage(mode, uiLanguages)` |
| `src/core/MaterialBackend` | C++ | 抽象接口 `applyToWindow(QWindow*, theme, EffectiveMaterial)` / `detachWindow()` / `capabilities()`；工厂 `instantiate()`；纯函数 `resolveMaterial(requested, capabilities)`；`setRequestedMaterial` 更新有效材质并通知 QML |
| `src/core/AutoStart` | C++ | 开机自启静态接口 `setEnabled(bool)` / `isEnabled()`，各平台在 `src/platform/<os>/` 提供实现 |
| `src/core/AutoStartManager` | C++ | 监听 `AppSettings::autoStartChanged` 并写入/移除系统自启项（启动时也按配置同步一次），失败记 `teakdesk.core` 警告 |
| `src/core/Logging` | C++ | 日志分类：`teakdesk.app` / `teakdesk.core` / `teakdesk.platform` |
| `src/platform/win/` | C++ | `WinMaterialBackend`：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_ACRYLICBLURBEHIND`）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`，即 Acrylic）；`WinAutoStart`：写/删 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 的 `TeakDesk` 值 |
| `src/platform/mac/` | ObjC++ | `MacMaterialBackend`：`NSVisualEffectView`（behindWindow）；`MacAutoStart`：写/删 `~/Library/LaunchAgents/com.teakdesk.TeakDesk.plist` |
| `src/platform/linux/` | C++ | `LinuxMaterialBackend`：降级实现（半透明着色，无原生模糊）；`LinuxAutoStart`：写/删 `~/.config/autostart/teakdesk.desktop` |
| `src/ui/*.qml` | QML | 两个窗口、`Theme.qml` 令牌单例、通用组件 |
| `tests/` | C++ | Qt Test 单测（见 `docs/TESTING.md`） |

C++ 类型通过 `QML_ELEMENT` / `QML_SINGLETON` 注册进 QML 模块 `TeakDesk`（`qt_add_qml_module`），QML 直接使用 `AppSettings`、`ThemeManager`、`MaterialBackend`、`LanguageManager`、`WindowManager` 等单例。带静态 `create()` 的单例类**不可默认构造**（见 `AGENTS.md` 已知陷阱），确保 QML 拿到的是 C++ 持有的同一实例。

## 3. 设置键与取值

存储：`QSettings(QStandardPaths::AppConfigLocation + "/settings.ini", QSettings::IniFormat)`。

| 键 | 取值 | 默认 | 说明 |
|---|---|---|---|
| `appearance/themeMode` | `light` / `dark` | `light` | 颜色模式（历史值 `system` 视为未知，回退 `light`） |
| `appearance/material` | `solid` / `acrylic` | `solid` | 材质（历史值 `transparent` / `frosted` / `liquidGlass` 视为未知，回退 `solid`） |
| `appearance/effect` | `none` / `aurora` / `shimmer` / `starlight` | `none` | 可选视觉特效（未知值回退 `none`） |
| `appearance/backgroundImage` | 本地绝对路径（字符串，空 = 无图片） | `""` | 主窗口背景图片；文本形式 `file://` URL 写入时转为本地路径 |
| `i18n/language` | `system` / `zh_CN` / `en` | `system` | 界面语言 |
| `startup/autoStart` | `true` / `false` | `false` | 开机启动（节名不用 `general`：QSettings INI 保留 `General` 节存无分组键） |

已移除：`appearance/backgroundOpacity`（主窗口透明度设置取消；旧配置中该键被忽略）。

规则：

- 读取到未知/非法值一律回退为默认值，不回写文件（以内存默认值生效）。
- 写入即同步落盘（文件极小，无需防抖定时器）。
- 键名与取值是跨模块契约，见 `AGENTS.md` 红线 7。

## 4. 启动流程

```
main()
 ├─ QApplication（applicationName/organizationName = "TeakDesk"）
 ├─ setQuitOnLastWindowClosed(false)
 ├─ QQuickStyle::setStyle("Basic")
 ├─ SingleInstanceGuard: 已有实例 → 发送 "activate" → return 0
 ├─ QQmlEngine 创建
 └─ AppController:
      ├─ AppSettings（读取六项设置）
      ├─ ThemeManager（解析有效明暗 light / dark）
      ├─ MaterialBackend::instantiate()（按平台创建后端并探测能力）
      ├─ LanguageManager（按设置安装 QTranslator，绑定 QML 引擎）
      ├─ AutoStartManager（按配置同步系统自启项）
      ├─ TrayController（托盘 + 菜单，连接信号）
      ├─ WindowManager：setRequestedMaterial → loadFromModule("TeakDesk", "MainWindow") → applyMaterial
      └─ start()：showMain()
```

启动时**不创建**设置窗口。

## 5. 关键时序

### 5.1 托盘双击 → 设置窗口

```
QSystemTrayIcon::activated(DoubleClick)
  └─ TrayController::settingsRequested()
       └─ WindowManager::openSettings()
            ├─ 已存在？ → show() + raise() + requestActivate()
            └─ 不存在？ → 动态加载 SettingsWindow → applyToWindow(当前有效材质/主题) → show() + requestActivate()
```

设置窗口打开后默认显示"常规"分类；左侧导航切换"常规/外观"只改变 QML `currentSection`，无动画、不重建窗口；左侧导航项与右侧页面均为 QML 组件（`SidebarItem`、`GeneralSettingsPage`、`AppearanceSettingsPage`）。

设置窗口关闭（关闭按钮 / Esc / Alt+F4）：

```
SettingsWindow onClosing → 事件接受 → WindowManager::settingsClosed(window)
  ├─ MaterialBackend::detachWindow(window)（macOS 移除 NSVisualEffectView）
  ├─ window->deleteLater()，指针置空
  └─ destroyed 后：engine->trimComponentCache(); engine->collectGarbage()（释放 QML 缓存）
```

### 5.2 托盘显示/隐藏主窗口

```
右键菜单（文案由 WindowManager.mainVisible 驱动）
  └─ toggleMainRequested()
       ├─ mainVisible == true  → WindowManager::hideMain() → 停止动画、窗口隐藏、不渲染
       └─ mainVisible == false → WindowManager::showMain() → show() + raise() + requestActivate()
```

### 5.3 主题切换

```
AppSettings.themeModeChanged（light / dark）
  └─ ThemeManager 重新解析 effectiveTheme
       ├─ effectiveThemeChanged（变化时）
       ├─ QML：Theme 令牌绑定自动重算 → 界面刷新（含 EffectLayer 特效颜色）
       └─ WindowManager::applyTheme() → 更新 Win11/macOS 明暗外观与亚克力（使用当前有效材质；若有未完成的材质定时过渡则先提交）
```

### 5.4 材质切换（两阶段防闪）

```
AppSettings.materialChanged
  └─ WindowManager::applyMaterial()
       ├─ target = MaterialBackend::resolveMaterial(requested, capabilities())
       ├─ target == current（含纯色↔降级等无原生切换）：即时 applyToWindow(target)
       ├─ 纯色 → 亚克力（启用原生）：先 applyToWindow(target)（QML 仍不透明覆盖）→ 60 ms 定时 → setRequestedMaterial(requested) 切 QML alpha + applyToWindow(target)
       └─ 亚克力 → 纯色（关闭原生）：先 setRequestedMaterial(requested)（QML 立即不透明覆盖）→ 60 ms 定时 → applyToWindow(target) 关原生
```

- `MaterialBackend::applyToWindow(window, theme, material)` 显式传入目标材质，不依赖成员 `effectiveMaterial()`；QML 着色过渡仍由 `MaterialBackend::effectiveMaterial` 驱动 `GlassSurface`。
- 过渡定时器为单次 `QTimer`（非轮询）；新请求到来时停止旧定时器并按当前实际状态重新计算；`applyTheme` / 打开设置窗口等路径与定时器状态兼容。
- 目的：避免 QML 着色层 alpha 变化与 Win10 `SetWindowCompositionAttribute` / Win11 DWM backdrop 切换之间的空窗帧造成界面闪烁。

### 5.5 特效

```
AppSettings.effectChanged
  └─ QML MainWindow / SettingsWindow 中的 EffectLayer { effect: AppSettings.effect }
       └─ Loader.active = effect !== "none"（none 时不实例化）
            ├─ animating = effect !== "none" && Window.window.visible && 非 Minimized/Hidden && Window.window.active
            └─ aurora / shimmer / starlight 组件内动画 running 绑定 animating
```

- 特效纯粹由 QML 表现层实现（不需要 C++ 后端）；设置键由 `AppSettings` 持久化与合法值校验。
- 主窗口与设置窗口共用同一特效选择；任一时刻只有活动窗口播放动画，另一窗口暂停在静态帧，隐藏/最小化/失焦同样暂停。

### 5.6 背景图片

```
AppSettings.backgroundImage（本地路径）/ backgroundImageUrl（file URL，只读派生）
  └─ MainWindow.qml → GlassSurface { backgroundImage }
       ├─ Image（PreserveAspectCrop，sourceSize 限制为窗口尺寸以控制解码内存）
       └─ 着色层 alpha = 有图片时 fillAlpha × Theme.alphaImageTint，否则 fillAlpha
```

- 背景图片只作用于主窗口；设置窗口的 `GlassSurface` 保持无图片。
- 背景图片通过 `WindowManager::chooseBackgroundImage()`（C++ `QFileDialog`，筛选 png/jpg/jpeg/webp/bmp，标题/过滤器走 `tr()`）选择；"清除"置空路径。不使用 `QtQuick.Dialogs`，避免部署膨胀。

### 5.7 开机启动

```
AppSettings.autoStartChanged（或 AutoStartManager 构造时同步一次）
  └─ AutoStartManager::apply()
       └─ AutoStart::setEnabled(enabled)（平台实现）
            ├─ Windows: QSettings(HKCU\Software\Microsoft\Windows\CurrentVersion\Run) 写/删 "TeakDesk" = "\"<exe>\""
            ├─ macOS:   ~/Library/LaunchAgents/com.teakdesk.TeakDesk.plist（RunAtLoad=true，ProgramArguments=[exe]）
            └─ Linux:   ~/.config/autostart/teakdesk.desktop（Exec="<exe>"）
```

### 5.8 语言切换

```
AppSettings.languageChanged（来自设置窗口）
  └─ LanguageManager::applyLanguage()
       ├─ 移除旧 QTranslator；zh_CN → 安装新 translator；en → 不加载（源语言英文）
       ├─ engine->retranslate()          # 全部 QML qsTr() 绑定即时刷新
       └─ languageChanged() → TrayController::retranslate()  # 菜单/菜单项 setText(tr(...))
```

### 5.9 单实例激活

```
第二进程 → 连接本地服务 "TeakDesk-<用户名>" → 写入 "activate\n" → 退出
第一进程 QLocalServer::newConnection → 读取到 activate → WindowManager::showMain()
```

Windows 本地管道按会话隔离；macOS/Linux 在服务名中附带用户名避免多用户冲突。

## 6. 窗口生命周期规则

| 窗口 | 创建时机 | 关闭行为 | 备注 |
|---|---|---|---|
| 主窗口 | 启动时 1 次 | 隐藏（不销毁），进程继续驻留托盘 | 应用退出时随应用销毁 |
| 设置窗口 | 首次打开时动态创建 | 销毁（`deleteLater`），释放 QML 对象与纹理，随后裁剪 QML 组件缓存并触发 GC | 设置状态在 C++，不随窗口销毁丢失 |

窗口 QML 根节点约定：`flags: Qt.Window | Qt.FramelessWindowHint`，窗口 `color` 为透明，填充与材质由 `GlassSurface` 负责；拖动/缩放优先 `startSystemMove()` / `startSystemResize()`，返回失败时才使用手动兜底。

## 7. 材质能力与降级

`MaterialCapabilities { bool nativeBlur; bool compositing; bool win11Backdrop; }` 由平台实现探测，`resolveMaterial(requested, capabilities)` 输出 `EffectiveMaterial`：

| 请求材质 | Win10 | Win11 22H2+ | macOS | Linux(有合成器) | Linux(无合成器) |
|---|---|---|---|---|---|
| `solid` | Solid | Solid | Solid | Solid | Solid |
| `acrylic` | Acrylic（原生亚克力） | Acrylic（DWM backdrop） | Acrylic（NSVisualEffectView） | AcrylicDegraded（α0.88，无模糊） | Solid |

- 透明、毛玻璃、液态玻璃（`transparent` / `frosted` / `liquidGlass`）已在 Sprint 6 移除；历史配置值按未知值处理，回退 `solid`。
- 用户选择（`AppSettings.material`）永不因降级被改写；降级只影响 `EffectiveMaterial` 与设置页提示文案。
- 原生层（`MaterialBackend::applyToWindow(window, theme, material)`）只按传入的目标材质启用/关闭系统亚克力背景（Win10 `ACCENT_ENABLE_ACRYLICBLURBEHIND`；Win11 `DWMWA_SYSTEMBACKDROP_TYPE`；macOS `NSVisualEffectView`），窗口着色与背景图片统一由 QML `GlassSurface` 完成。
- Linux 端合成器判定以平台插件为准：`offscreen` / `minimal` 视为无合成器（退化 `solid`），其余视为有合成器（`AcrylicDegraded`，无背景模糊）。

## 8. 语言解析规则

`resolveLanguage(mode, uiLanguages)`：

- `mode == zh_CN` → `zh_CN`；`mode == en` → `en`。
- `mode == system`：取 `QLocale::system().uiLanguages()`，若存在以 `zh` 开头的语言（如 `zh-CN`、`zh-Hans-CN`、`zh-TW`）→ `zh_CN`，否则 → `en`。
- 译文加载：`QTranslator::load(QLocale("zh_CN"), "teakdesk", "_", ":/i18n")`（资源由 `qt_add_translations` 嵌入）。
- 源语言为英文，`en` 无需 `.qm`。

## 9. 渲染与线程模型

- 全部业务逻辑在主线程；不引入后台线程（MVP 没有耗时任务）。
- Qt Quick 使用默认渲染循环与各平台默认 RHI 后端（Windows D3D11 / macOS Metal / Linux OpenGL），不主动覆盖。
- 隐藏的窗口不渲染；应用默认不使用任何 QML 动画（无持续绘制），仅 `EffectLayer.qml` 在特效开启且窗口可见、活动时使用动画，非活动/隐藏立即暂停。
- 禁止阻塞 GUI 线程：设置写入为极小 ini 同步写，可接受；不做任何同步网络/文件大 IO。背景图片以 `sourceSize` 限制在窗口尺寸级别解码，避免大图常驻内存。

## 10. 日志与错误处理

- 日志分类：`teakdesk.app`、`teakdesk.core`、`teakdesk.platform`（`QLoggingCategory`）；仅输出到调试输出，MVP 不写日志文件。
- 可预期失败（设置值非法、配置文件缺失、平台能力缺失、单实例连接失败）一律静默走默认/降级路径，不弹错误对话框。
- 不做全局异常捕获；C++ 不以异常做控制流。

## 11. 模块边界约定

- QML 可直接读写：`AppSettings`（`themeMode`、`material`、`effect`、`backgroundImage`、`backgroundImageUrl`（只读）、`language`、`autoStart` 属性）、`ThemeManager.effectiveTheme`、`MaterialBackend.effectiveMaterial` / `MaterialBackend.degraded`、`LanguageManager.effectiveLanguage`、`WindowManager` 的方法（`openSettings`、`hideMain`、`showMain`、`toggleMain`、`minimizeMain`、`settingsClosed`、`chooseBackgroundImage`）、`Theme` 令牌单例。
- 其余 C++ 类型不对 QML 暴露（`TrayController`、`SingleInstanceGuard`、`AppController`、`AutoStartManager`、`AutoStart` 与各平台后端类仅内部使用）。
- 新增 QML 可见 C++ 类型必须注册进 `TeakDesk` 模块并在此文档登记。
