# TeakDesk

<img src="assets/icons/app_256.png" width="96" align="right" alt="TeakDesk" />

TeakDesk 是一款基于 **Qt 6 + QML** 的跨平台（Windows / macOS / Linux）桌面效率工具：主窗口固定铺满主显示器工作区并驻留在桌面底层，把桌面变成可自由拖拽、缩放、分页的插件面板——时钟、天气、文件夹、文件卡片与自动收纳的容器均可按需摆放，同时以**低内存占用、低 CPU 使用**为首要工程约束。

[![CI](https://github.com/lglall/TeakDesk/actions/workflows/ci.yml/badge.svg)](https://github.com/lglall/TeakDesk/actions/workflows/ci.yml)

## 功能概览

### 主窗口与桌面布局

- **桌面底层固定面板**：启动即自动显示并固定铺满主显示器工作区（`availableGeometry`，不覆盖任务栏），位于桌面底层、不置前、不抢焦点、不可移动缩放；无边框、无应用标题栏；Windows 下不显示任务栏图标与 Alt+Tab 条目；不受系统“显示桌面”（Win+D / 任务栏按钮 / F11 等）影响。
- **多桌面页**：页数 = 有插件的页数 + 1（末尾始终保留空页，不设上限）；底部圆点指示当前页；空白区按住水平拖动跟手平移，松手超过 48px 双向循环切页（带单次滑出/滑入动画），未超过阈值回弹。
- **双击显隐**：双击主窗口空白区域隐藏到托盘；主窗口隐藏时，双击系统桌面空白区域重新显示（自动排除桌面图标）。
- **空白区右键菜单**：刷新当前页文件夹列表、新建（文件夹 + Windows `ShellNew` 系统支持的新建类型，创建于 `<数据目录>/desktop` 并添加到当前页）、打开设置。

### 桌面插件

| 插件 | 类型 | 说明 |
|---|---|---|
| 时钟 | QML 脚本模板 | 通过 `deskSDK.sys` 共享时间源走时；支持数字（翻页时钟：HH:mm 大翻页卡 + 秒数小翻页卡）与表盘两种全局样式；离线时区目录仅含 `UTC` 与固定 `UTC±HH:MM` 共 105 项，支持多时区与自定义别名；内容随卡片尺寸等比缩放 |
| 天气 | QML 脚本模板 | 占位外观，不发起网络请求 |
| 容器 | QML 脚本模板 | 拖动严重重叠时自动创建/吸收子项，自动换行网格随内容自适应；子项 &lt; 2 时立即析构恢复顶层；不可从插件市场添加 |
| 文件 | 内置插件 | 固定 96×96 卡片，显示真实文件名与系统图标；可整卡拖动 |
| 文件夹 | 内置插件 | 96×96 紧凑图标态 / 拉大进入列表态；支持多目录、扩展名过滤、递归遍历、按文件名/修改时间排序、网格/列表显示、多选、双击打开、悬停提示、拖出/拖入移动真实文件 |

- **插件市场**：托盘入口，仅展示时钟与天气；模板插件添加时复制为唯一实例目录（`AppDataLocation/plugins/<id>-<8位hex>/`），删除时同步清理实例目录。
- **布局与交互**：自由拖拽（有标题栏插件仅标题栏空白区可拖）、按插件能力缩放（四边 6px / 四角 12px 热区）、8px 磁吸对齐、重叠 ≤24px 弹开留 8px、>24px 自动建容器/收纳、容器内按最近槽位重排与拖出。
- **文件操作**：支持从资源管理器外部拖入文件/文件夹自动创建插件；文件插件拖入已绑定文件夹时移动真实文件（同名自动重命名，不覆盖）；文件夹列表文件条目可拖出到另一个文件夹或 `<数据目录>/desktop`；文件/文件夹卡片与列表条目支持系统原生右键菜单（Windows `IContextMenu`，macOS/Linux 降级菜单）。
- **插件 SDK**：QML 根上下文对象 `deskSDK` 提供 `sys` / `file` / `net` / `db` 四个模块，是插件访问宿主 C++ 能力的唯一入口（接口带完整中文 Doxygen 注释）。

### 系统托盘与设置

- **托盘**：左键双击打开设置窗口；右键菜单含显示/隐藏主窗口、设置…、插件市场、退出；仅“退出”结束进程。
- **设置窗口**（左右布局，修改即时生效并持久化）：常规（界面语言跟随系统/中文/English、开机启动、数据目录）、外观（背景图片、材质纯色/毛玻璃、颜色浅色/深色、特效不使用/极光/星空）。
- **独立设置对话框**：时钟设置（全局样式、时区多选与别名、本地草稿 + 取消/确定）与文件夹设置（多目录列表、过滤类型、递归、排序、显示方式），与时钟/文件夹插件的标题栏“设置”菜单联动。

### 体验与工程

- **i18n**：源语言英文，内置 `zh_CN` 译文（Qt Linguist，`lupdate` 同步）。
- **主题**：QML 令牌单例 `Theme` 统一管理颜色/间距/圆角/字号，禁止界面硬编码与 `QtQuick.Controls`，纯 QML 自绘。
- **性能约束**：驻留托盘 ≤60 MB、主窗口可见 ≤80 MB、设置窗口打开 ≤100 MB、空载 CPU 平均 ≤0.5%、禁止轮询定时器、默认无 QML 动画（仅特效、翻页时钟、切页/回弹、悬停淡入白名单例外）。
- **零第三方依赖**：仅使用 Qt 6 与各平台系统 API。

## 技术栈

| 项 | 选型 |
|---|---|
| 框架 | Qt 6.12.1（Core / Gui / Qml / Quick / Widgets / Network / Sql / LinguistTools / Test） |
| 语言 | C++20 + QML（macOS 平台层含 Objective-C++） |
| 构建 | CMake ≥ 3.24 + Ninja + `CMakePresets.json` |
| 测试 | Qt Test（`ctest`，offscreen 无显示器运行） |
| 目标平台 | Windows 10 1809+ (x64)、macOS 12+、Linux x64（X11/Wayland） |

## 快速开始

### 环境要求

- Qt 6.12.1（含 QML、LinguistTools 等基础模块）
- CMake ≥ 3.24、Ninja、支持 C++20 的编译器（本机为 MinGW-w64 g++ 15.1.0）
- 三端额外依赖：Windows `user32/dwmapi/shell32/shlwapi/ole32/oleacc/uuid`；macOS `AppKit`/`ApplicationServices`；Linux `libxcb` 与 X11/xkbcommon/OpenGL 开发包

### 构建与运行（Windows 本机）

```bash
# 配置 + 构建（presets：debug / release）
D:/Qt/Tools/CMake_64/bin/cmake.exe --preset debug
D:/Qt/Tools/CMake_64/bin/cmake.exe --build --preset debug

# 运行（需把 MinGW 与 Qt 运行时 bin 加入 PATH）
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" ./build/debug/TeakDesk.exe
```

通用构建（Linux / macOS / CI）：

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/path/to/Qt/6.12.1/<kit>"
cmake --build build
```

> `CMakePresets.json` 中的工具链绝对路径仅服务本机 Windows 开发；CI 不使用 preset。

### 运行单元测试

```bash
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" \
QT_QPA_PLATFORM=offscreen \
QT_QPA_FONTDIR="C:/Windows/Fonts" \
D:/Qt/Tools/CMake_64/bin/ctest.exe --test-dir build/debug --output-on-failure
```

### 更新翻译

修改 `qsTr()` / `tr()` 文案后执行：

```bash
D:/Qt/6.12.1/mingw_64/bin/lupdate.exe src plugin-templates -ts i18n/teakdesk_zh_CN.ts
```

### 打包发布

```bash
D:/Qt/Tools/CMake_64/bin/cmake.exe --preset release
D:/Qt/Tools/CMake_64/bin/cmake.exe --build --preset release
powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1   # 产物：dist/TeakDesk-win64/
```

macOS 使用 `scripts/package-macos.sh`（`macdeployqt` 生成 dmg），Linux 使用 `scripts/package-linux.sh`（`linuxdeploy` + `appimagetool` 生成 AppImage）。

## 项目结构

```
TeakDesk/
├─ src/
│  ├─ main.cpp
│  ├─ app/        AppController · SingleInstanceGuard · TrayController · WindowManager
│  ├─ core/       AppSettings · ThemeManager · LanguageManager · MaterialBackend
│  │              DesktopLayout · DesktopSnap/Resize/Placement · PluginRegistry
│  │              ShellContextMenu · DesktopContextMenu · SystemNewTypes
│  │              DesktopLayer · DesktopWatcher · Taskbar · FileIconProvider · TimeZoneCatalog
│  ├─ sdk/        DeskSDK 门面（sys / file / net / db 模块）
│  ├─ platform/   win/ · mac/ · linux/
│  └─ ui/         五个窗口 QML · Theme.qml · components/（含内置插件 FileWidget/FolderWidget）
├─ plugin-templates/   QML 脚本插件模板：weather/ · clock/ · container/
├─ tests/        Qt Test 单测（tst_appsettings / theme / language / material / desktoplayout / plugins / sdk）
├─ docs/         产品、架构、技术栈、UI、编码规范、性能、测试文档
├─ assets/       应用图标、托盘图标、Windows 资源脚本、Linux desktop 入口
├─ i18n/         teakdesk_zh_CN.ts
└─ scripts/      Windows / macOS / Linux 打包脚本
```

## 文档

| 文档 | 内容 |
|---|---|
| [docs/PRD.md](docs/PRD.md) | 产品范围、功能需求、验收用例与 Sprint 映射 |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 分层架构、模块职责、设置键、启动流程、信号链路 |
| [docs/TECH_STACK.md](docs/TECH_STACK.md) | 技术选型、Qt 模块清单、CMake 结构、CI 与打包 |
| [docs/UI_DESIGN.md](docs/UI_DESIGN.md) | 设计令牌、材质规范、窗口/组件规范、动效白名单 |
| [docs/CODING_STANDARDS.md](docs/CODING_STANDARDS.md) | C++ / QML / i18n / 提交规范与完成定义 |
| [docs/PERFORMANCE.md](docs/PERFORMANCE.md) | 性能预算、实测记录、实现红线与测量方法 |
| [docs/TESTING.md](docs/TESTING.md) | 测试策略、单元测试用例与手工冒烟清单 |
| [AGENTS.md](AGENTS.md) | 开发公约、硬性红线与关键实现约定 |

## 平台差异与已知限制

- **Windows**：支持原生毛玻璃（Win10 `ACCENT_ENABLE_BLURBEHIND` / Win11 backdrop）、原生 `IContextMenu` 右键菜单、`ShellNew` 系统新建类型、桌面空白双击显示、显示桌面免疫。
- **macOS**：毛玻璃使用 `NSVisualEffectView`；桌面空白双击显示与图标排除需要辅助功能权限，无权限时降级；右键菜单为共享降级菜单（打开/在文件夹中显示/复制路径）；“新建”仅保留文件夹。
- **Linux**：毛玻璃降级为半透明纯色（无原生模糊）；桌面层仅 X11 生效（Wayland 降级）；桌面空白双击显示为空操作降级；“新建”仅保留文件夹；托盘需要桌面环境支持 AppIndicator。

MVP 非目标（详见 `docs/PRD.md` 第 4 节）：真实文件内容编辑、天气网络请求、在线插件市场、脚本热重载、自定义特效参数、安装包/自动更新、Linux 原生背景模糊等。
