# AGENTS.md — TeakDesk 开发公约

TeakDesk 是一款基于 Qt 6 + QML 的跨平台桌面效率工具。当前处于 MVP 阶段，范围只包含：**主窗口（占位壳，可设背景图片与可选特效）、系统托盘、设置窗口（左右布局：常规 / 外观，含语言、开机启动、背景图片、材质、颜色模式、特效）**。首要工程约束是**低内存占用、低 CPU 使用**，任何改动不得突破 `docs/PERFORMANCE.md` 的预算。

## 文档地图（动手前先读）

| 你要做的事 | 必读文档 |
|---|---|
| 了解产品范围、验收标准 | `docs/PRD.md` |
| 新增/修改模块、窗口生命周期、信号链路、设置键 | `docs/ARCHITECTURE.md` |
| 构建、依赖模块、工具链、打包、CI | `docs/TECH_STACK.md` |
| 界面、颜色令牌、材质、组件、动效 | `docs/UI_DESIGN.md` |
| 写 C++ / QML、命名、i18n | `docs/CODING_STANDARDS.md` |
| 涉及渲染、定时器、动画、效果、资源体量 | `docs/PERFORMANCE.md` |
| 写测试、冒烟验收 | `docs/TESTING.md` |

文档是唯一事实来源：行为或约定变更时**先改文档再改代码**；实现完成后回写受影响的条目。

## 硬性红线

1. **范围**：只做 `docs/PRD.md` 定义在 MVP 范围内的功能，不擅自增加功能、设置项或依赖。
2. **性能**（详见 `docs/PERFORMANCE.md`）：驻留托盘 ≤60 MB、主窗口可见 ≤80 MB、设置窗口打开 ≤100 MB；空载 CPU 平均 ≤0.5%；禁止轮询定时器；隐藏窗口不渲染；**默认不使用任何 QML 动画**；唯一例外是默认关闭的可选特效层 `EffectLayer.qml`（极光 / 流光 / 星光），仅在特效开启且窗口可见、非最小化/隐藏并处于活动状态时运行，开启后按 `docs/PERFORMANCE.md` 的特效预算评估（E1 主窗口活动 ≤58 MB / ≤15%；E2 非活动/隐藏/最小化暂停，回到基线）。
3. **QML 只做界面**：业务/系统逻辑一律放 C++。QML 中禁止硬编码颜色/圆角/间距（必须使用 `Theme` 单例令牌）；控件一律 `import QtQuick.Controls.Basic`（启动时 `QQuickStyle::setStyle("Basic")`）。
4. **材质**：亚克力优先系统原生合成（Windows / macOS），Linux 按降级矩阵处理；透明、毛玻璃、液态玻璃已移除（历史配置值回退纯色）；禁止在 QML 中对大区域做实时模糊或使用 `ShaderEffect`/`MultiEffect`。
5. **i18n**：所有用户可见文案必须 `qsTr()` / `tr()`，不得拼接句子；源语言为英文，改动文案后必须运行 `lupdate` 并同步 `i18n/teakdesk_zh_CN.ts` 译文。
6. **跨平台**：`src/platform/` 之外的代码不得直接调用平台 API（含开机自启的注册表/plist/autostart 读取写）；Windows / macOS / Linux 三端必须保持可编译（CI 验证）。
7. **设置键固定**：`appearance/themeMode`（light|dark）、`appearance/material`（solid|acrylic）、`appearance/effect`（none|aurora|shimmer|starlight）、`appearance/backgroundImage`（本地路径，空=无图）、`i18n/language`（system|zh_CN|en）、`startup/autoStart`（true|false），取值见 `docs/ARCHITECTURE.md`，不得改名或随意增减；历史 `appearance/backgroundOpacity` 已移除并忽略，历史 `themeMode=system` 回退 `light`，历史 `material` 的 `transparent`/`frosted`/`liquidGlass` 回退 `solid`，未知 `effect` 回退 `none`。

## 构建 / 运行 / 测试 / 翻译命令

本机（Windows 10）工具链：

- Qt 6.12.1（mingw_64 套件）：`D:/Qt/6.12.1/mingw_64`
- CMake 3.30.5：`D:/Qt/Tools/CMake_64/bin/cmake.exe`
- Ninja：`D:/Qt/Tools/Ninja/ninja.exe`
- MinGW g++ 15.1.0：`D:/Qt/Tools/mingw1510_64/bin/g++.exe`
- Qt Creator：`D:/Qt/Tools/QtCreator/bin/qtcreator.exe`（可选）

> 以下构建/测试命令在 Sprint 1 落地 `CMakePresets.json`（presets：`debug` / `release`）后生效。

构建：

```bash
D:/Qt/Tools/CMake_64/bin/cmake.exe --preset debug
D:/Qt/Tools/CMake_64/bin/cmake.exe --build --preset debug
```

运行（需把 Qt 与 MinGW 运行时 bin 加入 PATH）：

```bash
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" ./build/debug/TeakDesk.exe
```

测试（单测不依赖显示器，CI 上用 `QT_QPA_PLATFORM=offscreen`）：

```bash
D:/Qt/Tools/CMake_64/bin/ctest.exe --test-dir build/debug --output-on-failure
```

更新翻译（改过 `qsTr()` / `tr()` 文案后必须执行）：

```bash
D:/Qt/6.12.1/mingw_64/bin/lupdate.exe src -ts i18n/teakdesk_zh_CN.ts
```

（`.qm` 由 CMake 的 `qt_add_translations` 在构建时用 lrelease 生成并嵌入资源，无需手工编译。）

