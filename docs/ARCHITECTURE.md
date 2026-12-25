# ARCHITECTURE — 架构设计

## 1. 原则

- **C++ 管系统与状态，QML 管表现**：窗口、托盘、设置、主题解析、语言解析、平台材质、开机自启全部在 C++；QML 只做布局、绑定和设计令牌映射。
- **单线程事件驱动**：全部逻辑在主线程，无后台线程、无轮询定时器、默认无窗口动画；可选特效层仅在特效开启且窗口活动时运行。
- **窗口按需创建**：设置窗口与插件市场弹窗首次打开才创建、关闭即销毁；主窗口常驻单实例、关闭仅隐藏。
- **平台隔离**：所有原生 API 调用收敛在 `src/platform/<os>/`，上层只依赖 `MaterialBackend` 抽象。
- **可测性**：主题解析、语言解析、材质降级选择写成无副作用纯函数，便于单测与 CI 覆盖。

## 2. 分层与目录

```
┌─────────────────────────────────────────────────────────────┐
│ ui/ (QML)  MainWindow · SettingsWindow · Theme 单例         │
│            PluginMarketWindow · components/                 │
├─────────────────────────────────────────────────────────────┤
│ app/ (C++) AppController · TrayController                   │
│            WindowManager · SingleInstanceGuard              │
├─────────────────────────────────────────────────────────────┤
│ core/ (C++) AppSettings · ThemeManager                      │
│             LanguageManager · MaterialBackend(抽象)         │
│             DesktopLayout · DesktopSnap(纯函数)             │
│             DesktopResize(纯函数) · DesktopPlacement(纯函数)│
│             PluginRegistry(动态加载)                        │
├─────────────────────────────────────────────────────────────┤
│ plugin/    TeakDeskPlugin.h（共享插件接口）                 │
│ plugins/   weather/ · clock/ · file/ · folder/ · container/ │
│            （独立子项目）                                   │
├─────────────────────────────────────────────────────────────┤
│ platform/  win/ · mac/（ObjC++）· linux/（降级）             │
└─────────────────────────────────────────────────────────────┘
```

| 路径 | 类型 | 职责 |
|---|---|---|
| `src/main.cpp` | C++ | 设置应用名/版本、`setQuitOnLastWindowClosed(false)`、`QQuickStyle::setStyle("Basic")`、单实例判定、装配并启动 `AppController` |
| `src/app/AppController` | C++ | 持有引擎与各服务，按启动顺序初始化并连接跨模块信号 |
| `src/app/SingleInstanceGuard` | C++ | `QLocalServer` / `QLocalSocket` 单实例；已有实例收到激活消息后发出 `activated()` |
| `src/app/TrayController` | C++ | `QSystemTrayIcon` + `QMenu`；信号 `settingsRequested()`、`pluginMarketRequested()`、`toggleMainRequested()`、`quitRequested()`；`retranslate()` 刷新菜单文案 |
| `src/app/WindowManager` | C++ | 创建/显示/隐藏/置前主窗口；按需创建并在关闭后销毁设置窗口、插件市场弹窗与文件夹设置对话框（共用辅助窗口生命周期助手）；创建窗口时关闭持久图形/场景图资源以便隐藏时释放；维护 `mainVisible` 状态通知托盘；材质切换两阶段过渡（`applyMaterial` / `applyTheme` + 单次 60 ms 定时器）；窗口拖动/缩放状态 `beginWindowMove` / `endWindowMove`：进入时置 `windowMoving=true` 暂停特效（原生毛玻璃保持开启），结束时 200 ms 单次去抖后清除 `windowMoving` 恢复特效；x/y 变化为移动状态续期；`openFolderSettings(row, childIndex)` / `folderSettingsClosed(window)` 管理文件夹设置对话框（单实例，记录顶层行或容器子项目标）、`chooseFolder(startPath)` 走原生 `QFileDialog` 选目录 |
| `src/core/AppSettings` | C++ | `QSettings`（IniFormat）读写六项设置（颜色、材质、特效、背景图片路径、语言、开机启动）；Q_PROPERTY + Changed 信号；非法值回退默认 |
| `src/core/DesktopLayout` | C++ | QML 单例 + `QAbstractListModel`：通过 `PluginRegistry` 获取插件目录与按需加载、顶层项列表（普通插件与容器，容器含子项列表）与角色（位置/尺寸/可缩放/子项/是否容器/是否折叠/是否显示背景/名称/图标源/文件夹条目）、添加插件（拒绝容器插件）、外部拖入 `dropUrls(urls, x, y, viewport)`（本地文件→`file`、文件夹→`folder`，按落点居中避让、记录本地绝对路径并写盘，文件夹默认无过滤）、位置/尺寸/子项更新（`beginItemDrag` / `moveItem` / `finishItemDrop` / `resizeItem` / `resizeChild` / `finishChildDrag`）、折叠状态更新（`setCollapsed` / `setChildCollapsed`，立即保存）、删除插件（`removeItem` / `removeChild`，立即保存并按容器析构规则归一化）、容器自动换行布局与子项重排、容器子项不足两个自动删除（单子项恢复顶层）、`desktop.json` 读写（含可选 `path` 与文件夹可选 `filter`）；`availablePlugins()` 过滤容器、文件与文件夹插件供市场展示；`folderSettingsData(row, childIndex)` / `applyFolderSettings(row, childIndex, settings)` 读写已有文件夹绑定路径与扩展名过滤条件（校验、修改顶层或容器子项、立即刷新并写盘）；按过滤类型只读列出绑定目录直接子文件（元数据 + 系统图标，上限 100 项，带缓存，无定时器/监听）；语言切换时刷新名称并发出变更通知；按插件声明提供背景显隐与文件/文件夹名称/图标源 |
| `src/core/DesktopSnap` | C++ | 无副作用纯函数：根据被拖组件、其它组件矩形、桌面视口、8px 阈值与 `kGap = 8px` 计算磁吸后的坐标与边界夹取（相邻边与桌面边界留 8px，同边/中线精确） |
| `src/core/DesktopResize` | C++ | 无副作用纯函数：根据起始矩形、`dx`/`dy`、拖拽边/角（`Edges`）、最小/最大尺寸、视口与 8px 边距约束计算缩放后的矩形；`edgesFromHandle` 集中映射手柄名到边集合 |
| `src/core/DesktopPlacement` | C++ | 无副作用纯函数：矩形重叠尺寸与深度（`overlap`，深度=横向/纵向重叠较小值）、24px 轻微/严重阈值判定、按穿透较小轴弹开到最小 8px 间距并夹取视口（`pushApart` / `pushOutOfAll`）、容器自动换行网格布局（`flowLayout`） |
| `src/core/PluginRegistry` | C++ | 扫描 `plugins/<id>/plugin.json` 清单提供目录与本地化名称/描述；解析可选 `container` 标记（容器、文件与文件夹插件仍扫描，文件与文件夹插件供外部拖入与旧数据读取、容器插件供自动创建使用，但 `DesktopLayout::availablePlugins()` 不向市场暴露三者）；仅对已添加、已持久化或自动创建容器的插件按需 `QPluginLoader` 加载动态库并校验 `pluginId`；提供 `widgetSource()` 与已加载集合；未添加插件不加载库 |
| `src/core/FileIconProvider` | C++ | `QQuickImageProvider`（`Pixmap`）：为 QML `Image` 提供 `image://fileicon/generic/<file\|folder>` 通用图标与 `image://fileicon/path/<base64url>` 真实文件/文件夹系统图标；内部 `QFileIconProvider` 在首次请求时才创建，按请求尺寸夹取在 16–128px 并以显式 DPR=1.0 取图源，裁掉透明留白后等比居中到统一方形画布（jumbo 图源有效内容过小时回退 48px EXTRA_LARGE 图源，保证不同文件类型图标视觉大小一致且不残留 256px 大图），路径失效时回退通用文件图标；不读取文件内容 |
| `src/plugin/TeakDeskPlugin.h` | C++ | 宿主与插件共享接口：`pluginId()`、`displayName()`、`description()`、`widgetSource()`、`titleBarVisible(width, height)`、`backgroundVisible()`（宿主是否绘制卡片底色与边框）、`usesFileIcon()`（是否使用文件/文件夹名称与系统图标）与 `TeakDeskPlugin_iid`（当前 `com.teakdesk.TeakDeskPlugin/1.2`）；插件用 `Q_PLUGIN_METADATA`/`Q_INTERFACES` 导出 |
| `plugins/<id>/` | C++/QML | 每个插件独立 CMake 子项目：`plugin.json` 清单、C++ 插件类、`qml/<Widget>.qml` 占位组件（`import TeakDesk` 使用 `PluginPlaceholder`）；根项目输出至 `build/<preset>/plugins/<id>/`；可独立配置构建 |
| `src/core/ThemeManager` | C++ | 模式 → 有效明暗（`light` / `dark`）；暴露 Q_PROPERTY；纯函数 `resolveTheme(mode)` |
| `src/core/LanguageManager` | C++ | 安装/卸载 `QTranslator`，调用 `QQmlEngine::retranslate()`，发出 `languageChanged()`；纯函数 `resolveLanguage(mode, uiLanguages)` |
| `src/core/MaterialBackend` | C++ | 抽象接口 `applyToWindow(QWindow*, theme, EffectiveMaterial)` / `detachWindow()` / `capabilities()`；工厂 `instantiate()`；纯函数 `resolveMaterial(requested, capabilities)`；`setRequestedMaterial` 更新有效材质并通知 QML |
| `src/core/AutoStart` | C++ | 开机自启静态接口 `setEnabled(bool)` / `isEnabled()`，各平台在 `src/platform/<os>/` 提供实现 |
| `src/core/AutoStartManager` | C++ | 监听 `AppSettings::autoStartChanged` 并写入/移除系统自启项（启动时也按配置同步一次），失败记 `teakdesk.core` 警告 |
| `src/core/Logging` | C++ | 日志分类：`teakdesk.app` / `teakdesk.core` / `teakdesk.platform` |
| `src/platform/win/` | C++ | `WinMaterialBackend`：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_BLURBEHIND`，避免 `ACRYLICBLURBEHIND` 在 Win10 拖动窗口时发滞；拖动期间保持开启，不关闭/不重建）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`）；`WinAutoStart`：写/删 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 的 `TeakDesk` 值 |
| `src/platform/mac/` | ObjC++ | `MacMaterialBackend`：`NSVisualEffectView`（behindWindow）；`MacAutoStart`：写/删 `~/Library/LaunchAgents/com.teakdesk.TeakDesk.plist` |
| `src/platform/linux/` | C++ | `LinuxMaterialBackend`：降级实现（半透明着色，无原生模糊）；`LinuxAutoStart`：写/删 `~/.config/autostart/teakdesk.desktop` |
| `src/ui/*.qml` | QML | 四个窗口（`MainWindow` / `SettingsWindow` / `PluginMarketWindow` / `FolderSettingsWindow`）、`Theme.qml` 令牌单例、通用组件（含 `BaseWindow`、`DesktopSurface`、`DesktopItem`、`DesktopContainer`、`DesktopResizeHandle`、`PluginTitleBar`、`PluginPlaceholder`、`TextInputField`） |
| `tests/` | C++ | Qt Test 单测（见 `docs/TESTING.md`） |

