# TECH_STACK — 技术选型与工程配置

## 1. 版本与技术栈

| 项 | 选型 | 说明 |
|---|---|---|
| 框架 | Qt 6.12.1（开发机已验证 mingw_64 套件可用） | CI 使用同一版本 6.12.1 |
| 语言 | C++20 + QML（macOS 平台层含 Objective-C++） | |
| 构建 | CMake ≥ 3.24 + Ninja + `CMakePresets.json` | 本机 CMake 3.30.5 |
| 编译器 | MinGW-w64 g++ 15.1.0（Windows 本机）；CI 各端默认原生编译器 | |
| UI 风格 | 纯 QML 自绘（不使用 `QtQuick.Controls` / 样式插件） | 主题完全可控，不部署 Controls 样式与模板库，降低启动与常驻内存 |
| 语言/翻译 | Qt Linguist（`lupdate` / `lrelease` / `qt_add_translations`） | 源语言英文，译文 zh_CN |
| 目标平台 | Windows 10 1809+ (x64)、macOS 12+、Linux x64（X11/Wayland） | 三端同步实现，CI 三端构建 |

本机工具链路径（已验证存在）：

- Qt：`D:/Qt/6.12.1/mingw_64`
- CMake：`D:/Qt/Tools/CMake_64/bin/cmake.exe`
- Ninja：`D:/Qt/Tools/Ninja/ninja.exe`
- MinGW：`D:/Qt/Tools/mingw1510_64/bin/g++.exe`
- lupdate / lrelease / windeployqt：`D:/Qt/6.12.1/mingw_64/bin/`

## 2. Qt 模块清单

只链接以下模块；新增模块必须先更新本文件并说明性能影响。

| 模块 | 用途 |
|---|---|
| `Qt6::Core` | 基础、QSettings、QStandardPaths、QLocalServer 依赖（Network） |
| `Qt6::Gui` | QWindow、QStyleHints、QIcon |
| `Qt6::Qml` / `Qt6::Quick` | QML 引擎与场景图 |
| `Qt6::Widgets` | **仅**用于 `QSystemTrayIcon`、`QMenu`、`QFileDialog`（背景图片选择）与 `QFileIconProvider`（文件/文件夹系统图标，不显示任何 QWidget） |
| `Qt6::Network` | 宿主 `QLocalServer` / `QLocalSocket` 单实例；插件 SDK `deskSDK.net` 异步 HTTP(S)（`QNetworkAccessManager` 首次调用时懒创建） |
| `Qt6::Sql` | 插件 SDK `deskSDK.db`（`QSQLITE` 驱动，连接在首次 `open()` 时按需创建） |
| `Qt6::LinguistTools` | 构建期 `qt_add_translations` / lrelease |
| `Qt6::Test` | 仅测试目标链接 |

QML 导入：`QtQuick`、`QtQuick.Layouts`、`TeakDesk`。不使用 `QtQuick.Controls`（含 Basic 样式）、不使用 `ShaderEffect`/`MultiEffect`，不引入 `QtQuick.Dialogs`（背景图片选择由 C++ `QFileDialog` 提供，避免多部署整套 dialogs/样式插件）。插件占位 QML 只导入 `QtQuick` 与 `TeakDesk`（复用 `PluginPlaceholder` 与 `Theme`），不引入额外模块；插件访问宿主能力统一通过根上下文对象 `deskSDK`（见 `docs/ARCHITECTURE.md` 3.3）。

禁止引入：QtQuick3D、Multimedia、Charts、WebEngine、Concurrent 及任何第三方库。

平台库：

