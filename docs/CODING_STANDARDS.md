# CODING_STANDARDS — 编码规范

## 1. 通用

- 文件编码 UTF-8（无 BOM），换行 LF，文件末尾保留一个换行。
- 缩进统一 4 空格；行宽建议 ≤ 120 字符。
- **必要中文注释**：重要代码段与重要函数必须写必要的中文注释，解释设计意图、业务约束、不变量、算法思路或“为什么这样做”，避免阅读者只看到实现却不知道边界条件；不写变更日志式注释（“added for Sprint 3”），也不逐行翻译显而易见的代码（如 `i++`）。重点覆盖：模块/类职责与生命周期、公开接口契约、布局/吸附/防重叠/容器算法、持久化与兼容降级、平台适配与材质切换时序、QML 复杂状态绑定与交互热区、i18n/单例注册等非直观陷阱。新增或修改代码时同步补充/更新对应注释；现有重要代码缺失时一并补齐。
- 代码标识符用英文；文档、提交信息（描述部分）用中文。
- **复用优先**：动手前先检索现有组件、基类、纯函数、`Theme` 令牌与 C++ 服务，能复用就不新建；同类窗口壳、标题栏、材质/背景/特效层、设置行等公共结构必须抽成共享 QML 基类或组件（如 `BaseWindow.qml`），调用方只声明差异（属性、信号、参数）；同一逻辑、映射、样式或布局不得在多个文件复制粘贴，重复出现时先抽取再实现。复用不等于过度抽象：只在存在真实公共部分时抽离，不为假设的未来需求预建抽象。

## 2. C++20 规范

### 2.1 文件与命名

| 对象 | 规则 | 示例 |
|---|---|---|
| 文件 | 与主类同名，`.h` + `.cpp`（平台层 `.mm`） | `AppSettings.h` / `AppSettings.cpp` |
| 头文件保护 | 一律 `#pragma once` | |
| 类型（类/结构体/枚举） | PascalCase | `MaterialBackend`、`EffectiveMaterial` |
| 函数 / 局部变量 / 参数 | camelCase | `resolveMaterial()`、`effectiveTheme` |
| 成员变量 | `m_` + camelCase | `m_mainWindow` |
| 静态常量 | `k` + PascalCase | `kDefaultWidth` |
| 枚举值 | PascalCase，`enum class` | `EffectiveMaterial::Frosted` |
| 信号 | 属性变化 `<prop>Changed`；动作请求 `xxxRequested` | `mainVisibleChanged`、`settingsRequested` |
| 槽 | 动词短语；私有槽 `on` + 信号名（连接处 lambda 优先） | |

- include 顺序：自身头文件 → Qt 头文件 → 标准库；能用前向声明就不 include。
- 不使用 `using namespace`（源文件中如需可限定在函数内）。

### 2.2 Qt 惯用法

- QObject 派生类首行 `Q_OBJECT`。
- 所有 `Q_PROPERTY` 必须带 `NOTIFY` 信号（除真正的常量属性），`READ` 返回 `const` 引用或值。
- 语法统一用 `signals:` / `slots:` / `emit` / `Q_SIGNAL` 以外的标准关键字（即：`signals:`、`slots:`、`emit`）。
- 对 QML 暴露的 C++ 类型：`QML_ELEMENT`（单例用 `QML_SINGLETON`），仅暴露架构文档登记过的接口。
- 字符串字面量用 `QStringLiteral` / `QLatin1StringView`；用户可见文案用 `tr()` / `QCoreApplication::translate()`。
- 枚举跨 QML 使用时用 `Q_ENUM`。
- 纯函数（`resolveTheme`、`resolveLanguage`、`resolveMaterial`）声明为 `static`，不依赖任何全局/成员状态，便于单测。

### 2.3 内存与资源

- QObject 一律父子所有权；非 QObject 用值语义或 `std::unique_ptr`。
- 禁止裸 `delete`（对象销毁用 `deleteLater()` 或 `QScopedPointer`/`std::unique_ptr` 的自定义 deleter）。
- 禁止全局单例宏；需要共享的服务由 `AppController` 持有并注入/注册到 QML。
- 窗口销毁必须走 `WindowManager`，其他模块不直接 `delete` 窗口。