C++ 类型通过 `QML_ELEMENT` / `QML_SINGLETON` 注册进 QML 模块 `TeakDesk`（`qt_add_qml_module`），QML 直接使用 `AppSettings`、`ThemeManager`、`MaterialBackend`、`LanguageManager`、`WindowManager`、`DesktopLayout` 等单例。带静态 `create()` 的单例类**不可默认构造**（见 `AGENTS.md` 已知陷阱），确保 QML 拿到的是 C++ 持有的同一实例。

## 3. 设置键与取值

存储：`QSettings(QStandardPaths::AppConfigLocation + "/settings.ini", QSettings::IniFormat)`。

| 键 | 取值 | 默认 | 说明 |
|---|---|---|---|
| `appearance/themeMode` | `light` / `dark` | `light` | 颜色（历史值 `system` 视为未知，回退 `light`） |
| `appearance/material` | `solid` / `frosted` | `solid` | 材质（历史值 `acrylic` 映射为 `frosted`；`transparent` / `liquidGlass` 视为未知，回退 `solid`） |
| `appearance/effect` | `none` / `aurora` / `starlight` | `none` | 可选视觉特效（历史值 `shimmer` 已移除，与未知值一样回退 `none`） |
| `appearance/backgroundImage` | 本地绝对路径（字符串，空 = 无图片） | `""` | 主窗口背景图片；文本形式 `file://` URL 写入时转为本地路径 |
| `i18n/language` | `system` / `zh_CN` / `en` | `system` | 界面语言 |
| `startup/autoStart` | `true` / `false` | `false` | 开机启动（节名不用 `general`：QSettings INI 保留 `General` 节存无分组键） |

已移除：`appearance/backgroundOpacity`（主窗口透明度设置取消；旧配置中该键被忽略）。

规则：

- 读取到未知/非法值一律回退为默认值，不回写文件（以内存默认值生效）。
- 写入即同步落盘（文件极小，无需防抖定时器）。
- 键名与取值是跨模块契约，见 `AGENTS.md` 红线 7。

### 3.1 桌面布局存储（独立于设置键）

桌面组件布局不写入 `settings.ini`，避免改动固定设置键：文件为 `QStandardPaths::AppConfigLocation + "/desktop.json"`，UTF-8 JSON：

