# AGENTS.md — TeakDesk 开发公约

TeakDesk 是一款基于 Qt 6 + QML 的跨平台桌面效率工具。当前处于 MVP 阶段，范围只包含：**主窗口（启动时自动显示并固定铺满主显示器工作区、位于桌面底层并覆盖原桌面壁纸与图标（不置前、不抢焦点、不可移动缩放）；Windows 下主窗口不显示任务栏图标与 Alt+Tab 条目；无应用标题栏/品牌区，透明桌面布局面板铺满整窗，多桌面页（页数 = 有插件的页数 + 1，末尾始终保留一个空页，不设固定上限；底部圆点指示当前页；空白区按住水平滑动超过 48px 双向循环切页（带单次滑出/滑入动画），末页回首页、首页回末页），可设背景图片与可选特效）、系统托盘（含插件市场入口）、插件市场弹窗（时钟与占位插件）、设置窗口（左右布局：常规 / 外观，含语言、开机启动、数据目录、背景图片、材质、颜色、特效）、时钟设置对话框（由时钟插件右上角标题栏设置菜单"设置"打开，含全局时钟样式、时区与时区自定义名称（别名）；本地草稿，与文件夹设置共用 `DialogActionBar` 取消/确定底栏）**。桌面布局插件分为 QML 脚本模板与内置插件：模板位于安装目录 `plugin-templates/<id>/`（`plugin.json` 清单 + QML 脚本 + 可选图片/图标，仅天气、时钟、容器），打开插件市场时读取该目录；通过市场添加、自动创建容器或旧模板数据迁移时，把对应模板整目录复制到用户插件目录（`AppDataLocation/plugins/<id>-<8位hex>/`，唯一实例目录），`desktop.json` 持久化模板 `pluginId` 与实例 `instanceId`；删除模板插件时同步删除对应实例目录；未被引用的模板不复制、不加载。**文件与文件夹属于内置插件**：元数据内置于 `PluginRegistry`，QML 位于 `src/ui/components/FileWidget.qml` / `FolderWidget.qml` 并随应用编译为 qrc 资源，不进入模板目录、不复制实例目录、不写 `instanceId`，外部拖入或 `addPlugin` 创建时直接使用内置元数据与 qrc QML。首版模板插件为天气（占位外观）、时钟（通过 `deskSDK.sys` 共享时间源走时并用离线时区快照 `timeZoneNow()` 按全局样式显示所选时区的时间/日期/星期；时区目录仅包含 `UTC` 与固定 `UTC±HH:MM` 偏移共 105 项（`-12:00` 到 `+14:00` 每 15 分钟一档），不含城市与 `Etc/*`，仅按 UTC/UTC 偏移 ID 选择与搜索，固定偏移无夏令时；每个时区可设置全局自定义名称（别名），未设置时显示 UTC/UTC 偏移时区 ID；数字样式为翻页时钟：`HH:mm` 大翻页卡 + 秒数小翻页卡，仅数字值变化时播放单次短时翻页动画（无 `Timer`/循环），名称与日期/本地化星期依次显示在时钟下方（单时区保留左右外间距），单时区居中、多时区自动换行网格 + 滚动；表盘样式为静态表盘网格，名称与日期/本地化星期始终依次显示在表盘下方（与数字样式一致，不左右并排），并保留左右外间距；内容随卡片尺寸等比缩放，按秒更新）、容器（清单 `"container": true`，**容器不能通过插件市场添加，仅由拖动严重重叠自动创建/吸收**，收纳插件并按自动换行网格随内容自适应大小，**容器子项少于两个时立即删除（仅剩一个时恢复为顶层插件并移动到容器原左上角位置）**；自动创建容器只收纳触发创建的两个插件，新容器占用其它插件位置时把其它插件弹开不吸收；容器内子项可拖动按最近槽位更换排列位置，也可拖出成为顶层插件；拖动松手时防重叠：重叠深度 ≤24px 弹开留 8px，>24px 自动建容器/收纳，容器不嵌套；**文件插件（顶层或容器子项）拖到已绑定主目录的文件夹插件（顶层或未折叠容器子项）且落点深度重叠 >24px 时松手，不创建容器，而是把真实文件移动到文件夹主目录（目标目录同名冲突自动重命名 `name (1).ext`/`name (2).ext` 且不覆盖既有文件；与列表拖出共用移动实现：优先 `QFile::rename`，失败回退复制后删除源，删除源失败清理副本；不读取文件内容），成功后清空文件夹条目缓存、移除桌面文件插件（子项按容器析构规则归一化）并写盘；文件已在目标目录视为成功仅移除插件；失败（源/目标无效、源已失效或最终移动失败）恢复拖动前位置或保持子项且不建容器；未绑定主目录的文件夹不触发，多目录仅用主目录 `path`**）与内置文件、文件夹；插件标题栏是否显示由元数据/清单声明控制（`titleBarVisible`：`always` / `never` / `whenLargerThan`；文件 `never`；文件夹 96×96 图标态不显示、拉大进入列表态显示）；插件市场仅展示天气、时钟（文件、文件夹为内置插件，不进入市场，容器不能通过市场添加）；点击文件夹标题栏"设置"弹出文件夹设置对话框（多文件夹路径列表框可添加/删除多个目录、可选递归遍历子文件夹、按文件扩展名过滤且过滤类型标题带冒号、底部无过滤说明提示；下方提供排序方式（按文件名忽略大小写升序 a-z / 按修改日期降序近到远，规则固定）与显示方式（网格显示 / 列表显示），底部与时钟设置共用取消/确定操作栏），点击时钟标题栏"设置"菜单"设置"弹出时钟设置对话框（全局样式数字/表盘、离线时区多选列表仅含 `UTC` 与固定 `UTC±HH:MM` 共 105 项并按 UTC 偏移升序排列、默认选中系统当前本地偏移对应项、至少保留一个时区、已选时区行右侧同行编辑全局自定义别名；本地草稿，点击“确定”统一应用并作用于所有时钟组件，取消/关闭丢弃）；文件夹列表态按过滤类型显示真实文件与子文件夹条目及系统图标（子文件夹始终显示且不受扩展名过滤影响，只读目录元数据，不读取文件内容；全部匹配条目按排序方式全局排序后截断至最多 100 项：按文件名忽略大小写升序 a-z，按修改日期降序近到远且同值按文件名升序），按显示方式以 72×84 纵向网格卡片（36px 图标 + 最多两行名称省略）或整行列表呈现，内容超出时可滚动；文件夹列表中的文件与子文件夹条目均可选中：单击单选并设为锚点、Ctrl+单击切换并更新锚点、Shift+单击从锚点到当前项连续多选（Ctrl+Shift 叠加）、点击列表空白清除选择，选中条目显示 `Theme.bgSurfaceActive` 底色 + 1px `Theme.borderSelected`（本地临时状态不写盘，条目刷新剔除失效路径）；双击文件条目由系统默认程序打开、双击子文件夹由系统文件管理器打开（C++ `openFolderEntry` 校验后由 `AppController` 使用 `QDesktopServices::openUrl` 调起，失败静默不动作）；文件夹列表中的文件条目可按住拖出（仅文件条目可拖、子文件夹不参与拖出、移动超过 8px 显示静态预览）：落点在源文件夹外且位于另一个已绑定主目录的文件夹插件（顶层或未折叠容器子项，除源文件夹自身外；多个命中取上层）矩形内松手时，把真实文件移动/重命名到该目标文件夹主目录（多目录仅用主目录 `path`，共用 `moveFileToDirectory`：同名自动重命名 `name (1).ext`/`name (2).ext` 且不覆盖、优先 `QFile::rename` 失败回退复制后删除源、删除源失败清理副本并失败），不创建桌面文件插件、不改桌面模型不写盘，成功清空条目缓存并向所有 folder 行与含文件夹子项的容器行发 `dataChanged` 刷新列表；目标路径无效/非目录/源失效/最终移动失败返回失败且源文件与桌面不变、不回退到 desktop；其余文件夹外落点移动真实文件到 `<数据目录>/desktop`（`<数据目录>/desktop` 懒创建）并在落点新增顶层文件插件并写盘；子文件夹/拖回文件夹内/取消/失效条目不触发；文件夹列表与插件卡片右键系统菜单：文件/文件夹插件卡片（顶层或容器子项，含文件卡片、紧凑文件夹、列表标题栏与列表空白）右键打开该插件绑定路径（文件路径或文件夹主目录）的系统菜单，文件夹列表文件/子文件夹条目右键打开该条目或选中集合（右键已选中条目作用于整个选中集合，右键未选中条目先改为单选该条目）的系统菜单，路径失效/类型不符/非文件文件夹插件不弹；Windows 用 `IContextMenu` 弹出资源管理器原生菜单（同父目录多选用父 `IShellFolder::GetUIObjectOf` 多 PIDL，跨父目录用桌面 `IShellFolder` 完整 PIDL，菜单消息转发 `IContextMenu2/3`，原生 `GetCursorPos` 定位并在选择后 `InvokeCommand`，支持打开/复制/粘贴/删除/属性及 Shell 扩展），macOS/Linux 使用共享降级菜单（打开/在文件夹中显示/复制路径）；菜单关闭后刷新全部文件夹列表缓存并只对有文件夹的行发角色通知，插件卡片菜单关闭后若目标路径已不存在或类型不符则同步移除该插件（容器子项按容器析构规则归一化并写盘）；右键不新增 `Timer`/动画/轮询；有标题栏的插件仅支持按住标题栏空白区域拖动（文件与 96×96 紧凑图标态文件夹仍整卡拖动）；外部拖入的文件夹自动绑定该路径（默认不过滤、不递归、按文件名升序、网格显示），文件自动绑定该文件路径。不实现文件内容读取/编辑或天气请求（文件夹条目双击仅调用系统默认程序打开）；时钟通过 `deskSDK.sys` 共享时间源走时，天气等占位插件不调用 SDK（SDK 框架见 `docs/ARCHITECTURE.md` 3.3，向插件提供统一 C++ 能力入口）。首要工程约束是**低内存占用、低 CPU 使用**，任何改动不得突破 `docs/PERFORMANCE.md` 的预算。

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
2. **性能**（详见 `docs/PERFORMANCE.md`）：驻留托盘 ≤60 MB、主窗口可见 ≤80 MB、设置窗口打开 ≤100 MB；空载 CPU 平均 ≤0.5%；**禁止轮询定时器**；QML `Timer` 尽量少用而非绝对禁止，仅允许事件驱动的单次延时（`repeat: false`、仅交互等待期间运行、离开/结束/隐藏立即 `stop()`、不常驻）并须在 `docs/PERFORMANCE.md` 登记（当前：`EffectLayer.qml` 拖动去抖 250 ms、`DesktopSurface.qml` 文件夹条目悬停提示延时 500 ms；`deskSDK.sys` 共享时间源仅在存在 `watchTime()` 订阅时懒创建单个按时间边界对齐的单次 `QTimer`，订阅清零即停）；隐藏窗口不渲染；**默认不使用任何 QML 动画**；唯一例外是默认关闭的可选特效层 `EffectLayer.qml`（极光 / 星空），仅在特效开启且窗口可见、非最小化/隐藏并处于活动状态时运行，窗口拖动期间暂停、结束恢复（`paused` 必须同时绑定 `running`，避免未运行动画的 Qt 告警），开启后按 `docs/PERFORMANCE.md` 的特效预算评估（E1 主窗口活动 ≤58 MB / ≤15%；E2 非活动/隐藏/最小化暂停，回到基线）。**时钟数字翻页**为非特效 QML 动画白名单例外之一：仅 `plugin-templates/clock/ClockWidget.qml` 的 `FlipDigit` 在数字值变化时播放单次约 200 ms 翻页（只动 `Rotation.angle`，无 `Timer`/循环、初始加载不播放，单程时长取 `Theme.clockFlipHalfDuration`）。**桌面切页/回弹滑动**为另一非特效白名单例外：仅 `src/ui/components/DesktopSurface.qml` 在空白区鼠标拖动时直接更新 `pageOffset` 跟手水平平移（不运行动画），松手超过阈值时用单个 `NumberAnimation` 按阶段复用播放切页滑出/滑入两段（`pageOffset` 经 `Translate` 移动画布，每段 `Theme.pageSlideHalfDuration`=160 ms、`Easing.OutCubic`，滑出结束调用 `DesktopLayout.setCurrentPage`），未超过阈值时播放单段 160 ms 回弹；无 `Timer`/循环、初始加载与添加删除不播放，释放后动画期间禁用切页与插件交互，不对 `width`/`height`/`Layout` 做动画。**文件夹条目悬停淡入淡出**为另一非特效白名单例外：仅 `FolderWidget.qml` 条目未选中悬停覆盖层在鼠标进入/离开时对 `opacity` 做单次约 120 ms `Easing.OutCubic` 淡入淡出（取 `Theme.folderEntryHoverDuration`；选中态保持静态，不循环、不用 `Timer`、不对 `width`/`height`/`Layout` 做动画）。
3. **QML 只做界面**：业务/系统逻辑一律放 C++。QML 中禁止硬编码颜色/圆角/间距/字号（必须使用 `Theme` 单例令牌）；不引入 `QtQuick.Controls`（含 `.Basic` 等样式）模块，下拉框等浮层由纯 `QtQuick` 图元自绘，避免部署样式/模板库与 SVG 依赖。**插件 QML 需要 C++ 能力时统一通过根上下文对象 `deskSDK`（`deskSDK.sys` / `deskSDK.file` / `deskSDK.net` / `deskSDK.db`，见 `docs/ARCHITECTURE.md` 3.3）**，不得直接调用宿主 C++ 单例或平台 API；持续更新内容（如时钟走时）只能通过 `deskSDK.sys.currentDateTime` 绑定并用 `watchTime()`/`unwatchTime()` 订阅，多时区展示通过 `deskSDK.sys.timeZoneNow()` 快照字段渲染（QML 不直接格式化 `currentDateTime` 为其它时区），全局时钟样式、时区列表与时区自定义名称映射由宿主可选注入 `clockStyle`/`clockTimeZones`/`clockTimeZoneNames`，QML 插件尽量不使用 `Timer`（确需单次事件驱动延时须按 `docs/PERFORMANCE.md` 登记且用完即停，禁止轮询/循环），除数字翻页仅在数字值变化时播放的短时 `FlipDigit` 动画外禁止其它动画（表盘为静态图元），仅在 `hostVisible`（宿主注入的内容实际可见性）为真时订阅、不可见与销毁时退订；SDK 公开接口必须有完整中文 Doxygen 注释（模块、方法、参数、返回值与错误约定），作为 SDK 接口文档来源。
4. **材质**：毛玻璃优先系统原生合成（Windows / macOS），Linux 按降级矩阵处理；透明、液态玻璃已移除（历史配置值回退纯色），历史 `acrylic` 映射为 `frosted`；禁止在 QML 中对大区域做实时模糊或使用 `ShaderEffect`/`MultiEffect`。
5. **i18n**：所有用户可见文案必须 `qsTr()` / `tr()`，不得拼接句子；源语言为英文，改动文案后必须运行 `lupdate` 并同步 `i18n/teakdesk_zh_CN.ts` 译文。
6. **跨平台**：`src/platform/` 之外的代码不得直接调用平台 API（含开机自启的注册表/plist/autostart 读取写）；Windows / macOS / Linux 三端必须保持可编译（CI 验证）。
7. **设置键固定**：`appearance/themeMode`（light|dark）、`appearance/material`（solid|frosted）、`appearance/effect`（none|aurora|starlight）、`appearance/backgroundImage`（本地路径，空=无图）、`i18n/language`（system|zh_CN|en）、`startup/autoStart`（true|false）、`storage/dataDirectory`（本地绝对目录路径，默认 `QStandardPaths::AppDataLocation`；支持 `file://` URL 规范化，空值/相对路径/非本地 URL 回退默认，统一 `QDir::cleanPath`；同时驱动 `deskSDK.sys.dataDir` 与文件夹列表拖出文件保存位置 `<数据目录>/desktop`，不迁移既有配置/桌面/实例目录）、`clock/style`（digital|analog）、`clock/timeZones`（逗号分隔 UTC 与固定 `UTC±HH:MM` 规范 ID，默认系统当前本地 UTC 偏移对应规范 ID（偏移 0 或系统时区不可用回退 `UTC`），仅接受目录内规范 ID；加载时旧 IANA 城市/`Etc/*` 与非规范固定偏移按当前偏移迁移为等价规范 ID，无效忽略，去重保序且至少保留一个，清理后为空回退本地偏移）、`clock/timeZoneNames`（JSON 对象字符串，键为已选 UTC/UTC 偏移规范 ID、值为自定义显示名称，默认 `{}`，加载时迁移旧时区键且显式规范键优先，仅保留目录内且已选时区的 trim 非空名称，空名称/非法 JSON/未选时区忽略，取消勾选时清理对应项，未设置时显示 UTC/UTC 偏移 ID），取值见 `docs/ARCHITECTURE.md`，不得改名或随意增减；历史 `appearance/backgroundOpacity` 已移除并忽略，历史 `themeMode=system` 回退 `light`，历史 `material` 的 `acrylic` 映射为 `frosted`，`transparent`/`liquidGlass` 回退 `solid`，历史 `shimmer`（流光已移除）与未知 `effect` 回退 `none`。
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
│  ├─ core/                   # AppSettings、TimeZoneCatalog、ThemeManager、LanguageManager、MaterialBackend、DesktopLayout、DesktopPlacement、DesktopSnap、DesktopResize、PluginRegistry、ShellContextMenu
│  ├─ sdk/                    # DeskSDK（QML 根上下文 deskSDK 门面）与 sys/file/net/db 模块、共用工具
│  ├─ platform/               # win/、mac/、linux/ 平台实现
│  └─ ui/                     # MainWindow.qml、SettingsWindow.qml、PluginMarketWindow.qml、FolderSettingsWindow.qml、ClockSettingsWindow.qml、Theme.qml、components/（含共享对话框组件 DialogWindow/DialogCard/DialogListBox/DialogActionBar、设置页组件与内置插件 FileWidget.qml / FolderWidget.qml）
└─ tests/                     # Qt Test 单测（tst_*.cpp）
```

## 工作方式（vibe coding 纪律）

- 以 Sprint 为切片推进：Sprint 0 文档地基（已完成）→ Sprint 1 脚手架 → Sprint 2 托盘+主窗口 → Sprint 3 设置/主题/材质 → Sprint 4 多语言 → Sprint 5 性能验收与打包 → Sprint 6 设置改版（左右布局、纯色/毛玻璃、浅色/深色、背景图片、开机启动、材质切换防闪、可选特效）→ Sprint 7/8 桌面插件与内存优化 → Sprint 9 外部拖入与文件夹列表/设置 → Sprint 10/11 SDK 门面与共享时间源 → Sprint 12 时钟走时 → Sprint 13 时钟时区、自定义名称与翻页/表盘样式 → Sprint 14 主窗口无标题栏全窗面板、动态多桌面页（有插件页数 + 1 末尾空页）、底部圆点指示与空白区滑动循环切页 → Sprint 15 文件插件拖入文件夹移动真实文件（不建容器）→ Sprint 16 数据目录设置、标题栏插件仅标题栏拖动、文件夹列表文件拖出到 `<数据目录>/desktop` → Sprint 17 文件拖入文件夹同名自动重命名（与列表拖出共用移动实现）、文件夹列表文件与子文件夹条目选择及双击调用系统默认程序打开 → Sprint 18 文件夹列表条目悬停淡入淡出、延迟信息提示（文件名/修改时间/大小，子文件夹大小显示 `—`）→ Sprint 19 文件夹列表文件条目拖入另一个文件夹插件移动真实文件、文件/文件夹插件卡片与列表条目系统右键菜单（Windows 原生资源管理器菜单，macOS/Linux 降级菜单）、菜单关闭后刷新列表并移除失效插件 → Sprint 20 文件夹设置排序方式（按文件名升序 / 按修改日期降序）与显示方式（列表 / 网格）、筛选标题冒号与移除底部提示、共享设置对话框 560×560 紧凑尺寸、文件夹网格条目改为 72×84 纵向两行名称卡片 → Sprint 21 主窗口启动即固定铺满主显示器工作区并置于桌面底层（覆盖原桌面壁纸与图标）、不可移动缩放、主屏工作区变化自动贴合；Windows 平台层将主窗口设为工具窗口以移除任务栏图标与 Alt+Tab 条目 → Sprint 22 主窗口免疫系统"显示桌面"（`core/DesktopLayer`：Windows 由原生事件过滤器接管主窗口 Z 序策略——始终紧贴 Z 序最高的可见桌面窗口之上，并用 `SetWinEventHook` 跟随 explorer 显示桌面时提升的 `WorkerW`；macOS 桌面图标层级 + `Stationary`；Linux X11 `_NET_WM_WINDOW_TYPE_DESKTOP`，Wayland 降级），Win+D / 显示桌面不再隐藏主窗口。
- 每个任务闭环：读相关文档 → 先评估并复用现有组件/基类/服务（公共部分先抽离） → 最小改动实现 → **先询问用户是否继续下一步** → 构建 + 实际运行冒烟 → 回写文档 → 小结（改了什么、如何验证）。**未实际构建/运行验证的内容不得声称完成。**
- 冒烟以 `docs/PRD.md` 验收用例（AC-01 ~ AC-40）和 `docs/TESTING.md` 清单为准。
- 提交使用 Conventional Commits（`feat` / `fix` / `docs` / `perf` / `refactor` / `chore` / `test`），一次提交只做一件事。

## 已知陷阱

- **Win10 没有 Mica，且 AcrylicBlurBehind 拖动发滞**：毛玻璃在 Win10 用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_BLURBEHIND`（GradientColor `0x01000000` 仅启用背景模糊）+ QML 着色层；不要换用 `ACCENT_ENABLE_ACRYLICBLURBEHIND`，它在拖动窗口时逐帧重算模糊，实测明显卡顿。Win11 22H2+ 用 `DWMWA_SYSTEMBACKDROP_TYPE` 的 `TransientWindow`。**拖动/缩放期间不得关闭或重建原生模糊**（即使使用 `BlurBehind` 也要保持开启，保证拖动全程有真实毛玻璃）且 `GlassSurface` 始终保留 `alphaFrosted` 半透明着色，不得切为不透明（否则毛玻璃失效变纯色）。拖动/缩放必须走 `BaseWindow.startWindowMove()/startResize()` → `WindowManager.beginWindowMove/endWindowMove`，立即置 `windowMoving=true` 暂停 `EffectLayer` 动画（覆盖 Windows 阻塞式移动循环收不到 x/y 事件的问题），结束 200 ms 去抖后清除恢复特效；不得绕过 `startWindowMove`/`startResize` 直接调用 `startSystemMove`/`startSystemResize`。
- **禁止动画与轮询（默认）**：应用默认不使用任何 QML 动画（曾因液态玻璃循环高光扫过导致设置窗口静置 CPU ≈7%，液态玻璃已整体移除）；唯一白名单是外观页“特效”开启后的 `src/ui/components/EffectLayer.qml`（极光 / 星空，默认 `none` 不实例化任何动画对象，窗口隐藏、最小化或非活动时暂停）、时钟模板 `ClockWidget.qml` 的数字翻页（仅数字值变化时单次约 200 ms `Rotation.angle` 动画，初始加载不播放、无循环/Timer）、桌面 `DesktopSurface.qml` 的拖动切页/回弹动画（空白区拖动时直接更新 `pageOffset` 跟手平移、不运行动画；松手超过阈值后单个 `NumberAnimation` 按阶段复用播放滑出/滑入两段各 160 ms，未超过阈值播放单段 160 ms 回弹，滑出结束调用 `setCurrentPage` 切页，无 `Timer`/循环，释放后动画期间禁用切页与插件交互）与 `FolderWidget.qml` 条目悬停覆盖层（仅未选中条目在鼠标进入/离开时对 `opacity` 做单次约 120 ms 淡入淡出，选中态静态，不循环、不用 Timer、不动尺寸）。不要引入 `Timer` 轮询或白名单之外的持续重绘；QML `Timer` 尽量少用而非绝对禁止，仅允许事件驱动的单次延时（`repeat: false`、离开/结束/隐藏即 `stop()`，如 `EffectLayer.qml` 拖动去抖 250 ms 与 `DesktopSurface.qml` 文件夹条目悬停提示延时 500 ms），并在 `docs/PERFORMANCE.md` 登记。**时钟走时**：使用 C++ `deskSDK.sys` 共享时间源（`Q_PROPERTY currentDateTime` + `watchTime()`/`unwatchTime()`），仅在存在订阅时懒创建单个按秒边界对齐的单次 `QTimer`（`Qt::PreciseTimer`，每次触发后重新对齐下一周期），最后一个订阅退订即 `stop()`，未订阅不创建；QML 插件尽量不使用 `Timer`（确需单次事件驱动延时须登记并即时停止，禁止轮询/循环），除数字翻页数字值变化触发的短时翻页动画外禁止其它动画，只绑定 `currentDateTime` 并通过 `DesktopItem` 注入的可选 `hostVisible`（`hostContentVisible`：可见窗口且非最小化/隐藏且未折叠/容器折叠）控制订阅，隐藏/最小化/折叠/销毁立即退订。**多时区与样式**：`QDateTime` 转为 JS `Date` 时始终按本地时区表现，插件 QML 必须调用 `deskSDK.sys.timeZoneNow(id)` 获取各时区的年月日时分秒/星期/偏移快照再渲染（空串=系统当前本地 UTC 偏移对应的固定偏移 ID，显式 ID 仅接受目录内规范 `UTC`/`UTC±HH:MM`，城市/`Etc/*`/非规范 ID 返回错误；`weekday` 0=Sunday 与 JS `getDay()` 一致；固定偏移无夏令时）；共享时区目录由 `src/core/TimeZoneCatalog` 集中维护（仅 `UTC` 与 `-12:00` 到 `+14:00` 每 15 分钟一档共 105 项，零偏移规范 ID 为 `UTC`，按偏移升序，不枚举 `QTimeZone::availableTimeZoneIds()` 系统时区库），`AppSettings` 与 `DeskSdkSys` 复用；`availableTimeZones()` 仅在时钟设置对话框创建时调用一次且不缓存；全局样式/时区列表/时区自定义名称映射由宿主经 `DesktopItem` 可选注入 `clockStyle`/`clockTimeZones`/`clockTimeZoneNames`（绑定 `AppSettings.clockStyle`/`AppSettings.clockTimeZones`/`AppSettings.clockTimeZoneNames`，插件不得直接访问宿主单例）；名称按全局映射解析，未设置/空名称回退 UTC/UTC 偏移时区 ID（仅按 UTC/UTC 偏移时区 ID 展示与搜索）；时钟设置对话框采用本地草稿，时区行固定单行高 `Theme.space6`，已选时区行右侧同行显示别名输入框；时钟设置与文件夹设置复用共享 `DialogActionBar`（取消/确定），点击“确定”时顺序调用既有 `AppSettings` setter 应用草稿（先增后减时区、逐项 diff 名称、写样式），取消/关闭丢弃草稿；数字样式为翻页卡（上下半卡 + 中缝 + 裁切数字；仅数字值变化时播放单次短时翻页动画，无 `Timer`/循环），多时区数字与表盘均使用固定数量 `Repeater`（`model: zoneEntries.length`，避免每秒重建 delegate）与自动换行 `Grid` + `Flickable` 滚轮滚动，表盘为静态 QML 图元 + `rotation` 绑定（禁止 `Canvas`/动画）。
- **特效拖动卡顿**：设置窗口打开时它是活动窗口，特效动画会持续重绘，叠加活动窗口拖动会造成卡顿（主窗口在此时非活动反而暂停）。拖动/缩放由 `BaseWindow.startWindowMove()/startResize()` 通知 `WindowManager` 置 `windowMoving=true`，`EffectLayer.hostMoving` 直接暂停动画（覆盖 Windows 阻塞式系统移动循环期间收不到 x/y 事件的场景）；`EffectLayer.qml` 仍保留宿主窗口 `x`/`y` 变化监听与单个 250 ms 单次 Timer 去抖作为回退，拖动结束后从原进度继续（不重头开始）；该单次去抖 Timer 不是轮询（已登记在 `docs/PERFORMANCE.md`）。
- **材质切换防闪**：切换材质不能同时改 QML 着色 alpha 与原生毛玻璃开关。开启毛玻璃时先开原生（QML 保持不透明）再延迟 60ms 切 QML alpha；关闭毛玻璃时先让 QML 恢复不透明再延迟 60ms 关原生。`MaterialBackend::applyToWindow(window, theme, material)` 显式接收目标材质，便于两阶段过渡；瞬切时用 `QTimer::singleShot`/单次定时器，不要用轮询。
- **QML_SINGLETON 搭配静态 `create()` 的陷阱**：C++ 单例若可默认构造（包括构造函数带默认参数导致可无参调用），QML 引擎会直接默认构造而绕过 `create()`，产生第二个实例，QML 绑定收不到 C++ 服务实例的信号（Sprint 4 在 `AppSettings` 上踩过）。所有由 C++ 持有的 QML 单例（`AppSettings`、`ThemeManager`、`MaterialBackend`、`LanguageManager`、`WindowManager`、`DesktopLayout`、`DeskSDK`）构造函数不得带使其可默认构造的默认参数（`DeskSDK` 构造函数必须显式传入 `parent`）。
- **deskSDK 注入时序与模块所有权**：`DeskSDK` 单例由 `AppController` 构造并持有，必须在 `WindowManager` 构造（加载主窗口 QML）之前设置到 `QQmlEngine::rootContext()`（`setContextProperty("deskSDK", sdk)`），否则插件 QML 访问 `deskSDK` 为 undefined；退出时顺序相反：`AppController` 析构必须先 `delete m_windowManager` 销毁全部窗口/插件 QML，再由 QObject 基类销毁 `DeskSDK`，避免根上下文 `deskSDK` 先变空导致退出阶段绑定与 `Component.onDestruction` 报 `Cannot read property 'sys' of null`；插件 QML 对 `deskSDK` 的绑定与退订仍须判空（`typeof deskSDK !== "undefined" && deskSDK`）。四个子模块 `sys`/`file`/`net`/`db` 以 `DeskSDK` 为父对象创建、声明 `QML_ANONYMOUS`，不单独注册 QML 单例。SDK 同步文件 API 只处理小数据并设上限；`net` 的 `QNetworkAccessManager` 与 `db` 的 SQLite 连接必须懒创建，`net` 超时用 `setTransferTimeout` 不得自建轮询 `Timer`；错误文案走 `tr()` 并需 `lupdate` 同步译文；所有插件 C++/系统调用统一收敛到 `deskSDK`，禁止绕过。
- **Linux 输出名与 QML 模块目录冲突**：`qt_add_qml_module` 已指定独立 `OUTPUT_DIRECTORY`（`TeakDesk_qml_module`），否则 Linux 上无 `.exe` 后缀的 `TeakDesk` 可执行文件会与默认模块目录同名导致链接失败。
- **Linux**：无通用原生背景模糊协议；托盘依赖桌面环境（GNOME 需 AppIndicator 扩展）；无合成器时毛玻璃退化为纯色；开机自启写 `~/.config/autostart/teakdesk.desktop`。
- **macOS**：托盘点击默认由系统弹菜单，双击行为需真机验证，菜单里提供"设置…"兜底；`.mm` 文件本机（Windows）无法编译，由 CI 验证；开机自启写 LaunchAgent plist。
- **设置窗口、文件夹设置对话框与时钟设置对话框关闭即销毁**（可节省内存），不要改成长期隐藏驻留；主窗口关闭只是隐藏。
- **插件市场弹窗关闭即销毁**（同样节省内存），入口在托盘"插件市场"；模板插件为 `plugin-templates/<id>/` 下的 QML 脚本插件模板（`plugin.json` 清单 + QML 脚本 + 可选图片/图标，仅 `weather`/`clock`/`container`），不再构建/加载动态库；`file`/`folder` 为内置插件（元数据内置于 `PluginRegistry`，QML 位于 `src/ui/components/` 并经 qrc 加载，不复制实例、不写 `instanceId`，残留同名模板/实例目录忽略）。`PluginRegistry` 扫描模板目录供市场展示（市场过滤 `isContainer`），并按用户插件目录管理模板已安装实例（每个实例是模板目录的完整副本，目录名 `<id>-<8位hex>` 唯一）。**只有点击"添加"（模板插件）、自动创建容器或旧数据迁移时才复制模板生成实例并写入 `desktop.json`（模板条目记录 `pluginId` + `instanceId`）**；删除模板插件时同步删除对应实例目录；未引用的模板不复制。市场弹窗关闭即销毁；`DesktopLayout` 负责模型、尺寸/位置持久化与 `DesktopResize` 约束调用，`DesktopSnap` 为纯函数（8px 阈值；相邻组件边对边与桌面边界吸附均留 `kGap = 8px`；同边/中线对齐精确）；QML 只做热区、坐标映射与绘制，拖拽/缩放仅在松手写盘，禁止动画/轮询/每帧写盘，不引入网络请求。
- **模板、内置插件与实例路径**：根项目构建把 `plugin-templates/`（三个模板）复制到 `build/<preset>/plugin-templates/`；应用默认在可执行文件同级 `plugin-templates/` 查找（macOS bundle 另查 `Contents/PlugIns/plugin-templates` 与开发构建上级目录，Linux 另查 `../lib/teakdesk/plugin-templates`）；用户插件目录默认为 `QStandardPaths::AppDataLocation/plugins/`。测试通过编译宏 `TEAKDESK_TEST_TEMPLATE_DIR` 显式传入构建目录下的 `plugin-templates/`，用户插件目录默认落在测试临时 `desktop.json` 同级的 `plugins/` 下以保证隔离。旧版 `desktop.json` 中缺少 `instanceId` 的模板条目在加载时自动从模板复制生成实例并回写 `instanceId`。内置 `file`/`folder` 的 `widgetSource` 为 qrc URL（`qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml` / `FolderWidget.qml`），模板插件为实例脚本本地文件 URL；插件 QML 通过 `import TeakDesk` 使用宿主导出的 `PluginPlaceholder` 与 `Theme` 令牌，禁止引入额外 Qt 模块或平台 API。
- **文件拖入文件夹的拦截边界**：`DesktopLayout::finishItemDrop` / `finishChildDrag` 对 `file` 条目在防重叠/重排/建容器之前调用 `findFolderDropTarget`，仅匹配主目录 `path` 非空的 `folder`（顶层或未折叠容器子项）且落点深度重叠 >24px，多个命中取深度最大；移动复用共享 `moveFileToDirectory`（先校验源/目标，已在目标目录视为成功，同名冲突经 `uniqueDestinationPath` 自动重命名为 `name (1).ext`/`name (2).ext` 且不覆盖既有文件；优先 `QFile::rename`，失败回退 `QFile::copy` 后 `QFile::remove` 源，删除源失败清理副本并失败；不读取文件内容）；失败时顶层恢复到拖动前 `dragOrigin`、子项保持原槽位，绝不回退到容器创建流程；未绑定路径的文件夹（例如 `addPlugin("folder")` 或旧数据）不触发该拦截，保持原有重排/容器测试语义；子项成功移除后必须调用 `normalizeContainerAfterRemoval`，成功移动后清空 `m_folderEntriesCache` 并以结构重置通知模型。
- **数据目录与文件夹条目拖出/拖入**：`storage/dataDirectory` 为固定设置键，读写统一经 `AppSettings`（`file://` 转本地路径、空/相对/非本地 URL 回退 `QStandardPaths::AppDataLocation`、`QDir::cleanPath`），仅值变化写盘并发 `dataDirectoryChanged()`；不迁移既有 `settings.ini`/`desktop.json`/插件实例目录；`AppController` 启动时把 `dataDirectory()` 注入 `DesktopLayout::setDataDirectory` 并连接后续变更，`DeskSDK(this, m_settings)` 注入 `AppSettings` 使 `deskSDK.sys.dataDir` 动态跟随并发出 `dataDirChanged()`（为空/未注入回退 `defaultDataDirectory()`）。文件夹列表条目为 `{name, iconSource, path, isDir, modifiedMs, sizeBytes}`（`path`/`isDir`/`modifiedMs`/`sizeBytes` 不持久化）；`FolderWidget` 仅文件条目在移动超过 `Theme.space2` 后发 `entryDragStarted/Moved/Ended`，`DesktopItem` 映射画布坐标维护 `DesktopSurface` 静态预览（无动画/`Timer`），松手在文件夹外调用 `dropFolderEntry(row, childIndex, path, x, y, viewportW, viewportH)`：校验当前条目为文件、目标未折叠且落点在源文件夹外；先查找落点矩形包含落点的另一个已绑定主目录文件夹插件（顶层或未折叠容器子项，跳过源文件夹自身，多个命中取上层）：命中则用共享 `moveFileToDirectory(sourcePath, targetFolderPath, false, &destination)` 移入目标主目录（同名自动重命名、不覆盖，失败直接返回 false 不改源、不回退 desktop、不建插件），成功调用 `refreshFolderEntries()` 清空缓存并向 folder 行发 `FolderEntriesRole`、含文件夹子项的容器行发 `ChildrenRole` `dataChanged`，不写盘；未命中文件夹时 `moveFileToDesktopDirectory` 懒创建 `<dataDir>/desktop`、同目录视为无需移动、共享 `moveFileToDirectory` + `uniqueDestinationPath` 生成 `name (1).ext` 等不覆盖同名，优先 `QFile::rename`，失败回退 `QFile::copy` 后删除源（删除源失败清理副本并失败）；成功后清空 `m_folderEntriesCache`、用与 `dropUrls` 共享的 `placeNewItem` 在落点创建内置 `file` 顶层插件（无 `instanceId`）并结构重置写盘；失败不改模型不写盘；子文件夹、折叠项、拖回文件夹内或取消均拒绝。
- **系统右键菜单平台边界**：`DesktopLayout` 只负责校验目标并发出 `pluginContextMenuRequested(path, row, childIndex)` / `folderEntriesContextMenuRequested(paths)` 信号，`AppController` 调用 `core/ShellContextMenu::show(QWindow*, paths)` 同步弹出菜单并在返回后调用 `finishPluginContextMenu` / `refreshFolderEntries`；原生 Windows Shell API 只能写在 `src/platform/win/WinShellContextMenu.cpp`，macOS/Linux 在各自 platform 目录调用共享 `ShellContextMenu::showFallback`（Qt `QMenu`：打开/在文件夹中显示/复制路径，文案走 `QCoreApplication::translate`，`lupdate` 同步）。Windows 实现须：同父目录多选走 `SHBindToParent` 得到父 `IShellFolder` + 各 PIDL 的 `ILFindLastID` 调 `GetUIObjectOf`，跨父目录走 `SHGetDesktopFolder` 的 `GetUIObjectOf` 完整 PIDL；`IContextMenu2/3` 消息经 `QAbstractNativeEventFilter` 转发 `WM_INITMENUPOPUP`/`WM_DRAWITEM`/`WM_MEASUREITEM`/`WM_MENUCHAR`，仅在 `TrackPopupMenuEx` 期间安装、`InvokeCommand` 前移除；坐标用原生 `GetCursorPos`（不要用 QML 逻辑坐标），弹出前 `SetForegroundWindow`、结束后 `PostMessage(WM_NULL)`，菜单/COM/PIDL 必须释放；不得在 QML 引入 `QtQuick.Controls` 或自绘插件右键菜单。菜单关闭后 `finishPluginContextMenu(row, childIndex, path)` 仅在模型位置仍匹配目标路径且该路径已不存在或类型不符时调用 `removeItem` / `removeChild`（容器归一化、写盘），随后统一 `refreshFolderEntries()`；列表条目右键由 `FolderWidget` 维护选择（右键已选中保持集合，右键未选中改为单选再弹菜单），不新增 `Timer`/动画。
- **文件夹列表条目选择与双击打开**：`FolderWidget` 以本地 `selectedPaths`/`selectionAnchorPath` 维护选中状态（不写 `desktop.json`，`entries` 变化剔除失效路径，组件重建/缩回紧凑态重置）；文件与子文件夹条目均可选，左键按下按无修饰/Ctrl/Shift/Ctrl+Shift 更新选择，点击空白清除，选中显示 `Theme.bgSurfaceActive` + 1px `Theme.borderSelected`（静态无动画）；双击发 `entryOpenRequested(path)`，`DesktopItem` 调 `DesktopLayout::openFolderEntry(row, childIndex, path)`，C++ 复用目标/条目校验（目标未折叠、条目仍在当前列表且文件系统存在，文件/子文件夹均可）后发 `folderEntryOpenRequested(path)`，`AppController` 用 `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` 调起系统默认程序（文件默认应用、子文件夹文件管理器）；校验失败静默不动作、不写盘、不读文件内容；拖出仍只允许 `isDir=false` 且仅拖当前按下条目，子文件夹不参与拖出。右键按下未选中条目时先将 `selectedPaths` 改为仅该条目并更新锚点，右键已选中条目保持原选中集合；右键释放（`onClicked` 右键）发 `entryContextMenuRequested(selectedPaths)`；列表空白右键发 `backgroundContextMenuRequested()`；条目 `MouseArea` 接受左右键并用独立左键按下标记保证右键不启动拖拽。
- **文件夹列表条目悬停与延迟提示**：`FolderWidget` 条目 `MouseArea` 开启 `hoverEnabled`；未选中条目悬停覆盖层显示 `Theme.bgSurfaceHover` + 1px `Theme.borderSubtle`，`opacity` 以 `Theme.folderEntryHoverDuration`（120 ms）`Easing.OutCubic` 单次淡入淡出（仅 `FolderWidget.qml` 动画白名单例外；选中态保持 `bgSurfaceActive` + `borderSelected` 静态；不对 `width`/`height`/`Layout` 做动画、不循环/不用 Timer）。条目元数据由 `folderEntriesFor` 从已有 `QFileInfo` 补充 `modifiedMs` 与 `sizeBytes`（子文件夹 `-1`，不额外遍历/不读内容/不监听外部修改，随条目缓存刷新）；悬停时 `FolderWidget` 发 `entryHoverStarted(...)`/`entryHoverMoved(...)`/`entryHoverEnded()`，`DesktopItem` 映射画布坐标并调用 `DesktopSurface` 的 `showEntryHover`/`moveEntryHover`/`hideEntryHover`；`DesktopSurface.qml` 内**单个**单次 `Timer`（`repeat: false`、`interval: Theme.folderTooltipDelay`=500 ms、仅悬停等待期间运行）到时在画布 `z: 30` 显示非交互提示（`enabled: false`，`bgSurface` + 1px `borderStrong`、`radiusMd`，文件名单行省略 + 修改时间 `yyyy-MM-dd HH:mm` + 大小自动 B/KB/MB/GB，子文件夹 `—`），显示在鼠标指针右下方（水平/垂直偏移 `space2`，随指针在条目内移动实时更新；右侧超出画布时夹取、底部空间不足时翻到指针上方并在画布内夹取）；离开条目、开始拖拽、滚动、折叠、切页、窗口隐藏或组件销毁立即隐藏并 `stop()`，不是轮询；`Theme` 令牌 `folderEntryHoverDuration`/`folderTooltipDelay`/`folderTooltipMaxWidth` 必须集中维护，不硬编码。
- **标题栏拖动边界**：`DesktopItem.dragArea` 在 `titleBarVisible=true` 时高度仅为 `Theme.pluginHeader`（仅标题栏空白区域可拖动），无标题栏的文件插件与 96×96 紧凑图标态文件夹保持整卡高度；标题栏按钮由 `PluginTitleBar`（`z:3`）覆盖优先消费点击，容器仍仅 `headerDrag` 标题栏空白区拖动；文件夹列表内容区滚轮由 `FolderWidget` 条目/热区处理，不依赖整卡 `dragArea`。
- **QML delegate 与 `required property`**：独立组件（如 `DesktopItem.qml`）作为 `Repeater` delegate 时，若根对象把 `pluginId`/`itemX` 等声明为 `required property`，QML 不再向绑定注入 `model` / `index` 上下文导致角色取值为空；应使用普通属性并在 delegate 中显式绑定 `model.xxx` / `index`（或完全采用内联 delegate 并直接声明角色 required 属性）。
- **背景图片内存**：主窗口背景 `Image` 必须保留 `sourceSize` 绑定窗口尺寸，避免 4K 大图原尺寸解码常驻（会突破性能预算）。
- **插件 delegate 与 `required property`**：桌面组件 delegate 仍通过显式属性绑定模型角色；`DesktopResizeHandle` 作为子组件只调用宿主 `DesktopItem` 暴露的函数，不直接读写模型。窗口与桌面组件缩放热区统一使用 `Theme.resizeEdge`（6px）与 `Theme.resizeCorner`（12px）令牌（`BaseWindow.qml` 与 `DesktopItem.qml` 共用）。
- **防重叠与容器（松手处理）**：`DesktopPlacement` 为纯函数（重叠深度 `min(横向, 纵向)`、24px 阈值、8px 弹开间距、自动换行网格、视口夹取）；`DesktopLayout` 只在顶层拖动松手 `finishItemDrop` 时处理重叠：深度 ≤24px 弹开留 8px，>24px 创建/吸收到容器，容器不嵌套；**自动创建容器只收纳触发创建的两个插件，新容器若与其它顶层项重叠，保持新容器位置并调用 `resolveNewContainerOverlaps` 把重叠的其它顶层项按 8px 间距弹开，不得把其它重叠插件吸收进容器**；已有容器增容后继续与顶层项弹开。**容器插件不可从插件市场添加**：`availablePlugins()` 过滤 `isContainer` 插件（Registry 仍扫描清单供自动创建使用），`addPlugin("container")` 必须拒绝且不加载/不写盘。**不足两个子项的容器即删除**：容器仅剩一个子项时移除容器并把剩余子项恢复为顶层普通插件并移动到容器原左上角位置（为空则直接移除），结构重置；加载时跳过空容器、单子项容器析构为顶层（位置取容器原左上角）且不加载容器插件库，保存时不写不足两个子项的容器。**容器内重排**：`finishChildDrag` 中心落在容器内时按子项中心到现有槽位中心最近距离确定目标槽位，移动 `children` 顺序、`relayout`、发容器行 `ChildrenRole` `dataChanged` 并保存；中心在容器外则脱离为顶层并参与防重叠（若容器因此只剩一个子项则删除容器并把剩余子项恢复为顶层、移动到容器原左上角位置）。`desktop.json` 写 `version: 2`，读取仍兼容 `version: 1`，容器宽高由子项推导不持久化。容器令牌 `Theme.containerHeader/Padding/Gap`（24/8/8）必须与 `DesktopLayout` C++ 容器常量一致；`DesktopSurface` 的 delegate 用 `Loader` 按 `isContainer` 选择 `DesktopItem`/`DesktopContainer`，容器子项通过 `ListModel` 原地 `set` 同步 `children` 角色（数量不变不重建 delegate，重排时逐项更新内容与位置），`DesktopItem` 子项以 `containerRow >= 0` 标识，容器无缩放手柄、不可手动缩放。