### 2.4 禁止事项

- 以异常做控制流；捕获后静默吞掉。
- 阻塞 GUI 线程（同步网络、大文件 IO、长耗时计算）。
- 在 `src/platform/` 之外包含平台头文件或调用平台 API（`windows.h`、`AppKit` 等）。
- 引入架构与技术栈文档之外的 Qt 模块或第三方库。
- 轮询定时器（包括"状态检查"类 `QTimer`、`QTRY_*` 之外的循环等待）；仅允许事件驱动的单次定时器（`setSingleShot(true)` 或 QML `repeat: false`），用完/离开/隐藏即停并在 `docs/PERFORMANCE.md` 登记（`DeskSdkSys` 共享时间源按订阅懒创建按时间边界对齐单次 `QTimer`；`EffectLayer` 拖动去抖 250 ms；`DesktopSurface` 文件夹条目悬停提示延时 500 ms）。QML `Timer` 尽量少用而非绝对禁止，不得引入常驻或周期性定时器。
- 魔法数字/硬编码文案：重复出现的值必须成为命名常量或令牌。
- 复制粘贴已有实现：同类逻辑、平台判断、状态解析、布局片段应复用现有纯函数/组件或抽取共享助手。

### 2.6 插件规范

- 插件分为 QML 脚本模板与内置插件：模板目录 `plugin-templates/<id>/`（`<id>` 与 `plugin.json` 的 `id` 一致，仅 `weather`/`clock`/`container`），每个目录含 `plugin.json` 清单、入口 QML 脚本（`script` 指定的相对路径）与可选图片/图标；`file`/`folder` 为内置插件，元数据内置于 `PluginRegistry::buildBuiltins()`，界面 QML 位于 `src/ui/components/FileWidget.qml` / `FolderWidget.qml` 并通过 qrc 加载，不进入模板目录。不再使用独立 CMake 子项目、动态库、`QPluginLoader` 或 `TeakDeskPlugin.h`。
- 清单 `plugin.json` 必填 `id`、`name`、`description`、`translationContext`、`script`、`width`、`height`、`resizable`、`titleBarVisible`；可选 `minWidth`/`minHeight`（默认等于宽高）、`maxWidth`/`maxHeight`（`0` 表示无插件内上限）、`container`（默认 `false`）、`backgroundVisible`（默认 `true`）、`usesFileIcon`（默认 `false`）。`script` 必须为插件目录内存在的相对路径，禁止绝对路径或 `..` 越界；`titleBarVisible` 取 `"always"`、`"never"` 或 `{"whenLargerThan":{"width":N,"height":M}}`（N/M 为正数，任一边超过时显示）；类型或取值非法、目录名与 `id` 不一致时跳过该模板/实例。模板扫描与实例扫描忽略保留 id `file`/`folder` 的残留目录。
- 模板复制与实例生命周期：点击添加（模板插件）、自动创建容器或旧数据迁移时，由 `PluginRegistry::installInstance()` 把模板目录完整递归复制到用户插件目录 `AppDataLocation/plugins/<id>-<8位hex>/`（唯一实例目录，`instanceId` 即目录名）；`desktop.json` 对模板条目同时保存 `pluginId` 与 `instanceId`，模型 `pluginId` 保持模板 id；未引用模板不复制不解析；删除模板条目/子项、容器析构或整体删除后，对不再被引用的实例调用 `removeInstance()` 递归删除目录。内置 `file`/`folder` 不复制实例、不写 `instanceId`，`installInstance` 拒绝内置 id，加载到带非空 `instanceId` 的内置条目视为异常跳过。阶段一不实现脚本热重载。
- 宿主布局按插件元数据/清单声明消费 `titleBarVisible`（按当前宽高判定）、`backgroundVisible`（是否绘制卡片底色/静止边框）与 `usesFileIcon`（是否按 `path` 显示真实文件名与系统图标）；文件/文件夹的阶段一宿主特判仍按内置 `pluginId` 保留。插件 QML 根组件必须暴露 `pluginName`、`titleBarVisible` 与 `iconSource` 属性（可复用 `PluginPlaceholder`，或自绘根组件并复用 `PluginPlaceholder` 作为子项），只允许 `import QtQuick` 与 `import TeakDesk`；不得自行拼装 `image://fileicon` 地址、不得写业务逻辑、硬编码颜色/间距/圆角、引入轮询 `Timer`/网络或平台 API（`Timer` 尽量不用，确需单次事件驱动延时须登记且用完即停），除时钟数字翻页按 `docs/UI_DESIGN.md` 第 6 节例外二允许的单次短时动画外不得引入动画；插件间不得互相引用。**插件 QML 需要 C++ 能力时统一调用 `deskSDK`（`deskSDK.sys` / `deskSDK.file` / `deskSDK.net` / `deskSDK.db`），不得直接访问宿主 C++ 单例，也不得新增绕过 SDK 的 C++ 暴露接口**；调用 SDK 时检查返回结果的 `ok` 字段并处理 `error`。
- 持续更新的插件（如时钟）只能通过 `deskSDK.sys` 共享时间源实现：绑定 `deskSDK.sys.currentDateTime` 显示，按需调用 `watchTime()` 获取订阅 id、调用 `unwatchTime(id)` 退订；禁止轮询 `Timer`/循环，QML 插件尽量不使用 `Timer`（确需单次事件驱动延时须按 `docs/PERFORMANCE.md` 登记并即时 `stop()`）；仅时钟数字翻页按 `docs/UI_DESIGN.md` 第 6 节例外二允许 `FlipDigit` 在数字值变化时运行单次短时 `SequentialAnimation`/`NumberAnimation`，其余插件 QML 禁止动画。插件根组件可声明可选 `hostVisible`（默认 `true`），宿主 `DesktopItem` 加载后若检测到该属性会绑定内容区实际可见性（窗口可见、非最小化/隐藏且未折叠），插件应仅在 `hostVisible` 为真时订阅，并在 `hostVisible` 变化、`Component.onCompleted` 与 `Component.onDestruction` 维护订阅状态。
- 模板与内置插件的英文文案在 `PluginRegistry.cpp` 用 `QT_TRANSLATE_NOOP` 锚点（`ClockPlugin`/`ContainerPlugin`/`FilePlugin`/`FolderPlugin`/`WeatherPlugin` 上下文）提取，运行时经 `QCoreApplication::translate(context, source)` 翻译；模板 QML 与内置 QML 的用户可见文案用 `qsTr()` 并在 `i18n/teakdesk_zh_CN.ts` 维护译文；`lupdate` 命令为 `lupdate src plugin-templates -ts i18n/teakdesk_zh_CN.ts`。