```json
{
  "version": 2,
  "items": [
    { "pluginId": "file", "x": 24, "y": 24, "width": 96, "height": 96, "path": "C:/Users/demo/notes.txt" },
    { "pluginId": "folder", "x": 160, "y": 24, "width": 320, "height": 200, "path": "C:/Users/demo/Pictures",
      "filter": { "extensions": ["png", "jpg"] } },
    { "pluginId": "container", "x": 160, "y": 96,
      "children": [
        { "pluginId": "weather", "width": 260, "height": 180 },
        { "pluginId": "clock", "width": 188, "height": 120, "path": "/home/demo/clock.txt" }
      ]
    }
  ]
}
```

- 顶层条目包含 `pluginId`、坐标 `x`/`y`；普通插件可含尺寸 `width`/`height` 与 `collapsed`；容器条目含 `children` 子项数组（每项 `pluginId`、可选 `width`/`height`、可选 `collapsed`、可选 `path`、文件夹可选 `filter`）与可选 `collapsed`，容器自身宽高由子项推导、不写入文件；名称、可缩放能力与最小/最大尺寸由插件清单决定，不写入文件。外部拖入产生的文件/文件夹条目写入本地绝对路径 `path`（顶层与容器子项一致，吸收/脱离/容器析构时随条目保留，重启后用于显示自带名称与系统图标；路径失效时仍按文件名显示并回退通用系统图标）。文件夹条目（顶层与容器子项）可含 `filter` 对象，仅 `extensions`（小写无前导点扩展名数组，空=全部）；缺省或非法字段按默认过滤（不过滤）处理，默认过滤时不写入 `filter`；`path` 与 `filter` 随容器吸收/脱离/析构与持久化保留。不足两个子项的容器不写入文件。`collapsed` 缺省为 `false`，仅在 `true` 时写入；折叠只对当前显示标题栏的插件生效，有效高度为标题栏高度 24px，内容尺寸 `width`/`height` 始终保留展开尺寸，展开即恢复；不显示标题栏的插件忽略 `collapsed` 且不可折叠。
- 加载时忽略文件缺失、解析失败、清单中不存在的 `pluginId`、非数值/非有限坐标；非法条目静默跳过，不影响其它条目。容器子项全部非法/缺失导致容器为空时跳过该容器（不加载容器插件）；容器仅剩一个子项时析构为顶层普通条目并放在容器原左上角坐标（不加载容器插件）。清单存在后才按需加载动态库（至少两个子项的容器及其子项分别按需加载）；加载失败同样跳过（容器跳过非法/未知/嵌套容器子项）。
- 尺寸兼容：`width`/`height` 缺省或非法时回退插件默认尺寸；可缩放插件按清单最小/最大尺寸夹取；固定尺寸插件忽略持久化尺寸、始终使用默认尺寸。旧版 `version: 1` 只有 `pluginId`/`x`/`y` 的扁平 `desktop.json` 可直接读取。
- 写入时机：添加插件后、外部拖入创建插件后（`dropUrls`）、应用文件夹设置后（`applyFolderSettings`）、拖动或缩放松手后（`finishItemDrop` / `finishChildDrag` / `commitItemPosition`）、切换折叠状态后（`setCollapsed` / `setChildCollapsed`）、通过标题栏菜单删除插件后（`removeItem` / `removeChild`）；拖动/缩放过程中只更新内存模型，不逐帧写盘；使用 `QSaveFile` 原子写入并自动创建目录。
- 新增组件默认放入两列网格：左列 `x=24`、右列 `x=272`，行起点 `y=24`、行步进 `176`，满两列换下一行；容器插件不可通过市场添加（`addPlugin` 拒绝 `isContainer` 插件）；文件与文件夹插件不上架市场（`availablePlugins()` 同时过滤 `isContainer`、`file` 与 `folder`），仍可由外部拖入或内部 `addPlugin` 创建。
- 外部拖入定位：`DesktopLayout::dropUrls` 仅接受 `QUrl::isLocalFile()` 且路径存在（`QFileInfo::isDir()` → `folder`，`isFile()` → `file`）的 URL，并跳过未知/容器/加载失败的插件；文件夹自动绑定该目录路径（过滤为默认不过滤），文件绑定该文件路径；插件中心对齐拖放点，先 `DesktopPlacement::clampToViewport` 保留 8px 边距，再 `pushOutOfAll` 避让已有顶层项（已有项位置不变，最小 8px 间距）；定位、防重叠与网格排布均按含名称换行额外高度的有效尺寸 `effectiveHeight`/`effectiveChildHeight` 计算，若弹开结果仍与任一项不足 8px 间距（常见于一次拖入多个项目、桌面边缘/行满时的往复弹开），则以理想落点为锚点按 `组件尺寸 + 8px` 步长生成覆盖视口的网格候选，选择离落点最近且与所有已有项保持 8px 间距的空槽位，从而保证多项目拖入自动排布、互不重叠；所有新项一次性 `beginInsertRows`/`endInsertRows` 追加并写盘；不读取文件内容，记录本地绝对路径 `path` 并写入 `desktop.json`。
- 文件夹设置与过滤：`FolderFilter` 仅保存 `extensions`（小写无点、去重，空=全部）。`folderSettingsData(row, childIndex)` 返回目标文件夹当前设置（路径与逗号连接的扩展名）。`applyFolderSettings(row, childIndex, settings)` 仅用于修改已有文件夹（顶层 `row >= 0, childIndex = -1` 或容器子项 `row >= 0, childIndex >= 0`）：校验目标合法、路径必须为存在目录（支持 `file://` 转本地路径），扩展名按逗号/分号/空格拆分并忽略 `*`（全部）；失败返回 `{ok:false,error}`（错误文案走 `tr()`），成功时更新路径与过滤、清空条目缓存、发出相应角色变更（容器子项重排并更新 `children`）并写盘。真实列表由 `folderEntriesFor(pluginId, path, filter)` 生成：仅 `folder` 且路径为目录时用 `QDir::entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)` 只读直接子文件元数据（不递归、不含隐藏文件），按扩展名（忽略大小写）过滤，最多 100 项，每项 `{name, iconSource}`（`iconSource` 复用 `image://fileicon/path/<base64url>`）；结果按路径+过滤条件缓存在 `m_folderEntriesCache`，仅在设置变更时清空，不轮询、不监听目录变化、不读取文件内容；模型角色 `folderEntries` 与子项数据同名字段同步提供给 QML。
- 文件/文件夹外观：插件通过 `TeakDeskPlugin::backgroundVisible()` 声明是否绘制卡片底色与边框（文件/文件夹返回 `false`，天气/时钟/容器返回 `true`），通过 `TeakDeskPlugin::usesFileIcon()` 声明是否使用条目名称与系统图标（文件/文件夹返回 `true`）。模型角色 `pluginName` 在路径非空且插件声明 `usesFileIcon()` 时取 `QFileInfo(path).fileName()`，否则回退插件显示名；角色 `iconSource` 由 `DesktopLayout` 生成（有路径 → `image://fileicon/path/<base64url>`，无路径 → `image://fileicon/generic/<pluginId>`，非文件图标插件为空）；角色 `backgroundVisible` 取插件声明（未加载时默认 `true`），并通过 `DesktopContainer` 子项数据同步给子项；`path` 随吸收/脱离/容器析构保留，随模型一起持久化。宿主 QML 对 `backgroundVisible=false` 插件不绘制卡片底色；紧凑态（不显示标题栏）静止无边框，文件夹列表态（无背景但 `titleBarVisible=true`）绘制与容器一致的 1px `borderStrong` 边框，拖动/缩放中统一显示 `accent` 边框。名称换行高度：`DesktopLayout::cardLabelExtraHeight` 对文件图标卡片态（`usesFileIconFor && !titleBarVisibleFor`，按原始宽高判定，保证文件夹 96×96 仍为图标态）用 `QFont`/`QFontMetricsF`/`QTextLayout` 按 `PluginPlaceholder` 的 12px Medium 字体、左右各 12px 内边距、最多两行、`WrapAtWordBoundaryOrAnywhere` 规则计算换行额外高度（不超过单行高度则 0），计入 `effectiveHeight`/`effectiveChildHeight`、`itemRect`、碰撞/磁吸/容器换行/拖入定位，但**不写入持久化尺寸**；结果按“显示名称 + 宽度”缓存在 `m_labelExtraCache`，避免拖动/缩放每帧重复文字排版，语言刷新 `retranslate()` 时清空。
- 顶层数组顺序即顶层项顺序；容器内 `children` 顺序即自动换行顺序，拖动容器子项到另一槽位时按最近槽位重排并写回该顺序；不提供独立排序/删除字段；不加载 `plugins/` 目录之外的第三方插件文件。
- 容器尺寸规则：容器仅在至少含两个子项时存在；子项少于两个时立即删除容器（仅剩一个子项则恢复为顶层普通条目并移到容器原左上角位置，为空则直接移除），不写盘；非空容器先以 `max(360, 最大子项宽度 + 16)` 为排版上限执行自动换行（显示标题栏且折叠的子项按标题栏高度 24px 计算，其余按含名称换行额外高度的有效高度计算），再把宽度收窄到实际占用最右边界 + 8（不保留右侧空列）；高度 `24(标题栏) + 8(上内边距) + 各行高度与 8px 行间距 + 8(下内边距)`；子项在容器内位置由 `DesktopPlacement::flowLayout` 计算并作为模型子项角色 `x`/`y`（容器根坐标）、`collapsed` 与 `titleBarVisible` 提供。
- 折叠语义：标题栏高度常量 `kPluginHeader = 24`（与 `Theme.pluginHeader` 及 `containerHeader` 布局一致）；标题栏显隐由 `TeakDeskPlugin::titleBarVisible(width, height)` 决定（按插件原始尺寸计算：天气/时钟/容器恒为 true，文件恒为 false，文件夹 `width > 96 || height > 96` 进入列表态才为 true）；模型角色 `titleBarVisible` 标识当前是否显示标题栏，模型角色 `collapsed` 标识折叠状态，`ItemHeightRole`、子项数据/矩形、`itemRect` 与 `snapPosition` 均使用有效高度：显示标题栏且折叠时为 24px，否则为原始 `height` 加图标卡片名称换行额外高度（`cardLabelExtraHeight`；显示标题栏进入列表态或非文件图标卡片时为 0）；防重叠/弹开/容器自动换行/视口夹取全部基于有效高度；吸收/脱离/容器创建时保留 `collapsed` 标记，加载时若插件当前不显示标题栏则忽略并按未折叠处理；折叠中的顶层项、折叠容器及其子项拒绝 `resizeItem`/`resizeChild`（返回当前有效矩形）；不显示标题栏的插件拒绝 `setCollapsed`/`setChildCollapsed`；容器自身折叠时宽高按展开内容计算（保持展开后宽度与展开后内容信息），有效高度仅为标题栏 24px。