| 平台 | 额外依赖 |
|---|---|
| Windows | `user32`（`SetWindowCompositionAttribute`、`WH_MOUSE_LL` 桌面双击监听）、`dwmapi`（Win11 backdrop）、`shell32`/`shlwapi`/`ole32`/`uuid`（原生 `IContextMenu` 系统右键菜单、`AssocQueryStringW` 新建类型本地化名称与占用）、`oleacc`（`AccessibleObjectFromPoint` 排除桌面图标）；`SystemNewTypes` 经注册表 `HKEY_CLASSES_ROOT` 枚举带 `ShellNew` 子键的扩展名；开机自启用 `QSettings` 写 HKCU Run 项（无额外库） |
| macOS | `AppKit` 框架（`NSVisualEffectView`、`NSEvent` 全局监听）、`ApplicationServices` 框架（`AXUIElementCopyElementAtPosition` 辅助排除桌面图标），`enable_language(OBJCXX)`；开机自启写 LaunchAgent plist（无额外框架）；右键菜单使用共享 `QMenu` 降级菜单（Qt Widgets 已链接）；`MacSystemNewTypes` 返回空列表（无统一 ShellNew 注册表，右键“新建”仅保留文件夹） |
| Linux | `libxcb`（`DesktopLayer` 写 `_NET_WM_WINDOW_TYPE_DESKTOP` / `_NET_WM_STATE` 设置 EWMH 桌面窗口类型，Qt xcb 插件本身依赖该库）；`DesktopWatcher` 为空操作降级（不引入 XRecord 等全局输入依赖）；`LinuxSystemNewTypes` 返回空列表（同 macOS 降级）；其余无额外库（降级实现 + autostart .desktop + 右键菜单共享 `QMenu` 降级菜单）；构建机需 X11/xcb/xkbcommon/OpenGL 开发包 |

## 3. 目录结构

```
TeakDesk/
├─ AGENTS.md
├─ CMakeLists.txt
├─ CMakePresets.json
├─ .gitignore
├─ .github/workflows/ci.yml
├─ docs/          PRD · ARCHITECTURE · TECH_STACK · UI_DESIGN · CODING_STANDARDS · PERFORMANCE · TESTING
├─ assets/
│  ├─ icons/      app_16/32/64/256.png + app.ico（应用图标）
│  ├─ tray/       tray_16/32/48.png、trayTemplate.png + @2x（macOS 菜单栏模板图）
│  ├─ teakdesk.rc Windows 资源脚本（exe 图标 + VERSIONINFO 0.1.0）
│  └─ teakdesk.desktop  Linux 桌面入口（AppImage 用）
├─ plugin-templates/ 内置 QML 脚本插件模板：weather/ · clock/ · container/（各含 plugin.json、QML 脚本与可选图片/图标）；file/folder 为内置插件，QML 位于 src/ui/components/ 并经 qrc 加载
├─ scripts/       package-windows.ps1 · package-macos.sh · package-linux.sh
├─ i18n/          teakdesk_zh_CN.ts
├─ src/
│  ├─ main.cpp
│  ├─ app/        AppController · SingleInstanceGuard · TrayController · WindowManager
│  ├─ core/       AppSettings · ThemeManager · LanguageManager · MaterialBackend · DesktopLayout · DesktopPlacement · DesktopSnap · DesktopResize · PluginRegistry · ShellContextMenu · DesktopContextMenu · SystemNewTypes · FileIconProvider · DesktopWatcher
│  ├─ sdk/        DeskSDK（QML 门面）· DeskSdkSys · DeskSdkFile · DeskSdkNet · DeskSdkDb · DeskSdkUtils
│  ├─ platform/   win/ · mac/ · linux/
│  └─ ui/         MainWindow.qml · SettingsWindow.qml · PluginMarketWindow.qml · Theme.qml · components/（含 BaseWindow.qml、DesktopItem.qml、DesktopContainer.qml、DesktopResizeHandle.qml、PluginTitleBar.qml、PluginPlaceholder.qml）
└─ tests/         tst_appsettings.cpp · tst_theme.cpp · tst_language.cpp · tst_material.cpp · tst_desktoplayout.cpp · tst_plugins.cpp · tst_sdk.cpp
```

## 4. CMake 结构（Sprint 1 落地）