### 2.7 SDK 规范（`src/sdk/`）

- `DeskSDK` 是插件访问宿主 C++ 能力的唯一门面：`QML_ELEMENT` + `QML_SINGLETON` 注册为 `DeskSDK`，同时由 `AppController` 作为 QML 根上下文属性 `deskSDK` 注入（早于主窗口加载）；构造函数必须显式接收 `parent`，不得可默认构造；四个模块 `sys` / `file` / `net` / `db` 为只读 `CONSTANT` 属性、由 `DeskSDK` 持有、声明 `QML_ANONYMOUS`，不单独注册 QML 类型。
- **完整接口注释**：SDK 所有公开类、属性、方法（含重载）、信号与返回字段必须有完整简体中文 Doxygen 注释，说明模块职责、参数类型/含义与约束、返回值键、错误情况、生命周期/线程限制、性能边界与 QML 示例；注释即 SDK 接口文档源，修改行为时同步更新注释与 `docs/ARCHITECTURE.md` 3.3。
- 统一结果约定：除只读属性与 `net.request`/`cancel`/`cancelAll`、`db.isOpen`、`sys.env` 等明确标量返回外，方法返回 `QVariantMap`：`ok`（bool）、`error`（QString，成功为空串）及方法特有字段；失败不抛异常，错误文案用 `tr()` 本地化；路径类参数统一用 `DeskSdkUtils::resolveLocalPath()` 解析（绝对本地路径或 `file://` URL）。
- 性能与生命周期：`net` 的 `QNetworkAccessManager` 与 `db` 的 SQLite 连接首次使用时才创建，析构时中止/关闭；禁止轮询 `Timer`（HTTP 超时用 `QNetworkRequest::setTransferTimeout`）；`sys` 共享时间源仅在有 `watchTime()` 订阅时懒创建单个对齐时间边界的单次 `QTimer`（`setSingleShot(true)`），每次触发后按当前时刻重新对齐下一周期，最后一个订阅退订即 `stop()`，未订阅时不创建；同步文件 API 必须设读写与条目上限；不得在 SDK 内启动后台线程或阻塞写入大文件。
- 复用与边界：公共结果/路径/校验逻辑集中在 `DeskSdkUtils.h`，不得在模块间复制；SDK 只暴露 `docs/ARCHITECTURE.md` 3.3 登记的 `sys`/`file`/`net`/`db` 能力，新增模块或方法须先更新架构与 PRD 文档。