### 3.2 插件子项目与按需加载

- 目录：`plugins/<id>/` 独立 CMake 子项目（`weather`、`clock`、`file`、`folder`、`container`），根 `CMakeLists.txt` 通过 `add_subdirectory(plugins)` 一并构建；每个子项目也可独立配置（`find_package(Qt6 REQUIRED COMPONENTS Core)`）。
- 共享构建助手 `cmake/TeakDeskPlugin.cmake`：`teakdesk_add_plugin(target id SOURCES ... QML_FILES ...)` 创建 `MODULE` 动态库（仅链接 `Qt6::Core`，`AUTOMOC ON`），把 `qml/` 资源以 `/teakdesk-plugins/<id>` 前缀嵌入，输出库与 `plugin.json` 到 `${CMAKE_BINARY_DIR}/plugins/<id>/`。
- 清单 `plugin.json`：

```json
{
  "id": "weather",
  "name": "Weather",
  "description": "Placeholder for a weather widget.",
  "translationContext": "WeatherPlugin",
  "width": 220,
  "height": 144,
  "resizable": true,
  "minWidth": 180,
  "minHeight": 120,
  "maxWidth": 0,
  "maxHeight": 0
}
```

- 五插件默认值：`weather` 220×144（可缩放，min 180×120）、`clock` 188×120（可缩放，min 160×100）、`file` 96×96（固定）、`folder` 96×96（可缩放，min 96×96，图标/列表双态）、`container` 360×120（固定，`"container": true`，仅由宿主自动创建/吸收，不进入插件市场；实际尺寸由子项自动计算）；`maxWidth`/`maxHeight` 为 `0` 表示不设插件内上限，由桌面区视口约束。清单 `container` 为可选布尔字段，缺省 `false`。
- 标题栏控制与插件状态：`TeakDeskPlugin` 除 `pluginId()`/`displayName()`/`description()`/`widgetSource()` 外提供 `titleBarVisible(qreal width, qreal height)`、`backgroundVisible()` 与 `usesFileIcon()`：`titleBarVisible` 由插件按当前原始宽高决定是否显示宿主标题栏（`FilePlugin` 恒返回 `false`，`FolderPlugin` 在 `width > 96 || height > 96` 时返回 `true`，天气/时钟/容器恒返回 `true`）；`backgroundVisible` 决定宿主是否绘制卡片底色与边框（文件/文件夹返回 `false`，其余返回 `true`）；`usesFileIcon` 声明是否按条目路径显示文件/文件夹名称与系统图标（文件/文件夹返回 `true`，其余返回 `false`）。接口 IID 当前为 `com.teakdesk.TeakDeskPlugin/1.2`（新增纯虚函数后升级，旧版插件库会被 `PluginRegistry` 拒绝加载）。
- 发现与本地化：`PluginRegistry` 只读清单与库文件存在性，按 `pluginId` 排序；扫描时跳过不含 `plugin.json` 的目录（如构建产物 `CMakeFiles`），仅对存在但解析失败的清单告警；名称/描述用清单 `translationContext` + `QCoreApplication::translate()` 读取 `i18n/teakdesk_zh_CN.ts` 译文；插件 C++ 的 `tr()`（`WeatherPlugin` / `ContainerPlugin` 等上下文）让 `lupdate` 提取文案。
- 按需加载：市场列表与 `availablePlugins()` **从不调用** `QPluginLoader::load()`，且过滤 `isContainer`、`file` 与 `folder` 插件（市场仅列时钟/天气）；只有 `DesktopLayout::load()` 恢复已记录条目、`addPlugin()` 添加普通插件、`dropUrls()` 外部拖入创建文件/文件夹或 `finishItemDrop()` 自动创建容器时，对通过校验的 `pluginId` 加载动态库。`PluginRegistry::load(id)` 校验 `QPluginLoader::metaData()` 的 IID 与插件 `pluginId()`，重复加载复用同一实例。
- 插件界面：插件 QML 根组件暴露 `pluginName`、`titleBarVisible` 与 `iconSource` 属性（文件夹额外暴露 `entries`，宿主绑定模型 `folderEntries`；默认复用 `PluginPlaceholder`，或自绘根组件并在内部复用 `PluginPlaceholder`），由 `DesktopItem` 的 `Loader` 按模型角色 `widgetSource`（如 `qrc:/teakdesk-plugins/weather/WeatherWidget.qml`）加载并绑定；`titleBarVisible` 为真时 `DesktopItem` 顶部按需加载 `PluginTitleBar`（标题居中、设置/折叠按钮，按钮不参与键盘焦点且间距 `space1`），插件本体从标题栏下方开始，为假时不创建标题栏且插件本体占满整个组件。设置按钮点击弹出纯 QML 菜单（挂到 `Window.contentItem`，不引入 `QtQuick.Controls`），含"设置"与"删除"项：文件夹插件（顶层或容器子项）点击"设置"调用 `WindowManager.openFolderSettings(row, childIndex)` 打开文件夹设置对话框，其它插件"设置"为占位无动作；删除信号由宿主调用 `DesktopLayout.removeItem` / `removeChild`。`DesktopItem` 还按模型角色 `backgroundVisible` 决定是否绘制卡片底色；无背景插件紧凑态静止无边框，文件夹列表态（显示标题栏）绘制容器式 `borderStrong` 边框，拖动/缩放中统一为 `accent` 边框；并把模型角色 `iconSource` 绑定到插件根组件。文件/文件夹插件紧凑态（以及 `FileWidget`）复用 `PluginPlaceholder` 以 64px 系统图标显示实际名称（无占位图元方框）；文件夹 `FolderWidget.qml` 列表态按 `titleBarVisible` 切换为无卡片底色的真实文件条目网格（32px 系统图标 + 文件名，按 `entries` 显示；为空时显示本地化空提示），不读取文件内容/不打开文件。`DesktopSurface` 与 `DesktopContainer` 将模型角色 `pluginId`、`folderEntries` 传递给 `DesktopItem`（容器子项经 `childItems` 与 `ListModel` 同步）。插件 QML 通过 `import TeakDesk` 使用 `Theme` 令牌与 `PluginPlaceholder`；动态库资源在插件加载时注册到宿主引擎。
- 插件目录解析：`DesktopLayout::defaultPluginDirectory()` 优先可执行文件同级 `plugins/`；macOS 追加 `../PlugIns/plugins` 与开发构建的 `../../../plugins`；Linux 追加 `../lib/teakdesk/plugins`。测试通过编译宏显式传入构建目录 `plugins/`。
- 缩放与吸附：`DesktopResize` 纯函数按 `Edges`（left/right/top/bottom）保持对边固定，结合插件最小/最大尺寸、视口尺寸与 8px 边距计算新矩形；`DesktopSnap` 在相邻边对边时使用 ±`kGap`（8px）目标线，桌面边界目标线为 8px 与 `viewport - 8px`，同边/中线仍为精确目标线；夹取范围亦保留 8px 边距。
- 防重叠与容器（松手处理）：`DesktopPlacement` 定义重叠深度 `min(overlapWidth, overlapHeight)` 与阈值 24px；拖动按下（或首次 `moveItem`）记录被拖项拖动前左上角 `dragOrigin`；顶层拖动松手调用 `DesktopLayout::finishItemDrop(row, viewportW, viewportH)`：轻微重叠（深度 ≤24）中，若与另一顶层项（普通插件或容器）的重叠深度 >8px 且 ≤24px，并且沿水平（中心 x 相对大小）或垂直（中心 y 相对大小）方向相对拖动前发生翻转（容器可参与），则被拖项占据对方原左上角位置，非拖动项紧邻排在被拖项朝拖动前来向的一侧（从右/下方来越过则在其右/下方，从左/上方来越过则在其左/上方），保持 8px 间距并与被拖项左/上边对齐（同时穿越两轴时取重叠较浅轴），保留各自尺寸、内容与折叠状态并夹取视口（夹取后仍重叠则按 8px 弹开）；其余轻微重叠（含深度 ≤8px 或未穿越）沿穿透较小轴弹开到 8px 间距并夹取视口；严重重叠（>24）时两个普通插件创建容器（仅收纳触发创建的这两个插件，原有顺序作为子项顺序、容器位于两者包围盒左上并夹取视口；新容器若与其它顶层项重叠，保持新容器位置并调用 `resolveNewContainerOverlaps` 将重叠的其它顶层项依次按 `pushOutOfAll` 弹开留 8px 间距，不吸收其它插件），拖到已有容器上则吸收为子项；容器拖动到普通插件上严重重叠时吸收，容器与容器不嵌套改为弹开；已有容器增容后与其它顶层项重叠按弹开处理。容器子项拖动松手调用 `finishChildDrag(containerRow, childIndex, absX, absY, viewportW, viewportH)`：子项中心在容器矩形内时按子项中心到现有槽位中心的最近距离确定目标槽位，移动 `children` 顺序并 `relayout`（未改变顺序则仅回到自动布局），保存顺序；中心在容器外则脱离容器、先与原子项弹开，再追加为顶层项并参与防重叠；若脱离后容器只剩一个子项则删除容器并把剩余子项恢复为顶层并移到容器原左上角位置，为空则直接删除（结构重置并保存）。删除接口：`removeItem(row)` 删除顶层行（删除容器时连同其子项整体移除）；`removeChild(containerRow, childIndex)` 删除容器子项后复用同一容器归一化逻辑（剩余 ≥2 重新自动换行并发 `dataChanged`，剩余 1 析构为顶层并移到容器原左上角，剩余 0 移除容器），立即写盘。子项缩放调用 `resizeChild(...)` 按插件约束及容器/视口剩余空间更新尺寸，随后重排容器并发出容器行 `ChildrenRole`/尺寸变更；容器不可手动缩放。结构变化（创建/吸收/脱离/删除容器）使用模型重置通知 QML，单行位置/尺寸/子项顺序变化使用 `dataChanged`。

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
      ├─ DesktopLayout（读取 desktop.json 组件列表）
      ├─ ThemeManager（解析有效明暗 light / dark）
      ├─ MaterialBackend::instantiate()（按平台创建后端并探测能力）
      ├─ LanguageManager（按设置安装 QTranslator，绑定 QML 引擎）
      ├─ AutoStartManager（按配置同步系统自启项）
      ├─ TrayController（托盘 + 菜单，连接信号）
      ├─ WindowManager：setRequestedMaterial → loadFromModule("TeakDesk", "MainWindow") → applyMaterial
      ├─ 向 QQmlEngine 注册 FileIconProvider（image://fileicon，延迟创建 QFileIconProvider）
      └─ start()：showMain()
