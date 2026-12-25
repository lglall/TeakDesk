# AGENTS.md — TeakDesk 开发公约

TeakDesk 是一款基于 Qt 6 + QML 的跨平台桌面效率工具。当前处于 MVP 阶段，范围只包含：**主窗口（品牌区 + 桌面布局区，可设背景图片与可选特效）、系统托盘（含插件市场入口）、插件市场弹窗（内置占位插件）、设置窗口（左右布局：常规 / 外观，含语言、开机启动、背景图片、材质、颜色、特效）**。桌面布局插件分为 QML 脚本模板与内置插件：模板位于安装目录 `plugin-templates/<id>/`（`plugin.json` 清单 + QML 脚本 + 可选图片/图标，仅天气、时钟、容器），打开插件市场时读取该目录；通过市场添加、自动创建容器或旧模板数据迁移时，把对应模板整目录复制到用户插件目录（`AppDataLocation/plugins/<id>-<8位hex>/`，唯一实例目录），`desktop.json` 持久化模板 `pluginId` 与实例 `instanceId`；删除模板插件时同步删除对应实例目录；未被引用的模板不复制、不加载。**文件与文件夹属于内置插件**：元数据内置于 `PluginRegistry`，QML 位于 `src/ui/components/FileWidget.qml` / `FolderWidget.qml` 并随应用编译为 qrc 资源，不进入模板目录、不复制实例目录、不写 `instanceId`，外部拖入或 `addPlugin` 创建时直接使用内置元数据与 qrc QML。首版占位插件为模板天气、时钟、容器（清单 `"container": true`，**容器不能通过插件市场添加，仅由拖动严重重叠自动创建/吸收**，收纳插件并按自动换行网格随内容自适应大小，**容器子项少于两个时立即删除（仅剩一个时恢复为顶层插件并移动到容器原左上角位置）**；自动创建容器只收纳触发创建的两个插件，新容器占用其它插件位置时把其它插件弹开不吸收；容器内子项可拖动按最近槽位更换排列位置，也可拖出成为顶层插件；拖动松手时防重叠：重叠深度 ≤24px 弹开留 8px，>24px 自动建容器/收纳，容器不嵌套）与内置文件、文件夹；插件标题栏是否显示由元数据/清单声明控制（`titleBarVisible`：`always` / `never` / `whenLargerThan`；文件 `never`；文件夹 96×96 图标态不显示、拉大进入列表态显示）；插件市场仅展示天气、时钟（文件、文件夹为内置插件，不进入市场，容器不能通过市场添加）；点击文件夹标题栏"设置"弹出文件夹设置对话框（多文件夹路径列表框可添加/删除多个目录、可选递归遍历子文件夹、按文件扩展名过滤），文件夹列表态按过滤类型显示真实文件与子文件夹条目及系统图标（子文件夹始终显示且不受扩展名过滤影响，只读目录元数据，不读取文件内容，上限 100 项），列表内容超出时可滚动；外部拖入的文件夹自动绑定该路径（默认不过滤、不递归），文件自动绑定该文件路径。不实现真实文件打开、文件内容读取、时钟走时或天气请求。首要工程约束是**低内存占用、低 CPU 使用**，任何改动不得突破 `docs/PERFORMANCE.md` 的预算。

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
2. **性能**（详见 `docs/PERFORMANCE.md`）：驻留托盘 ≤60 MB、主窗口可见 ≤80 MB、设置窗口打开 ≤100 MB；空载 CPU 平均 ≤0.5%；禁止轮询定时器；隐藏窗口不渲染；**默认不使用任何 QML 动画**；唯一例外是默认关闭的可选特效层 `EffectLayer.qml`（极光 / 星空），仅在特效开启且窗口可见、非最小化/隐藏并处于活动状态时运行，窗口拖动期间暂停、结束恢复（`paused` 必须同时绑定 `running`，避免未运行动画的 Qt 告警），开启后按 `docs/PERFORMANCE.md` 的特效预算评估（E1 主窗口活动 ≤58 MB / ≤15%；E2 非活动/隐藏/最小化暂停，回到基线）。
3. **QML 只做界面**：业务/系统逻辑一律放 C++。QML 中禁止硬编码颜色/圆角/间距（必须使用 `Theme` 单例令牌）；不引入 `QtQuick.Controls`（含 `.Basic` 等样式）模块，下拉框等浮层由纯 `QtQuick` 图元自绘，避免部署样式/模板库与 SVG 依赖。
4. **材质**：毛玻璃优先系统原生合成（Windows / macOS），Linux 按降级矩阵处理；透明、液态玻璃已移除（历史配置值回退纯色），历史 `acrylic` 映射为 `frosted`；禁止在 QML 中对大区域做实时模糊或使用 `ShaderEffect`/`MultiEffect`。
5. **i18n**：所有用户可见文案必须 `qsTr()` / `tr()`，不得拼接句子；源语言为英文，改动文案后必须运行 `lupdate` 并同步 `i18n/teakdesk_zh_CN.ts` 译文。
6. **跨平台**：`src/platform/` 之外的代码不得直接调用平台 API（含开机自启的注册表/plist/autostart 读取写）；Windows / macOS / Linux 三端必须保持可编译（CI 验证）。
7. **设置键固定**：`appearance/themeMode`（light|dark）、`appearance/material`（solid|frosted）、`appearance/effect`（none|aurora|starlight）、`appearance/backgroundImage`（本地路径，空=无图）、`i18n/language`（system|zh_CN|en）、`startup/autoStart`（true|false），取值见 `docs/ARCHITECTURE.md`，不得改名或随意增减；历史 `appearance/backgroundOpacity` 已移除并忽略，历史 `themeMode=system` 回退 `light`，历史 `material` 的 `acrylic` 映射为 `frosted`，`transparent`/`liquidGlass` 回退 `solid`，历史 `shimmer`（流光已移除）与未知 `effect` 回退 `none`。
8. **写完代码先确认**：每完成一次代码修改（C++ / QML / 测试代码 / 构建或打包脚本）后必须暂停，向用户说明改动并询问是否继续下一步（构建、测试、运行、打包、提交、回写文档等）；只有用户明确同意后才能执行下一步，不得自动继续。
9. **复用优先**：新增或修改代码前必须先检索现有组件、基类、纯函数、`Theme` 令牌与 C++ 服务，优先复用；同一类窗口壳、标题栏、材质/背景/特效层、设置行等公共结构必须抽成共享 QML 基类或组件（如 `BaseWindow.qml`），差异通过属性/信号/参数定制；同一逻辑或映射集中维护，禁止在多处复制粘贴同类实现。不要为尚未出现的需求过度抽象。
10. **必要中文注释**：项目重要代码段（关键算法、状态流转、布局/持久化/平台适配/材质特效、复杂绑定与跨模块契约）和重要函数必须写必要的中文注释，说明意图、约束、不变量或“为什么这样做”；不要逐行翻译显而易见的代码。新增或修改代码时同步维护注释，详见 `docs/CODING_STANDARDS.md`。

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