### 2.5 日志

- 按模块声明日志分类：`Q_LOGGING_CATEGORY(lcApp, "teakdesk.app")`、`teakdesk.core`、`teakdesk.platform`。
- 输出用 `qCDebug` / `qCWarning`；不打印用户文件路径以外的敏感信息；MVP 不写日志文件。

## 3. QML 规范

### 3.1 文件与结构

- 文件 PascalCase，与根组件名一致；单文件建议 ≤ 150 行，超出即拆分组件。
- 窗口、页面与复杂控件优先派生共享基类或复用现有组件（如 `MainWindow` / `SettingsWindow` 统一派生 `BaseWindow`，设置项复用 `SettingRow`、`Dropdown`、`SegmentedControl` 等）；同一窗口公共区域（背景、材质、标题栏、特效层）只在基类中维护一份，子类通过属性/信号定制差异。
- 根节点可访问性/子元素默认属性明确；对外暴露的属性用 `required property` 或带默认值的 `property`，组件间不通过既成事实的 `id` 互相访问。
- `id` 用小驼峰（`titleBar`、`themeCard`）。
- 元素顺序：属性 → 子元素 → 信号处理器。

### 3.2 导入

只允许：

```qml
import QtQuick
import QtQuick.Layouts
import TeakDesk                   // C++ 注册类型与 Theme 单例
```

不引入 `QtQuick.Controls`（含 `.Basic` 等样式）：`Dropdown` 等浮层使用纯 `QtQuick` 图元自绘（打开时动态挂到 `Window.contentItem`）；禁止 `QtQuick.Window` 的重复导入（`Window` 在 `QtQuick` 中可用）。

### 3.3 禁止事项

- 在 QML 中写业务逻辑、文件/网络 I/O、状态机；复杂 JavaScript（函数 > 15 行，或含多分支业务判断）一律移到 C++。
- 硬编码颜色、字号、间距、圆角——必须使用 `Theme.xxx` 令牌（窗口与桌面组件缩放热区共用 `Theme.resizeEdge` / `Theme.resizeCorner`）。
- 轮询 `Timer`；白名单之外的 QML 动画（含隐式 `Layout` 尺寸动画）；对 `width`/`height`/`x`/`y` 做动画（仅 `EffectLayer.qml`、时钟数字翻页、`DesktopSurface.qml` 切页/回弹滑动与 `FolderWidget.qml` 条目悬停透明淡入淡出按 `docs/UI_DESIGN.md` 第 6 节例外执行）。QML `Timer` 尽量少用，仅允许事件驱动的单次延时并按 `docs/PERFORMANCE.md` 登记；需要持续更新时间等能力时使用 `deskSDK.sys` 共享时间源。
- 用命令式赋值覆盖本应绑定驱动的属性（必要时用 `Binding` 或重算绑定）。
- 复制粘贴另一窗口或组件的同类 QML 实现；公共部分应上移到共享基类/组件，通过属性或信号定制差异。

### 3.4 绑定与性能