```

启动时**不创建**设置窗口与插件市场弹窗。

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
       └─ WindowManager::applyTheme() → 更新 Win11/macOS 明暗外观与毛玻璃（使用当前有效材质；若有未完成的材质定时过渡则先提交）
```

### 5.4 材质切换（两阶段防闪）

```
AppSettings.materialChanged
  └─ WindowManager::applyMaterial()
       ├─ target = MaterialBackend::resolveMaterial(requested, capabilities())
       ├─ target == current（含纯色↔降级等无原生切换）：即时 applyToWindow(target)
       ├─ 纯色 → 毛玻璃（启用原生）：先 applyToWindow(target)（QML 仍不透明覆盖）→ 60 ms 定时 → setRequestedMaterial(requested) 切 QML alpha + applyToWindow(target)
       └─ 毛玻璃 → 纯色（关闭原生）：先 setRequestedMaterial(requested)（QML 立即不透明覆盖）→ 60 ms 定时 → applyToWindow(target) 关原生
```

- `MaterialBackend::applyToWindow(window, theme, material)` 显式传入目标材质，不依赖成员 `effectiveMaterial()`；QML 着色过渡仍由 `MaterialBackend::effectiveMaterial` 驱动 `GlassSurface`。
- 过渡定时器为单次 `QTimer`（非轮询）；新请求到来时停止旧定时器并按当前实际状态重新计算；`applyTheme` / 打开设置窗口等路径与定时器状态兼容。
- 目的：避免 QML 着色层 alpha 变化与 Win10 `SetWindowCompositionAttribute` / Win11 DWM backdrop 切换之间的空窗帧造成界面闪烁。