发布构建：`cmake --preset release` + `cmake --build --preset release`，打包见 `docs/TECH_STACK.md`。Windows 打包：`powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1`（产物在 `dist/TeakDesk-win64/`，已含 Qt/MinGW 运行时）。

## 目录结构

```
TeakDesk/
├─ AGENTS.md
├─ CMakeLists.txt
├─ CMakePresets.json
├─ .github/workflows/ci.yml   # 三平台构建 + 单测
├─ docs/                      # 产品、架构、技术栈、UI、编码、性能、测试文档
├─ assets/
│  ├─ icons/                  # 应用图标 PNG / ICO
│  ├─ tray/                   # 托盘 PNG / macOS 模板图
│  ├─ teakdesk.rc             # Windows 资源（exe 图标 + VERSIONINFO）
│  └─ teakdesk.desktop        # Linux 桌面入口
├─ scripts/                   # package-windows.ps1 / package-macos.sh / package-linux.sh
├─ i18n/                      # teakdesk_zh_CN.ts
├─ src/
│  ├─ main.cpp
│  ├─ app/                    # AppController、SingleInstanceGuard、TrayController、WindowManager
│  ├─ core/                   # AppSettings、ThemeManager、LanguageManager、MaterialBackend
│  ├─ platform/               # win/、mac/、linux/ 平台实现
│  └─ ui/                     # MainWindow.qml、SettingsWindow.qml、Theme.qml、components/
└─ tests/                     # Qt Test 单测（tst_*.cpp）
```

## 工作方式（vibe coding 纪律）

- 以 Sprint 为切片推进：Sprint 0 文档地基（已完成）→ Sprint 1 脚手架 → Sprint 2 托盘+主窗口 → Sprint 3 设置/主题/材质 → Sprint 4 多语言 → Sprint 5 性能验收与打包 → Sprint 6 设置改版（左右布局、纯色/亚克力、浅色/深色、背景图片、开机启动、材质切换防闪、可选特效）。
- 每个任务闭环：读相关文档 → 最小改动实现 → 构建 + 实际运行冒烟 → 回写文档 → 小结（改了什么、如何验证）。**未实际构建/运行验证的内容不得声称完成。**
- 冒烟以 `docs/PRD.md` 验收用例（AC-01 ~ AC-17）和 `docs/TESTING.md` 清单为准。
- 提交使用 Conventional Commits（`feat` / `fix` / `docs` / `perf` / `refactor` / `chore` / `test`），一次提交只做一件事。

## 已知陷阱

- **Win10 没有 Mica**：亚克力用 `SetWindowCompositionAttribute`（Win11 22H2+ 用 `DWMWA_SYSTEMBACKDROP_TYPE` 的 `TransientWindow`）。当前实现：Win10 用 `ACCENT_ENABLE_ACRYLICBLURBEHIND`（GradientColor `0x01000000` 仅启用亚克力模糊）+ QML 着色层；若拖动出现发滞需实测并回报（必要时退回 `ACCENT_ENABLE_BLURBEHIND` 并同步文档）。
- **禁止动画与轮询（默认）**：应用默认不使用任何 QML 动画（曾因液态玻璃循环高光扫过导致设置窗口静置 CPU ≈7%，液态玻璃已整体移除）；唯一白名单是外观页“特效”开启后的 `src/ui/components/EffectLayer.qml`（极光 / 流光 / 星光，默认 `none` 不实例化任何动画对象，窗口隐藏、最小化或非活动时暂停）。不要引入 `Timer` 轮询或白名单之外的持续重绘。
- **材质切换防闪**：切换材质不能同时改 QML 着色 alpha 与原生亚克力开关。开启亚克力时先开原生（QML 保持不透明）再延迟 60ms 切 QML alpha；关闭亚克力时先让 QML 恢复不透明再延迟 60ms 关原生。`MaterialBackend::applyToWindow(window, theme, material)` 显式接收目标材质，便于两阶段过渡；瞬切时用 `QTimer::singleShot`/单次定时器，不要用轮询。
- **QML_SINGLETON 搭配静态 `create()` 的陷阱**：C++ 单例若可默认构造（包括构造函数带默认参数导致可无参调用），QML 引擎会直接默认构造而绕过 `create()`，产生第二个实例，QML 绑定收不到 C++ 服务实例的信号（Sprint 4 在 `AppSettings` 上踩过）。所有由 C++ 持有的 QML 单例（`AppSettings`、`ThemeManager`、`MaterialBackend`、`LanguageManager`、`WindowManager`）构造函数不得带使其可默认构造的默认参数。
- **Linux 输出名与 QML 模块目录冲突**：`qt_add_qml_module` 已指定独立 `OUTPUT_DIRECTORY`（`TeakDesk_qml_module`），否则 Linux 上无 `.exe` 后缀的 `TeakDesk` 可执行文件会与默认模块目录同名导致链接失败。
- **Linux**：无通用原生背景模糊协议；托盘依赖桌面环境（GNOME 需 AppIndicator 扩展）；无合成器时亚克力退化为纯色；开机自启写 `~/.config/autostart/teakdesk.desktop`。
- **macOS**：托盘点击默认由系统弹菜单，双击行为需真机验证，菜单里提供"设置…"兜底；`.mm` 文件本机（Windows）无法编译，由 CI 验证；开机自启写 LaunchAgent plist。
- **设置窗口关闭即销毁**（可节省内存），不要改成长期隐藏驻留；主窗口关闭只是隐藏。
- **背景图片内存**：主窗口背景 `Image` 必须保留 `sourceSize` 绑定窗口尺寸，避免 4K 大图原尺寸解码常驻（会突破性能预算）。