- 优先属性绑定表达派生状态；`Connections` 处理 C++ 信号到 UI 的转发。
- 默认不使用动画或持续重绘；窗口隐藏时不进行任何渲染（例外：`EffectLayer`、时钟数字翻页、桌面切页/回弹滑动与文件夹条目悬停淡入淡出各自的单次短时动画，静止时无持续重绘）。
- 列表/重复委托仅用于小型选项列表（下拉/分段），不用于大数据集；新增数据列表前须先过 `docs/PERFORMANCE.md` 评审。
- 每个 QML 文件只承担一件事；禁止使用 `MultiEffect`/`ShaderEffect`/`ShaderEffectSource`，禁止对窗口做实时模糊。

## 4. i18n 规范

- 源语言：英文；译文：简体中文（`i18n/teakdesk_zh_CN.ts`）。
- QML 用 `qsTr("...")`（上下文自动为文件名）；C++ 用 `tr()`（上下文为类名）。
- 完整句子 + 占位符（`%1`、复数 `%n`），禁止 `tr("A") + tr("B")` 式拼接。
- 枚举→文案的映射在代码中集中处理，不在多个文件重复书写同一文案；新增/修改文案的同一提交内运行 `lupdate src plugin-templates -ts i18n/teakdesk_zh_CN.ts` 并填写译文（模板清单与内置插件名称/描述位于 `PluginRegistry.cpp` 的 `QT_TRANSLATE_NOOP` 锚点，翻译上下文必须对应）。
- 菜单等 C++ 持有文案的场景，必须提供 `retranslate()` 并在 `LanguageManager::languageChanged` 时调用。
- 设置窗口内选项文案与托盘菜单、窗口标题、占位文案全部纳入翻译，不允许硬编码中文或英文。

## 5. 资源规范

- `assets/icons/`：应用图标 PNG（`app_16/32/64/256.png`）与 `app.ico`；`assets/tray/`：托盘 PNG 与 macOS 模板图（`tray_16.png`、`trayTemplate@2x.png`）。命名 `snake_case`；macOS `@2x` 后缀按平台惯例保留。
- 不引入 `Qt6::Svg`：界面控制图形用 QML 图元按令牌绘制（见 `docs/UI_DESIGN.md` 第 7 节），不新增 SVG 图标资源；如确需改变，先更新 `docs/TECH_STACK.md` 与 `docs/UI_DESIGN.md`。
- 静态资源用 `qt_add_resources` 以 `PREFIX "/assets"` 打包，运行时统一通过 `:/assets/...` 或 `qrc:/assets/...` 引用，不读散落外部文件。
- 不打包字体、不引入位图装饰；新增/调整图标资源须同步 `docs/UI_DESIGN.md` 第 7 节清单。

## 6. 提交规范

- Conventional Commits：`feat(app): ...`、`fix(ui): ...`、`docs: ...`、`perf: ...`、`refactor: ...`、`chore: ...`、`test: ...`。
- 一次提交只做一件事；不提交 `build/`、用户配置、`*.user`。
- 涉及行为/约定变化的提交，必须同时包含对应 `docs/` 更新。

## 7. 完成定义（DoD）

0. **每写完一次代码必须暂停**：向用户说明本轮改动，并询问是否继续下一步；未获明确同意不得执行构建、测试、运行、打包、提交或回写文档（见 `AGENTS.md` 硬性红线 8）。
1. `cmake --build --preset debug` 通过，无新增编译警告。
2. 相关单测 `ctest` 通过；涉及界面则在 Windows 本机实际启动冒烟对应 AC 用例。
3. 文案改动已 `lupdate` 且 `ts` 无新增未翻译条目。
4. 受影响的文档已回写；性能相关改动附 `docs/PERFORMANCE.md` 实测记录。
5. 未超出 MVP 范围、未新增未登记依赖。
6. 已评估复用：公共结构/逻辑已抽成共享基类、组件或函数，没有为同一功能在多处重复维护。
7. 重要代码段与重要函数已补充必要的简体中文注释，且与实现保持一致（见第 1 节“必要中文注释”）。