### 5.4.1 窗口拖动/缩放状态

```
标题栏 onPressed / 缩放热区 onPressed
  └─ BaseWindow::startWindowMove() / startResize(edges)
       ├─ WindowManager::beginWindowMove(window)   # windowMoving=true 暂停特效；原生毛玻璃保持开启
       ├─ window.startSystemMove() / startSystemResize(edges)  # Windows 上为阻塞式系统移动循环
       └─ WindowManager::endWindowMove(window)     # 启动 200 ms 单次去抖；期间 x/y 变化续期
            └─ 超时：windowMoving=false 恢复特效（毛玻璃全程保持）
```

- `WindowManager` 同时刻只维护一个活动移动窗口（系统移动/缩放循环为模态）；移动中再次拖动同一窗口会重置计时。
- 拖动/缩放期间发生材质/主题切换按 3.3 两阶段过渡正常应用到所有窗口；`windowMoving` 与特效暂停状态不受材质切换影响。
- `BaseWindow.windowMoving` 驱动 `EffectLayer.hostMoving` 暂停动画，补足 Windows 阻塞式移动循环期间 QML 收不到 `x/y` 变化的问题；原生模糊持续开启，`GlassSurface` 始终保持 `alphaFrosted`，拖动时毛玻璃可见且不会变成实心纯色。`EffectLayer` 原有的 x/y 去抖监听保留作为其它平台与编程移动的回退。

### 5.5 特效

```
AppSettings.effectChanged
  └─ QML BaseWindow 中的 EffectLayer { effect: AppSettings.effect }（MainWindow / SettingsWindow / PluginMarketWindow 均派生自 BaseWindow）
       └─ Loader.active = effect !== "none"（none 时不实例化）
            ├─ animating = effect !== "none" && Window.window.visible && 非 Minimized/Hidden && Window.window.active
            │    └─ 宿主窗口 x/y 变化或 BaseWindow.windowMoving（显式拖动/缩放状态）→ pauseRequested=true，动画以 paused: pauseRequested && running 暂停在当前位置；x/y 变化另以单个 250 ms 单次 Timer 去抖恢复
            └─ aurora / starlight 组件内动画 running 绑定 animating、paused 绑定 pauseRequested
```

- 特效纯粹由 QML 表现层实现（不需要 C++ 后端）；设置键由 `AppSettings` 持久化与合法值校验。
- `BaseWindow` 统一挂载 `GlassSurface`、`EffectLayer` 与标题栏；`MainWindow` / `SettingsWindow` / `PluginMarketWindow` / `FolderSettingsWindow` 仅通过属性与信号定制尺寸、标题、`resizable`、`backgroundImage` 与关闭行为。
- 主窗口、设置窗口与插件市场弹窗共用同一特效选择；任一时刻只有活动窗口播放动画，其它窗口暂停在静态帧，隐藏/最小化/失焦同样暂停；窗口拖动期间通过显式 `windowMoving` 与 x/y 去抖暂停在当前进度，拖动结束约 250 ms 后从暂停处继续（不重头开始）。

### 5.6 背景图片

```
AppSettings.backgroundImage（本地路径）/ backgroundImageUrl（file URL，只读派生）
  └─ BaseWindow.qml（MainWindow 设置 backgroundImage: AppSettings.backgroundImageUrl；SettingsWindow 保持默认空值）→ GlassSurface { backgroundImage }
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

### 5.10 插件市场与桌面布局

```
托盘右键"插件市场" → TrayController::pluginMarketRequested()
  └─ WindowManager::openPluginMarket()
       ├─ 已存在？ → show() + raise() + requestActivate()
       └─ 不存在？ → 动态加载 PluginMarketWindow → applyToWindow(当前有效材质/主题) → show() + requestActivate()