- 根 `CMakeLists.txt`：
  - `project(TeakDesk VERSION 0.1.0 LANGUAGES CXX)`，Apple 下追加 `enable_language(OBJCXX)`，`CMAKE_OSX_DEPLOYMENT_TARGET 12.0`。
  - `qt_standard_project_setup(REQUIRES 6.12)`。
  - `qt_add_executable(TeakDesk ...)`，`WIN32_EXECUTABLE TRUE`、`MACOSX_BUNDLE TRUE`，macOS bundle id `com.teakdesk.TeakDesk`。
  - `qt_add_qml_module(TeakDesk URI TeakDesk VERSION 1.0 OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/TeakDesk_qml_module QML_FILES ...)`；`Theme.qml` 设置 `QT_QML_SINGLETON_TYPE TRUE`。`OUTPUT_DIRECTORY` 必须独立于可执行文件名：Linux 输出文件无 `.exe` 后缀，默认模块目录 `build/<preset>/TeakDesk/` 会与可执行文件 `TeakDesk` 冲突（`ld: cannot open output file TeakDesk: Is a directory`）。SDK 的 C++ 源（`src/sdk/DeskSDK.*`、`DeskSdkSys.*`、`DeskSdkFile.*`、`DeskSdkNet.*`、`DeskSdkDb.*`、`DeskSdkUtils.h`）加入 `SOURCES`，`DeskSDK` 注册为 QML 单例 `DeskSDK`，四个模块类声明 `QML_ANONYMOUS`。
  - `qt_add_translations(TeakDesk TS_FILES i18n/teakdesk_zh_CN.ts RESOURCE_PREFIX "/i18n")`（Sprint 4 启用）。
  - `target_link_libraries` 按第 2 节清单；Windows 加 `user32 dwmapi shell32 shlwapi ole32 oleacc uuid`，macOS 链 `AppKit` 与 `ApplicationServices`。
  - 当前模块：`Core Gui Qml Quick Widgets Network Sql LinguistTools Test`（`Test` 仅测试目标使用；`Sql` 仅用于 SDK 数据库模块，`QNetworkAccessManager` 与 SQLite 连接均按需懒创建；Linguist 工具 `lupdate`/`lrelease` 与 `Qt6LinguistTools` 随 Qt 6.12.1 基础包提供，Qt 6.12 仓库没有 `qttools` addon 模块，CI 的 `install-qt-action` 不要传 `modules: qttools`，否则 aqtinstall 直接失败）。图标用 PNG/ICO + QML 图元，不引入 `Qt6::Svg`。
  - 静态资源用 `qt_add_resources(TeakDesk "teakdesk_assets" PREFIX "/assets" BASE "assets" FILES ...)` 打包，运行时路径 `:/assets/...`（QML 用 `qrc:/assets/...`）。
  - 插件改为 QML 脚本模板目录 `plugin-templates/`（无 `plugins/` 子项目、无动态库）；根项目定义自定义目标 `teakdesk_plugin_templates`（`ALL`），构建时清空并整目录复制 `${CMAKE_SOURCE_DIR}/plugin-templates`（仅 `weather`/`clock`/`container` 三个模板）到 `${CMAKE_BINARY_DIR}/plugin-templates`（保留图片/图标等资源）。`file`/`folder` 为内置插件：元数据内置于 `PluginRegistry`，QML（`src/ui/components/FileWidget.qml` / `FolderWidget.qml`）通过 `qt_add_qml_module(... QML_FILES ...)` 编译进 qrc 资源，不复制实例目录、不写 `instanceId`。宿主 `PluginRegistry` 解析内置元数据、解析模板清单、复制模板为实例目录与删除实例，无需 `QPluginLoader` 或额外 Qt 模块。
  - `enable_testing()` + `add_subdirectory(tests)` 已接入：`tst_appsettings`、`tst_theme`、`tst_material`、`tst_language`、`tst_desktoplayout`、`tst_plugins`、`tst_sdk`（测试目标直接编译对应 `.cpp`；Windows 额外链接 `dwmapi`，macOS 链接 AppKit；`tst_language` 另编入 `Logging`；`tst_sdk` 额外链接 `Qt6::Network` 与 `Qt6::Sql`，覆盖 SDK 四模块；插件相关测试通过编译宏 `TEAKDESK_TEST_TEMPLATE_DIR="${CMAKE_BINARY_DIR}/plugin-templates"` 获取构建产物模板目录，并依赖 `teakdesk_plugin_templates`，内置 `file`/`folder` 不依赖模板目录；用户插件实例目录在测试中默认落在临时 `desktop.json` 同级 `plugins/` 下隔离）。