测试（单测不依赖显示器；Windows 本机运行 ctest 必须把 MinGW 与 Qt 运行时 bin 加入 PATH，否则测试进程因缺少 DLL 报 `0xc0000135`；offscreen 平台另需 `QT_QPA_FONTDIR` 指向系统字体目录，保证 `QTextLayout` 名称测量正确）：

```bash
PATH="/d/Qt/Tools/mingw1510_64/bin:/d/Qt/6.12.1/mingw_64/bin:$PATH" \
QT_QPA_PLATFORM=offscreen \
QT_QPA_FONTDIR="C:/Windows/Fonts" \
D:/Qt/Tools/CMake_64/bin/ctest.exe --test-dir build/debug --output-on-failure
```

更新翻译（改过 `qsTr()` / `tr()` 文案后必须执行）：

```bash
D:/Qt/6.12.1/mingw_64/bin/lupdate.exe src plugin-templates -ts i18n/teakdesk_zh_CN.ts
```

（模板插件文案位于 `plugin-templates/<id>/` 的 QML 脚本，内置文件/文件夹文案位于 `src/ui/components/FileWidget.qml` / `FolderWidget.qml`；模板清单与内置插件名称/描述通过 `PluginRegistry.cpp` 中的翻译锚点提取，必须一并提取；`.qm` 由 CMake 的 `qt_add_translations` 在构建时用 lrelease 生成并嵌入应用资源，无需手工编译。）