PluginMarketWindow 点击"添加"（modelData.pluginId：仅时钟 / 天气，容器/文件/文件夹不在市场）
  ├─ DesktopLayout::addPlugin(pluginId)
  │    ├─ PluginRegistry::load(pluginId) → 校验 IID / pluginId 后按需加载动态库（失败则忽略）
  │    └─ 追加模型项（默认尺寸）+ 写 desktop.json
  ├─ WindowManager::showMain()（确保主窗口可见并置前）
  └─ window.close() → WindowManager::pluginMarketClosed(window) → 销毁窗口实例（同设置窗口生命周期）

FolderSettingsWindow（关闭即销毁，WindowManager::folderSettingsClosed(window)）
  └─ 由文件夹标题栏"设置"打开（DesktopItem.openPluginSettings → WindowManager::openFolderSettings(row, childIndex)）
       ├─ 目标顶层文件夹：row 为顶层行，childIndex = -1
       ├─ 目标容器子项文件夹：row 为容器行，childIndex 为子项索引
       ├─ 浏览 → WindowManager::chooseFolder(path)（QFileDialog::getExistingDirectory，标题走 tr()）
       ├─ 确认 → DesktopLayout::applyFolderSettings(row, childIndex, settings)
       │    ├─ 校验目标/路径/扩展名；失败返回 {ok:false,error} 在对话框内显示
       │    └─ 成功：更新 path/filter、清缓存、刷新 folderEntries/名称/图标 → 写 desktop.json
       └─ 取消/关闭：仅关闭对话框，不改动任何设置

启动/读取 desktop.json → DesktopLayout::load()
  └─ PluginRegistry 仅扫描 plugin.json → 校验条目坐标/尺寸 → 对保留条目的 pluginId 按需加载动态库
       └─ 未在 desktop.json 中的插件不加载；未知/损坏/加载失败条目静默跳过；folder 条目的 path/filter 随条目载入

MainWindow → DesktopSurface.qml（Repeater model: DesktopLayout）
  ├─ DesktopItem Loader（source: widgetSource）加载插件占位 QML；固定/可缩放由 resizable 决定
  ├─ 标题栏：模型 role titleBarVisible（插件 titleBarVisible(width,height)）决定是否创建 PluginTitleBar 与内容顶部偏移
  ├─ 外观：模型 role backgroundVisible（插件 backgroundVisible()）决定卡片底色/边框；role iconSource 经 image://fileicon 提供系统图标
  ├─ 名称：模型 role pluginName 由 DesktopLayout 计算（带 path 的文件/文件夹取 QFileInfo::fileName，否则插件本地化名称）
  ├─ 文件夹列表：模型 role folderEntries（与 childItems[].folderEntries）绑定到 FolderWidget.entries，显示真实过滤文件名与系统图标
  ├─ 拖动：按住组件主体 → surface 坐标 + DesktopLayout::snapPosition(index, x, y, w, h)（高度使用含名称换行额外高度的有效高度）
  │    ├─ DesktopSnap::snap：其它组件/桌面边界 8px 吸附 + 相邻组件与边界留 8px + 视口夹取（留 8px）
  │    └─ DesktopLayout::moveItem(index, x, y, commit=false)：仅更新内存模型
  ├─ 缩放（仅 resizable）：热区 DesktopResizeHandle 命中边/角 → DesktopItem 记录起始矩形与按下点
  │    └─ DesktopLayout::resizeItem(index, startRect, dx, dy, handle, w, h, commit=false)
  │         └─ DesktopResize::resize（最小/最大 + 视口 8px 约束）→ 更新模型
  ├─ 松手：DesktopLayout::commitItemPosition(index) → 写 desktop.json（位置与尺寸）
  └─ 外部拖入：MainWindow 根层 DropArea → DesktopSurface.handleExternalDrop() 换算到画布坐标
       └─ DesktopLayout::dropUrls(urls, x, y, canvasW, canvasH) → QFileInfo 判定 folder/file，记录本地绝对 path（folder 默认过滤）
            → 落点居中夹取 + pushOutOfAll 8px 避让（失败/不足 8px 时最近空网格位自动布局）+ 追加模型 + 写 desktop.json

语言切换 → LanguageManager::languageChanged → DesktopLayout::retranslate()
  └─ 桌面组件名称 dataChanged + availablePluginsChanged（插件市场与桌面名称即时刷新）
```

- 桌面布局逻辑全部在 C++：`DesktopLayout` 负责模型/持久化，`PluginRegistry` 负责清单与动态加载，`DesktopSnap`/`DesktopResize` 为无副作用纯函数便于单测；QML 仅负责热区、坐标映射、鼠标事件与绘制；外部拖入的文件类型判定（`QFileInfo`）与定位避让同样在 C++ `dropUrls`，QML 只转发 URL 并换算落点坐标。
- 文件图标由 C++ `FileIconProvider`（`QQuickImageProvider` 的 `Pixmap` 模式）同步返回：`image://fileicon/generic/<file|folder>` 用于无路径条目（市场占位/路径失效回退），`image://fileicon/path/<base64url>` 按路径取系统图标；`QFileIconProvider` 首次请求时延迟创建，图标尺寸夹取 16–128px；取图源时显式指定 DPR=1.0，按 alpha 裁掉透明留白后等比居中缩放到统一方形画布；Windows jumbo（256px）图源有效内容不足目标尺寸 3/4 时回退请求 48px EXTRA_LARGE 图源并取内容更大者，避免低分辨率文件类型图标显示极小；不读取文件内容。
- 桌面置顶仅属于视图层：`DesktopSurface` 画布记录当前 `raisedItem`，顶层 `Loader` 据此在 `z: 2` 与 `0` 间切换；顶层组件拖动/缩放提升自身，容器内子项拖动/缩放提升其 `DesktopContainer`，松手/取消在写模型前清除，不影响 C++ 模型顺序与持久化。
- 首版动态插件为天气/时钟/文件/文件夹（清单默认值见 3.2）；插件市场仅展示时钟/天气（文件与文件夹仅由外部拖入创建，容器仅自动创建）；未添加插件不加载动态库；点击添加后关闭插件市场并显示主窗口。
- 桌面区视口为 `DesktopSurface` 内部画布（主体卡片扣除内边距）；所有坐标、吸附与缩放约束均在画布坐标系内。

## 6. 窗口生命周期规则

| 窗口 | 创建时机 | 关闭行为 | 备注 |
|---|---|---|---|
| 主窗口 | 启动时 1 次 | 隐藏（不销毁），进程继续驻留托盘 | 应用退出时随应用销毁 |
| 设置窗口 | 首次打开时动态创建 | 销毁（`deleteLater`），释放 QML 对象与纹理，随后裁剪 QML 组件缓存并触发 GC | 设置状态在 C++，不随窗口销毁丢失 |
| 插件市场弹窗 | 首次点击托盘"插件市场"动态创建 | 同上：关闭即销毁并裁剪 QML 缓存 | 单实例；仅展示时钟/天气，添加后关闭并显示主窗口；桌面布局状态在 `DesktopLayout`，不随窗口销毁丢失 |
| 文件夹设置对话框 | 点击文件夹标题栏"设置"动态创建 | 同上：关闭即销毁并裁剪 QML 缓存 | 单实例；记录目标顶层行 `targetRow` 或容器子项 `targetChildIndex`，仅修改已有文件夹；取消不影响布局 |