- 编译选项：Release 默认优化即可；可评估 `-flto`，如影响构建或收益不明显则不加。
- 平台源文件筛选：`src/platform/win/*.cpp`（WIN32）、`src/platform/mac/*.mm`（APPLE）、`src/platform/linux/*.cpp`（UNIX AND NOT APPLE）；包含 `WinMaterialBackend`/`WinAutoStart`/`WinShellContextMenu`/`WinSystemNewTypes`/`WinTaskbar`/`WinDesktopLayer`/`WinDesktopWindow`/`WinDesktopWatcher`、`MacMaterialBackend`/`MacAutoStart`/`MacShellContextMenu`/`MacSystemNewTypes`/`MacTaskbar`/`MacDesktopLayer`/`MacDesktopWatcher`、`LinuxMaterialBackend`/`LinuxAutoStart`/`LinuxShellContextMenu`/`LinuxSystemNewTypes`/`LinuxTaskbar`/`LinuxDesktopLayer`/`LinuxDesktopWatcher`；共享 `core/ShellContextMenu.*`、`core/DesktopContextMenu.*`、`core/SystemNewTypes.h` 与 `core/DesktopWatcher.h` 加入 QML 模块 `SOURCES`。
- Windows 资源编译：`enable_language(RC)`，`target_sources(TeakDesk PRIVATE assets/teakdesk.rc)`（exe 图标 + VERSIONINFO）；`CMAKE_RC_COMPILER` 在 preset 中指向 MinGW `windres.exe`（否则 Ninja 以裸 `windres` 调用失败，改 preset 后需清空 `build/<preset>` 重新配置）。

## 5. CMakePresets.json（本机 Windows 开发）

两个 configurePresets：`debug`、`release`（生成器 Ninja）：

| 字段 | 值 |
|---|---|
| generator | `Ninja` |
| binaryDir | `${sourceDir}/build/${presetName}` |
| CMAKE_BUILD_TYPE | `Debug` / `Release` |
| CMAKE_PREFIX_PATH | `D:/Qt/6.12.1/mingw_64` |
| CMAKE_CXX_COMPILER | `D:/Qt/Tools/mingw1510_64/bin/g++.exe` |
| CMAKE_RC_COMPILER | `D:/Qt/Tools/mingw1510_64/bin/windres.exe` |
| CMAKE_MAKE_PROGRAM | `D:/Qt/Tools/Ninja/ninja.exe` |

说明：preset 内的本机绝对路径只服务于本机开发；CI 不使用 preset，而是用 `cmake -B build/ci -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_ROOT_DIR"`（由各平台环境决定编译器）。

常用命令：

```bash
# 配置 + 构建
D:/Qt/Tools/CMake_64/bin/cmake.exe --preset debug
D:/Qt/Tools/CMake_64/bin/cmake.exe --build --preset debug

# 运行
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" ./build/debug/TeakDesk.exe

# 单测（Windows 需把 MinGW 与 Qt 运行时 bin 加入 PATH，否则缺 DLL 报 0xc0000135）
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" \
QT_QPA_PLATFORM=offscreen \
QT_QPA_FONTDIR="C:/Windows/Fonts" \
D:/Qt/Tools/CMake_64/bin/ctest.exe --test-dir build/debug --output-on-failure

# 翻译（改文案后，包含插件模板脚本；清单文案由 PluginRegistry.cpp 锚点提取）
D:/Qt/6.12.1/mingw_64/bin/lupdate.exe src plugin-templates -ts i18n/teakdesk_zh_CN.ts
```

## 6. 版本控制与 CI

- Sprint 1 执行 `git init`，`.gitignore` 至少包含：`build/`、`*.user`、`CMakeLists.txt.user`、`compile_commands.json`、`.cache/`、`.qt/`。
- CI：`.github/workflows/ci.yml`，matrix `windows-latest` / `macos-latest` / `ubuntu-latest`：
  1. checkout；用 `jurplel/install-qt-action` 安装 Qt 6.12.1（`aqtsource` 固定到 `miurahr/aqtinstall` 提交 `4c759852b1108cc801d8e24979136b895b5155d4`：PyPI 3.3.0 不认识 Qt 6.11+ Windows 包布局，会请求不存在的 `.../qt6_6121/qt6_6121/Updates.xml` 而失败）；
  2. Linux 额外安装构建依赖（X11 / libxcb / xkbcommon / OpenGL 开发包、Ninja），例如 `sudo apt-get install ninja-build libgl1-mesa-dev libxkbcommon-dev libxcb1-dev`；
  3. CMake configure Release + build；
  4. 运行单测：`ctest --test-dir build/ci --output-on-failure`，环境变量 `QT_QPA_PLATFORM=offscreen`；
  5. 三端均需绿灯，任何平台失败即阻断合并。
- 推送至 GitHub 仓库后 CI 方可运行（远端仓库由用户创建）。

## 7. 打包与部署（Sprint 5）