发布构建：`cmake --preset release` + `cmake --build --preset release`，构建同时把 `plugin-templates/` 复制到 `build/release/plugin-templates/`；打包见 `docs/TECH_STACK.md`。Windows 打包：`powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1`（产物在 `dist/TeakDesk-win64/`，已含 Qt/MinGW 运行时与 `plugin-templates/`）。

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
├─ plugin-templates/          # 内置 QML 脚本插件模板（每目录含 plugin.json + QML + 可选图片/图标）
│  ├─ weather/                # 天气（可缩放）
│  ├─ clock/                  # 时钟（可缩放）
│  └─ container/              # 容器（固定默认尺寸，自动布局子项）
├─ src/
│  ├─ main.cpp
│  ├─ app/                    # AppController、SingleInstanceGuard、TrayController、WindowManager
│  ├─ core/                   # AppSettings、ThemeManager、LanguageManager、MaterialBackend、DesktopLayout、DesktopPlacement、DesktopSnap、DesktopResize、PluginRegistry
│  ├─ platform/               # win/、mac/、linux/ 平台实现
│  └─ ui/                     # MainWindow.qml、SettingsWindow.qml、PluginMarketWindow.qml、Theme.qml、components/（含内置插件 FileWidget.qml / FolderWidget.qml）
└─ tests/                     # Qt Test 单测（tst_*.cpp）
```

## 工作方式（vibe coding 纪律）

- 以 Sprint 为切片推进：Sprint 0 文档地基（已完成）→ Sprint 1 脚手架 → Sprint 2 托盘+主窗口 → Sprint 3 设置/主题/材质 → Sprint 4 多语言 → Sprint 5 性能验收与打包 → Sprint 6 设置改版（左右布局、纯色/毛玻璃、浅色/深色、背景图片、开机启动、材质切换防闪、可选特效）。
- 每个任务闭环：读相关文档 → 先评估并复用现有组件/基类/服务（公共部分先抽离） → 最小改动实现 → **先询问用户是否继续下一步** → 构建 + 实际运行冒烟 → 回写文档 → 小结（改了什么、如何验证）。**未实际构建/运行验证的内容不得声称完成。**
- 冒烟以 `docs/PRD.md` 验收用例（AC-01 ~ AC-17）和 `docs/TESTING.md` 清单为准。
- 提交使用 Conventional Commits（`feat` / `fix` / `docs` / `perf` / `refactor` / `chore` / `test`），一次提交只做一件事。

## 已知陷阱

- **Win10 没有 Mica，且 AcrylicBlurBehind 拖动发滞**：毛玻璃在 Win10 用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_BLURBEHIND`（GradientColor `0x01000000` 仅启用背景模糊）+ QML 着色层；不要换用 `ACCENT_ENABLE_ACRYLICBLURBEHIND`，它在拖动窗口时逐帧重算模糊，实测明显卡顿。Win11 22H2+ 用 `DWMWA_SYSTEMBACKDROP_TYPE` 的 `TransientWindow`。**拖动/缩放期间不得关闭或重建原生模糊**（即使使用 `BlurBehind` 也要保持开启，保证拖动全程有真实毛玻璃）且 `GlassSurface` 始终保留 `alphaFrosted` 半透明着色，不得切为不透明（否则毛玻璃失效变纯色）。拖动/缩放必须走 `BaseWindow.startWindowMove()/startResize()` → `WindowManager.beginWindowMove/endWindowMove`，立即置 `windowMoving=true` 暂停 `EffectLayer` 动画（覆盖 Windows 阻塞式移动循环收不到 x/y 事件的问题），结束 200 ms 去抖后清除恢复特效；不得绕过 `startWindowMove`/`startResize` 直接调用 `startSystemMove`/`startSystemResize`。
- **禁止动画与轮询（默认）**：应用默认不使用任何 QML 动画（曾因液态玻璃循环高光扫过导致设置窗口静置 CPU ≈7%，液态玻璃已整体移除）；唯一白名单是外观页“特效”开启后的 `src/ui/components/EffectLayer.qml`（极光 / 星空，默认 `none` 不实例化任何动画对象，窗口隐藏、最小化或非活动时暂停）。不要引入 `Timer` 轮询或白名单之外的持续重绘。
- **特效拖动卡顿**：设置窗口打开时它是活动窗口，特效动画会持续重绘，叠加活动窗口拖动会造成卡顿（主窗口在此时非活动反而暂停）。拖动/缩放由 `BaseWindow.startWindowMove()/startResize()` 通知 `WindowManager` 置 `windowMoving=true`，`EffectLayer.hostMoving` 直接暂停动画（覆盖 Windows 阻塞式系统移动循环期间收不到 x/y 事件的场景）；`EffectLayer.qml` 仍保留宿主窗口 `x`/`y` 变化监听与单个 250 ms 单次 Timer 去抖作为回退，拖动结束后从原进度继续（不重头开始）；仅 EffectLayer 内允许这个单次去抖 Timer，不是轮询。
- **材质切换防闪**：切换材质不能同时改 QML 着色 alpha 与原生毛玻璃开关。开启毛玻璃时先开原生（QML 保持不透明）再延迟 60ms 切 QML alpha；关闭毛玻璃时先让 QML 恢复不透明再延迟 60ms 关原生。`MaterialBackend::applyToWindow(window, theme, material)` 显式接收目标材质，便于两阶段过渡；瞬切时用 `QTimer::singleShot`/单次定时器，不要用轮询。
- **QML_SINGLETON 搭配静态 `create()` 的陷阱**：C++ 单例若可默认构造（包括构造函数带默认参数导致可无参调用），QML 引擎会直接默认构造而绕过 `create()`，产生第二个实例，QML 绑定收不到 C++ 服务实例的信号（Sprint 4 在 `AppSettings` 上踩过）。所有由 C++ 持有的 QML 单例（`AppSettings`、`ThemeManager`、`MaterialBackend`、`LanguageManager`、`WindowManager`、`DesktopLayout`）构造函数不得带使其可默认构造的默认参数。
- **Linux 输出名与 QML 模块目录冲突**：`qt_add_qml_module` 已指定独立 `OUTPUT_DIRECTORY`（`TeakDesk_qml_module`），否则 Linux 上无 `.exe` 后缀的 `TeakDesk` 可执行文件会与默认模块目录同名导致链接失败。
- **Linux**：无通用原生背景模糊协议；托盘依赖桌面环境（GNOME 需 AppIndicator 扩展）；无合成器时毛玻璃退化为纯色；开机自启写 `~/.config/autostart/teakdesk.desktop`。
- **macOS**：托盘点击默认由系统弹菜单，双击行为需真机验证，菜单里提供"设置…"兜底；`.mm` 文件本机（Windows）无法编译，由 CI 验证；开机自启写 LaunchAgent plist。
- **设置窗口关闭即销毁**（可节省内存），不要改成长期隐藏驻留；主窗口关闭只是隐藏。
- **插件市场弹窗关闭即销毁**（同样节省内存），入口在托盘"插件市场"；模板插件为 `plugin-templates/<id>/` 下的 QML 脚本插件模板（`plugin.json` 清单 + QML 脚本 + 可选图片/图标，仅 `weather`/`clock`/`container`），不再构建/加载动态库；`file`/`folder` 为内置插件（元数据内置于 `PluginRegistry`，QML 位于 `src/ui/components/` 并经 qrc 加载，不复制实例、不写 `instanceId`，残留同名模板/实例目录忽略）。`PluginRegistry` 扫描模板目录供市场展示（市场过滤 `isContainer`），并按用户插件目录管理模板已安装实例（每个实例是模板目录的完整副本，目录名 `<id>-<8位hex>` 唯一）。**只有点击"添加"（模板插件）、自动创建容器或旧数据迁移时才复制模板生成实例并写入 `desktop.json`（模板条目记录 `pluginId` + `instanceId`）**；删除模板插件时同步删除对应实例目录；未引用的模板不复制。市场弹窗关闭即销毁；`DesktopLayout` 负责模型、尺寸/位置持久化与 `DesktopResize` 约束调用，`DesktopSnap` 为纯函数（8px 阈值；相邻组件边对边与桌面边界吸附均留 `kGap = 8px`；同边/中线对齐精确）；QML 只做热区、坐标映射与绘制，拖拽/缩放仅在松手写盘，禁止动画/轮询/每帧写盘，不引入网络请求。
- **模板、内置插件与实例路径**：根项目构建把 `plugin-templates/`（三个模板）复制到 `build/<preset>/plugin-templates/`；应用默认在可执行文件同级 `plugin-templates/` 查找（macOS bundle 另查 `Contents/PlugIns/plugin-templates` 与开发构建上级目录，Linux 另查 `../lib/teakdesk/plugin-templates`）；用户插件目录默认为 `QStandardPaths::AppDataLocation/plugins/`。测试通过编译宏 `TEAKDESK_TEST_TEMPLATE_DIR` 显式传入构建目录下的 `plugin-templates/`，用户插件目录默认落在测试临时 `desktop.json` 同级的 `plugins/` 下以保证隔离。旧版 `desktop.json` 中缺少 `instanceId` 的模板条目在加载时自动从模板复制生成实例并回写 `instanceId`。内置 `file`/`folder` 的 `widgetSource` 为 qrc URL（`qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml` / `FolderWidget.qml`），模板插件为实例脚本本地文件 URL；插件 QML 通过 `import TeakDesk` 使用宿主导出的 `PluginPlaceholder` 与 `Theme` 令牌，禁止引入额外 Qt 模块或平台 API。
- **QML delegate 与 `required property`**：独立组件（如 `DesktopItem.qml`）作为 `Repeater` delegate 时，若根对象把 `pluginId`/`itemX` 等声明为 `required property`，QML 不再向绑定注入 `model` / `index` 上下文导致角色取值为空；应使用普通属性并在 delegate 中显式绑定 `model.xxx` / `index`（或完全采用内联 delegate 并直接声明角色 required 属性）。
- **背景图片内存**：主窗口背景 `Image` 必须保留 `sourceSize` 绑定窗口尺寸，避免 4K 大图原尺寸解码常驻（会突破性能预算）。
- **插件 delegate 与 `required property`**：桌面组件 delegate 仍通过显式属性绑定模型角色；`DesktopResizeHandle` 作为子组件只调用宿主 `DesktopItem` 暴露的函数，不直接读写模型。窗口与桌面组件缩放热区统一使用 `Theme.resizeEdge`（6px）与 `Theme.resizeCorner`（12px）令牌（`BaseWindow.qml` 与 `DesktopItem.qml` 共用）。
- **防重叠与容器（松手处理）**：`DesktopPlacement` 为纯函数（重叠深度 `min(横向, 纵向)`、24px 阈值、8px 弹开间距、自动换行网格、视口夹取）；`DesktopLayout` 只在顶层拖动松手 `finishItemDrop` 时处理重叠：深度 ≤24px 弹开留 8px，>24px 创建/吸收到容器，容器不嵌套；**自动创建容器只收纳触发创建的两个插件，新容器若与其它顶层项重叠，保持新容器位置并调用 `resolveNewContainerOverlaps` 把重叠的其它顶层项按 8px 间距弹开，不得把其它重叠插件吸收进容器**；已有容器增容后继续与顶层项弹开。**容器插件不可从插件市场添加**：`availablePlugins()` 过滤 `isContainer` 插件（Registry 仍扫描清单供自动创建使用），`addPlugin("container")` 必须拒绝且不加载/不写盘。**不足两个子项的容器即删除**：容器仅剩一个子项时移除容器并把剩余子项恢复为顶层普通插件并移动到容器原左上角位置（为空则直接移除），结构重置；加载时跳过空容器、单子项容器析构为顶层（位置取容器原左上角）且不加载容器插件库，保存时不写不足两个子项的容器。**容器内重排**：`finishChildDrag` 中心落在容器内时按子项中心到现有槽位中心最近距离确定目标槽位，移动 `children` 顺序、`relayout`、发容器行 `ChildrenRole` `dataChanged` 并保存；中心在容器外则脱离为顶层并参与防重叠（若容器因此只剩一个子项则删除容器并把剩余子项恢复为顶层、移动到容器原左上角位置）。`desktop.json` 写 `version: 2`，读取仍兼容 `version: 1`，容器宽高由子项推导不持久化。容器令牌 `Theme.containerHeader/Padding/Gap`（24/8/8）必须与 `DesktopLayout` C++ 容器常量一致；`DesktopSurface` 的 delegate 用 `Loader` 按 `isContainer` 选择 `DesktopItem`/`DesktopContainer`，容器子项通过 `ListModel` 原地 `set` 同步 `children` 角色（数量不变不重建 delegate，重排时逐项更新内容与位置），`DesktopItem` 子项以 `containerRow >= 0` 标识，容器无缩放手柄、不可手动缩放。