窗口 QML 根节点约定：`MainWindow.qml` / `SettingsWindow.qml` / `PluginMarketWindow.qml` / `FolderSettingsWindow.qml` 均派生自 `BaseWindow.qml`（根类型 `Window`，`flags: Qt.Window | Qt.FramelessWindowHint`，窗口 `color` 透明）；填充、材质与背景由 `BaseWindow` 内的 `GlassSurface` 负责，特效由 `EffectLayer` 负责；拖动/缩放统一经 `BaseWindow::startWindowMove()` / `startResize(edges)` 调用 `startSystemMove()` / `startSystemResize()`，并由 `WindowManager::beginWindowMove/endWindowMove` 管理拖动期间的模糊挂起与两阶段恢复。新增窗口直接派生 `BaseWindow` 即可复用统一窗口壳。`WindowManager::createWindow()` 对所有 QML 窗口在首次显示前设置 `QQuickWindow::setPersistentGraphics(false)` 与 `setPersistentSceneGraph(false)`，窗口隐藏或关闭时释放图形/场景图资源（再次显示时重建，显示效果不变）。

## 7. 材质能力与降级

`MaterialCapabilities { bool nativeBlur; bool compositing; bool win11Backdrop; }` 由平台实现探测，`resolveMaterial(requested, capabilities)` 输出 `EffectiveMaterial`：

| 请求材质 | Win10 | Win11 22H2+ | macOS | Linux(有合成器) | Linux(无合成器) |
|---|---|---|---|---|---|
| `solid` | Solid | Solid | Solid | Solid | Solid |
| `frosted` | Frosted（原生模糊） | Frosted（DWM backdrop） | Frosted（NSVisualEffectView） | FrostedDegraded（α0.88，无模糊） | Solid |

- 历史配置值：`acrylic` 映射为 `frosted`（升级后保持毛玻璃）；`transparent` / `liquidGlass` 按未知值处理，回退 `solid`。
- 用户选择（`AppSettings.material`）永不因降级被改写；降级只影响 `EffectiveMaterial` 与设置页提示文案。
- 原生层（`MaterialBackend::applyToWindow(window, theme, material)`）只按传入的目标材质启用/关闭系统毛玻璃背景（Win10 `ACCENT_ENABLE_BLURBEHIND`；Win11 `DWMWA_SYSTEMBACKDROP_TYPE`；macOS `NSVisualEffectView`），窗口着色与背景图片统一由 QML `GlassSurface` 完成；拖动/缩放期间原生模糊保持开启（不挂起、不重建），拖动卡顿通过 `EffectLayer` 立即暂停动画规避。
- Linux 端合成器判定以平台插件为准：`offscreen` / `minimal` 视为无合成器（退化 `solid`），其余视为有合成器（`FrostedDegraded`，无背景模糊）。

## 8. 语言解析规则

`resolveLanguage(mode, uiLanguages)`：

- `mode == zh_CN` → `zh_CN`；`mode == en` → `en`。
- `mode == system`：取 `QLocale::system().uiLanguages()`，若存在以 `zh` 开头的语言（如 `zh-CN`、`zh-Hans-CN`、`zh-TW`）→ `zh_CN`，否则 → `en`。
- 译文加载：`QTranslator::load(QLocale("zh_CN"), "teakdesk", "_", ":/i18n")`（资源由 `qt_add_translations` 嵌入）。
- 源语言为英文，`en` 无需 `.qm`。

## 9. 渲染与线程模型

- 全部业务逻辑在主线程；不引入后台线程（MVP 没有耗时任务）。
- Qt Quick 使用默认渲染循环与各平台默认 RHI 后端（Windows D3D11 / macOS Metal / Linux OpenGL），不主动覆盖。
- 隐藏的窗口不渲染；应用默认不使用任何 QML 动画（无持续绘制），仅 `EffectLayer.qml` 在特效开启且窗口可见、活动时使用动画，非活动/隐藏立即暂停；拖动期间动画 `paused` 绑定为 `pauseRequested && running`（`pauseRequested = moving || hostMoving`），避免未运行动画调用 `setPaused(true)` 的 Qt 告警。
- 禁止阻塞 GUI 线程：设置写入为极小 ini 同步写，可接受；桌面布局仅在添加与拖动松手时写极小 `desktop.json`，拖动过程不写盘；不做任何同步网络/文件大 IO。背景图片以 `sourceSize` 限制在窗口尺寸级别解码，避免大图常驻内存。

## 10. 日志与错误处理

- 日志分类：`teakdesk.app`、`teakdesk.core`、`teakdesk.platform`（`QLoggingCategory`）；仅输出到调试输出，MVP 不写日志文件。
- 可预期失败（设置值非法、配置文件缺失、平台能力缺失、单实例连接失败）一律静默走默认/降级路径，不弹错误对话框。
- 不做全局异常捕获；C++ 不以异常做控制流。

## 11. 模块边界约定

- QML 可直接读写：`AppSettings`（`themeMode`、`material`、`effect`、`backgroundImage`、`backgroundImageUrl`（只读）、`language`、`autoStart` 属性）、`ThemeManager.effectiveTheme`、`MaterialBackend.effectiveMaterial` / `MaterialBackend.degraded`、`LanguageManager.effectiveLanguage`、`WindowManager` 的方法（`openSettings`、`settingsClosed`、`openPluginMarket`、`pluginMarketClosed`、`hideMain`、`showMain`、`toggleMain`、`minimizeMain`、`chooseBackgroundImage`、`beginWindowMove`、`endWindowMove`）、`DesktopLayout` 的只读属性 `availablePlugins` 与方法（`addPlugin`、`moveItem`、`resizeItem`、`commitItemPosition`、`snapPosition`、`dropUrls`、`removeItem`、`removeChild`）、`Theme` 令牌单例。`iconSource` 仅作为 `Image.source` 的 URL 由 QML 消费，QML 不得自行拼装 `image://fileicon` 路径。
- 插件 QML 只允许 `import QtQuick` 与 `import TeakDesk`（使用 `PluginPlaceholder` 与 `Theme` 令牌），不得访问插件外的 C++ 服务或平台 API；插件间不得互相引用。
- 其余 C++ 类型不对 QML 暴露（`TrayController`、`SingleInstanceGuard`、`AppController`、`AutoStartManager`、`AutoStart` 与各平台后端类仅内部使用）。
- 新增 QML 可见 C++ 类型必须注册进 `TeakDesk` 模块并在此文档登记。