| 平台 | 命令 / 方式 | 状态 |
|---|---|---|
| Windows | `cmake --build --preset release` 后 `powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1`：清理 `dist/TeakDesk-win64/`，复制 `TeakDesk.exe` 与 `build\release\plugin-templates` 到 `dist\TeakDesk-win64\plugin-templates`，执行 `windeployqt.exe --release --no-translations --qmldir src <dist>\TeakDesk.exe` | 已走通（本机实测，见下；Sprint 10 模板打包待复测） |
| macOS | `scripts/package-macos.sh`：把 `build/release/plugin-templates` 复制到 `TeakDesk.app/Contents/PlugIns/plugin-templates` 后执行 `macdeployqt TeakDesk.app -dmg -always-overwrite`，产物移入 `dist/` | 脚本已落地，Sprint 10 模板打包待 macOS / CI 验证 |
| Linux | `scripts/package-linux.sh`：`linuxdeploy --plugin qt` 后把 `build/release/plugin-templates` 复制到 `AppDir/usr/bin/plugin-templates`，再由 `appimagetool` 生成 `dist/TeakDesk-x86_64.AppImage`（需 linuxdeploy、qt 插件、appimagetool 在 PATH） | 脚本已落地，Sprint 10 模板打包待 Linux / CI 验证 |

Windows 打包要点：
- 必须带 `--qmldir src`：本项目的 QML 已编入 exe 资源，windeployqt 无法从二进制推断 `QtQuick.Layouts` 等导入，不带该参数时 `dist/.../qml` 为空、运行时报 "module QtQuick.Layouts is not installed"。
- SDK 新增 `Qt6::Sql` 依赖：打包需带上 `Qt6Sql` DLL 与 `sqldrivers/qsqlite` 插件（`windeployqt` / `macdeployqt` / `linuxdeploy --plugin qt` 默认按链接模块部署），启用 `deskSDK.db` 时验证 SQLite 驱动可加载；`Qt6::Sql` 链接对基线内存/打包体积的实测待构建后补录 `docs/PERFORMANCE.md`。
- 打包目录自含 Qt DLL、QML 模块、MinGW 运行时与平台插件，以及 `plugin-templates/<id>/`（三个模板的清单 + QML 脚本 + 可选资源）；内置 file/folder 的 QML 已编入 exe 资源，无需额外文件；宿主默认从可执行文件同级 `plugin-templates/` 读取，用户插件实例写入 `AppDataLocation/plugins/`。在剔除 Qt/MinGW PATH 的干净环境下实测可启动并显示主窗口。
- 本机结果（Win10 19045，Release 0.1.0，Sprint 6 最终版）：`dist/TeakDesk-win64` 共 157 个文件、90.7 MB（含 `Qt6Core/Gui/Qml/Quick/QuickControls2/Widgets/Network/Svg` 等 DLL 与 `qml/` 模块树；`opengl32sw.dll` 为 windeployqt 默认部署的软件渲染后备）。`TeakDesk.exe` 的 FileDescription / ProductName 为 TeakDesk，FileVersion 0.1.0。Sprint 6 移除 `QtQuick.Dialogs` 改 C++ `QFileDialog`、移除透明/液态玻璃、材质统一为纯色/毛玻璃后 QML 模块与插件减少，但设置窗口新增布局/背景图片/开机启动相关 Basic 控件，总数与体积基本持平（Sprint 5：61 文件 / 83.6 MB 为旧统计口径，Sprint 6 首次完整统计为 157 文件 / 89.7 MB；增补材质切换防闪与可选特效后重新打包为 157 文件 / 90.7 MB）。Sprint 7 内存优化已移除 `QtQuick.Controls.Basic` 与 `Qt6::QuickControls2`，预期部署不再包含 Controls/Svg 模块树，打包文件数与体积待重新打包复测。
- 压缩分发：将 `dist/TeakDesk-win64` 目录打包为 zip（未纳入脚本，按发布需要手工执行）。

MVP 要求 Windows 打包在 Sprint 5 实际走通（已完成）；macOS/Linux 打包脚本落地并在对应平台/CI 验证（若 CI 无 GUI 环境，至少验证产物可生成；Sprint 6 最终版待推送后由 GitHub CI 三端构建与单测补跑）。

## 8. 依赖原则

- 零第三方库（不引入 spdlog、fmt、nlohmann、libuiohook 等），只用 Qt 自带能力与平台系统 API；桌面双击监听与系统“新建”类型枚举均采用各平台原生轻量实现。
- 字体不打包，使用系统字体（分平台家族名见 `docs/UI_DESIGN.md`）。
- 资源保持精简：`assets/` 仅应用/托盘 PNG 与 `app.ico`，总量目标 < 200 KB。
