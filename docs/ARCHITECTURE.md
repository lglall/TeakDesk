# ARCHITECTURE — 架构设计

## 1. 原则

- **C++ 管系统与状态，QML 管表现**：窗口、托盘、设置、主题解析、语言解析、平台材质、开机自启全部在 C++；QML 只做布局、绑定和设计令牌映射。
- **单线程事件驱动**：全部逻辑在主线程，无轮询定时器；仅允许事件驱动的单次定时器并在 `docs/PERFORMANCE.md` 登记（`deskSDK.sys` 共享时间源在存在时钟订阅时使用单个按时间边界对齐的单次 `QTimer`，订阅清零即停；`EffectLayer.qml` 拖动去抖 250 ms；`DesktopSurface.qml` 文件夹条目悬停提示延时 500 ms，离开/隐藏即停）；默认无窗口动画，白名单例外为可选特效层（仅特效开启且窗口活动时运行）、时钟数字翻页、桌面切页/回弹与文件夹条目悬停淡入淡出。
- **窗口按需创建**：设置窗口与插件市场弹窗首次打开才创建、关闭即销毁；主窗口常驻单实例、关闭仅隐藏。
- **平台隔离**：所有原生 API 调用收敛在 `src/platform/<os>/`，上层只依赖 `MaterialBackend`、`AutoStart`、`ShellContextMenu`、`SystemNewTypes`、`DesktopLayer`、`DesktopWatcher` 等平台抽象。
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
│             PluginRegistry(模板目录 + 内置插件 + 用户实例)  │
├─────────────────────────────────────────────────────────────┤
│ sdk/ (C++)  DeskSDK 门面（sys · file · net · db）           │
│             （QML 插件访问宿主能力的唯一 C++ 入口）          │
├─────────────────────────────────────────────────────────────┤
│ plugin-templates/  weather/ · clock/ · container/           │
│                    （QML 脚本插件模板；file/folder 为内置）  │
├─────────────────────────────────────────────────────────────┤
│ src/ui/components/ FileWidget.qml · FolderWidget.qml（内置） │
│ platform/  win/ · mac/（ObjC++）· linux/（降级）             │
└─────────────────────────────────────────────────────────────┘
```

| 路径 | 类型 | 职责 |
|---|---|---|
| `src/main.cpp` | C++ | 设置应用名/版本、`setQuitOnLastWindowClosed(false)`、`QQuickStyle::setStyle("Basic")`、单实例判定、装配并启动 `AppController` |
| `src/app/AppController` | C++ | 持有引擎与各服务，按启动顺序初始化并连接跨模块信号；创建 `ShellContextMenu` 平台菜单调用：连接 `DesktopLayout::folderEntryOpenRequested` → `QDesktopServices::openUrl`，连接 `pluginContextMenuRequested(path,row,childIndex)` → `ShellContextMenu::show(mainWindow, {path})` → `DesktopLayout::finishPluginContextMenu(row,childIndex,path)`，连接 `folderEntriesContextMenuRequested(paths)` → `ShellContextMenu::show(mainWindow, paths)` → `DesktopLayout::refreshFolderEntries()`；菜单调用失败记 `teakdesk.app` 警告；连接 `desktopContextMenuRequested(x,y,viewportW,viewportH)` → `DesktopContextMenu::show(mainWindow, SystemNewTypes::available())`，按结果执行刷新当前页 / `createDesktopEntry(extension, displayName, x, y, viewportW, viewportH)` / `WindowManager::openSettings()`，新建失败记警告 |
| `src/app/SingleInstanceGuard` | C++ | `QLocalServer` / `QLocalSocket` 单实例；已有实例收到激活消息后发出 `activated()` |
| `src/app/TrayController` | C++ | `QSystemTrayIcon` + `QMenu`；信号 `settingsRequested()`、`pluginMarketRequested()`、`toggleMainRequested()`、`quitRequested()`；`retranslate()` 刷新菜单文案 |
| `src/app/WindowManager` | C++ | 提供 `mainWindow()` 只读访问器（主窗口 `QWindow*`）供 `AppController` 传给平台右键菜单；创建/显示/隐藏主窗口：主窗口创建后先调用平台层 `Taskbar::hideIcon(m_mainWindow)`（Windows 移除任务栏/Alt+Tab 图标，macOS/Linux 空操作降级），再调用 `DesktopLayer::apply(m_mainWindow)` 使主窗口不受系统"显示桌面"影响（Windows：Z 序策略由平台层接管，主窗口始终紧贴 Z 序最高的可见桌面窗口之上，显示桌面时跟随 explorer 提升的 `WorkerW`；macOS 桌面图标层级 + `Stationary`；Linux X11 `_NET_WM_WINDOW_TYPE_DESKTOP`）；主窗口启动即按主显示器工作区 `QScreen::availableGeometry()` 固定铺满（不置前/不抢焦点、不可移动缩放；Windows 由平台层 Z 序策略保证处于普通应用窗口之下，其它平台用 `Qt::WindowStaysOnBottomHint`），监听 `QGuiApplication::primaryScreenChanged` 及主屏 `availableGeometryChanged`/`geometryChanged` 自动重新贴合，`showMain()` 仅贴合几何并确保可见（最小化时先 `showNormal`），不再 `raise()`/`requestActivate()`；按需创建并在关闭后销毁设置窗口、插件市场弹窗与文件夹设置对话框（共用辅助窗口生命周期助手）；创建窗口时关闭持久图形/场景图资源以便隐藏时释放；维护 `mainVisible` 状态通知托盘；材质切换两阶段过渡（`applyMaterial` / `applyTheme` + 单次 60 ms 定时器）；窗口拖动/缩放状态 `beginWindowMove` / `endWindowMove`：进入时置 `windowMoving=true` 暂停特效（原生毛玻璃保持开启），结束时 200 ms 单次去抖后清除 `windowMoving` 恢复特效；x/y 变化为移动状态续期；`openFolderSettings(row, childIndex)` / `folderSettingsClosed(window)` 管理文件夹设置对话框（单实例，记录顶层行或容器子项目标；关闭时重置 `m_folderSettingsRow` / `m_folderSettingsChildIndex` 为 -1 并发出 `folderSettingsTargetChanged`，恢复主窗口空白区切页）、`chooseFolder(startPath)` 走原生 `QFileDialog` 选目录；`chooseDataDirectory()` 复用 `chooseFolder(m_settings->dataDirectory())`，用户选择非空目录时调用 `AppSettings::setDataDirectory`（取消/空值不修改）；持有 `DesktopWatcher`，仅在主窗口隐藏期间启用并在主窗口重新显示时立即停用，检测到系统桌面空白区域双击后调用 `showMain()`（不置前/不抢焦点） |
| `src/core/AppSettings` | C++ | `QSettings`（IniFormat）读写十项设置（颜色、材质、特效、背景图片路径、语言、开机启动、数据目录、时钟样式、时钟时区列表、时钟时区自定义名称映射）；Q_PROPERTY + Changed 信号；非法值回退默认；数据目录使用固定键 `storage/dataDirectory`（QML 属性 `dataDirectory` 可读写、`defaultDataDirectory` 常量，`defaultDataDirectory()` 返回规范化 `QStandardPaths::AppDataLocation`，异常空路径返回空串）；读取与 setter 均经 `sanitizeDataDirectory`：`file://` URL 转本地路径，空值/相对路径/非本地 URL 回退默认，绝对路径统一 `QDir::cleanPath`，仅值变更时写盘并发 `dataDirectoryChanged()`；不迁移既有 `settings.ini`/`desktop.json`/插件实例目录；时钟时区与名称通过 `TimeZoneCatalog` 规范为 `UTC`/固定 `UTC±HH:MM` ID（加载时把旧 IANA 城市/`Etc/*` 与非规范固定偏移按当前偏移迁移为等价规范 ID，名称映射同步迁移且显式规范键优先）；默认时区为系统本地偏移规范 ID；提供 `setClockTimeZoneSelected(timeZoneId, selected)` 维护至少保留一个时区的去重保序列表（仅接受目录内规范 ID），并在取消勾选时清理该时区名称；提供 `setClockTimeZoneName(timeZoneId, name)` 维护 `clock/timeZoneNames`（仅接受目录内且已选时区，名称 trim，空名称删除映射，写入即同步）；读取名称 JSON 时忽略非法/未选时区与非字符串值 |
| `src/core/TimeZoneCatalog` | C++ | 无状态共享时区目录与规范化纯函数（`AppSettings` 与 `DeskSdkSys` 复用）：生成 `UTC` 与固定偏移 `UTC±HH:MM`（`-12:00` 到 `+14:00` 每 15 分钟一档共 105 项，零偏移规范 ID 为 `UTC`，按偏移升序）；严格校验/解析规范 ID；按偏移格式化规范 ID；计算系统当前本地偏移对应规范 ID（偏移 0 或系统时区不可用回退 `UTC`）；把旧 IANA 城市/`Etc/*` 等合法时区 ID 按当前偏移迁移为规范 ID |
| `src/core/DesktopLayout` | C++ | QML 单例 + `QAbstractListModel`：通过 `PluginRegistry` 读取模板、内置插件与用户插件实例（`instanceId`）、当前桌面页顶层项列表（普通插件与容器，容器含子项列表）与角色（`pluginId`/`instanceId`/位置/尺寸/可缩放/子项/是否容器/是否折叠/是否显示背景/名称/图标源/文件夹条目）；多桌面页（`currentPage` / `pageCount` / `setCurrentPage(page)`：页数始终等于有插件的页数 + 1，末尾始终保留一个空页，不设固定上限；非当前页缓存在 `m_inactivePages`；向空页添加/拖入插件后自动追加新的末尾空页并发出 `pageCountChanged`；删除某页最后一个插件后移除该空页、后续页前移且当前页落到新的末尾空页；`setCurrentPage` 按页数取模双向循环切换并重置模型后写盘，同页不动）；添加插件（拒绝容器；模板插件复制模板到用户插件目录生成唯一实例；内置 `file`/`folder` 不复制实例）、外部拖入 `dropUrls(urls, x, y, viewport)`（本地文件→内置 `file`、文件夹→内置 `folder`，按落点居中避让、记录本地绝对路径并写盘，新项加入当前页，文件夹默认无过滤；不创建实例目录）、文件拖入文件夹（`finishItemDrop` / `finishChildDrag` 优先拦截文件插件落到已绑定主目录且深度重叠 >24px 的文件夹：与列表拖出共用 `moveFileToDirectory` 自动重命名移入目标主目录（同名冲突 `name (1).ext`/`name (2).ext`，优先 `QFile::rename`，失败回退复制后删除源、删除源失败清理副本），成功清空文件夹条目缓存、移除文件插件并按需归一化容器后写盘；源/目标无效或最终失败恢复原位且不建容器）、文件夹列表文件拖出/拖入 `dropFolderEntry(row, childIndex, entryPath, x, y, viewportW, viewportH)`（仅当前列表中 `isDir=false` 的真实文件条目、源文件夹未折叠且松手点在源文件夹矩形外；先按落点查找另一个已绑定主目录的文件夹插件（顶层或未折叠容器子项、跳过源自身、多个命中取上层）：命中则复用 `moveFileToDirectory` 移入目标主目录（同名自动重命名、不覆盖，失败直接返回 false 不改源、不回退 desktop、不建插件），成功调用 `refreshFolderEntries()` 清空缓存并向 folder 行发 `FolderEntriesRole`、含文件夹子项的容器行发 `ChildrenRole` `dataChanged`，不写盘；未命中则真实文件移动到 `<数据目录>/desktop`：懒创建目录、同目录视为无需移动、同名自动重命名 `name (1).ext`…、优先 `QFile::rename` 失败回退复制后删除源文件（删除源失败清理副本并失败）；成功清空 `m_folderEntriesCache`、按共享 `placeNewItem` 在落点避让已有顶层项并夹取视口、追加内置 `file` 顶层插件、结构重置并写盘；失败不修改模型）、文件夹条目双击打开 `openFolderEntry(row, childIndex, entryPath)`（复用目标解析与条目校验，文件与子文件夹均可，校验目标未折叠、条目仍在当前列表且文件系统存在后发 `folderEntryOpenRequested(path)`，不写盘不读取内容）、系统右键菜单（`showPluginContextMenu(row, childIndex)` 校验 file/folder 插件目标路径存在且类型匹配后发 `pluginContextMenuRequested(path, row, childIndex)`；`showFolderEntriesContextMenu(row, childIndex, entryPaths)` 校验条目仍在当前列表且存在、去重保序后发 `folderEntriesContextMenuRequested(paths)`；`finishPluginContextMenu(row, childIndex, path)` 在模型目标仍匹配且路径已失效/类型不符时移除对应插件（容器子项走 `removeChild` 归一化），随后 `refreshFolderEntries()`；`refreshFolderEntries()` 清空缓存并对 folder 行发 `FolderEntriesRole`、含文件夹子项的容器行发 `ChildrenRole`）、`setDataDirectory()` / `dataDirectory()`（由 `AppController` 注入 `AppSettings::dataDirectory`；空值/相对路径/非本地 URL 回退 `QStandardPaths::AppDataLocation`，仅决定后续拖出目标根目录）、位置/尺寸/子项更新（`beginItemDrag` / `moveItem` / `finishItemDrop` / `resizeItem` / `resizeChild` / `finishChildDrag`）、折叠状态更新（`setCollapsed` / `setChildCollapsed`，立即保存）、删除插件（`removeItem` / `removeChild`，立即保存并按容器析构规则归一化，同时删除被移除条目的实例目录）、容器自动换行布局与子项重排、容器子项不足两个自动删除（单子项恢复顶层）、`desktop.json` 读写（根 `pageCount` 为派生值 = 有插件页数 + 1、加载时按条目重算，根 `currentPage` 持久化，条目可选 `page`（压缩后的页索引）仅在大于 0 时写入；模板插件记录 `pluginId` + `instanceId`，内置插件仅记录 `pluginId` 且不写 `instanceId`；含可选 `path` 与文件夹可选 `filter`；加载时按条目 `page` 升序压缩为连续有插件页并追加末尾空页，旧数据无页面字段时全部条目归入第 0 页、无 `currentPage` 默认第 0 页；旧数据中缺 `instanceId` 的模板插件加载时复制模板迁移并回写）；`availablePlugins()` 每次刷新模板目录并过滤容器模板供市场展示；`folderSettingsData(row, childIndex)` / `applyFolderSettings(row, childIndex, settings)` 读写已有文件夹绑定路径与扩展名过滤条件（校验、修改顶层或容器子项、立即刷新并写盘）；按过滤类型只读列出绑定目录直接子文件与子文件夹（元数据 + 系统图标；条目含 `modifiedMs`/`sizeBytes`，子文件夹 `sizeBytes=-1`，均来自既有目录枚举的 `QFileInfo`，不额外读盘、不读文件内容；上限 100 项，带缓存，无定时器/监听）；语言切换时刷新名称并发出变更通知；按模板清单/内置定义提供标题栏/背景显隐与文件/文件夹名称/图标源；`activePluginIds()` 返回全部桌面页引用的插件 id 集合 |
| `src/core/DesktopSnap` | C++ | 无副作用纯函数：根据被拖组件、其它组件矩形、桌面视口、8px 阈值与 `kGap = 8px` 计算磁吸后的坐标与边界夹取（相邻边与桌面边界留 8px，同边/中线精确） |
| `src/core/DesktopResize` | C++ | 无副作用纯函数：根据起始矩形、`dx`/`dy`、拖拽边/角（`Edges`）、最小/最大尺寸、视口与 8px 边距约束计算缩放后的矩形；`edgesFromHandle` 集中映射手柄名到边集合 |
| `src/core/DesktopPlacement` | C++ | 无副作用纯函数：矩形重叠尺寸与深度（`overlap`，深度=横向/纵向重叠较小值）、24px 轻微/严重阈值判定、按穿透较小轴弹开到最小 8px 间距并夹取视口（`pushApart` / `pushOutOfAll`）、容器自动换行网格布局（`flowLayout`） |
| `src/core/PluginRegistry` | C++ | 维护模板、内置插件与实例三类信息：只读模板目录 `plugin-templates/<id>/`（每模板 `plugin.json` + QML 脚本，扫描时要求目录名与清单 `id` 一致，`refreshTemplates()` 供插件市场重新读取）、内置插件 `file`/`folder`（元数据内置于 `PluginRegistry`，`builtinInfo` / `containsBuiltin` / `builtinIds`，QML 为应用 qrc 资源，不进入模板目录且不可模板实例化）与可写用户插件目录（仅模板插件实例，每个实例目录为模板完整副本，目录名唯一 `instanceId = <id>-<8位hex>`，清单 `id` 仍为模板 id）。解析清单尺寸/能力字段与 `script`、`titleBarVisible`（`always` / `never` / `whenLargerThan`）、`backgroundVisible`、`usesFileIcon`；提供模板/内置/实例查询、`installInstance(templateId)` 递归复制生成唯一实例、`removeInstance(instanceId)` 递归删除实例目录及索引、名称/描述本地化（模板与内置均支持）；不加载动态库，`widgetSource()` 对模板/实例返回入口 QML 的本地文件 URL，对内置插件返回应用 qrc URL；未引用模板不复制 |
| `src/core/FileIconProvider` | C++ | `QQuickImageProvider`（`Pixmap`）：为 QML `Image` 提供 `image://fileicon/generic/<file\|folder>` 通用图标与 `image://fileicon/path/<base64url>` 真实文件/文件夹系统图标；内部 `QFileIconProvider` 在首次请求时才创建，按请求尺寸夹取在 16–128px 并以显式 DPR=1.0 取图源，裁掉透明留白后等比居中到统一方形画布（jumbo 图源有效内容过小时回退 48px EXTRA_LARGE 图源，保证不同文件类型图标视觉大小一致且不残留 256px 大图），路径失效时回退通用文件图标；不读取文件内容 |
| `src/sdk/DeskSDK` | C++ | 插件 SDK 门面：`QML_ELEMENT` + `QML_SINGLETON`，`AppController` 构造单实例（`DeskSDK(this, m_settings)`）并作为 QML 根上下文属性 `deskSDK` 注入（早于 `WindowManager` 加载主窗口）；持有四个只读子模块属性 `sys` / `file` / `net` / `db`，可选 `AppSettings*` 注入 `DeskSdkSys` 供 `dataDir` 跟随设置；所有公开接口带完整中文 Doxygen 注释，返回统一结果映射 `{ok, error, ...}` |
| `src/sdk/DeskSdkSys` | C++ | 系统模块 `deskSDK.sys`：`CONSTANT` 只读属性 `appName` / `appVersion` / `platform` / `homeDir` / `tempDir`；`dataDir` 为动态只读属性（`NOTIFY dataDirChanged`，优先读取注入的 `AppSettings::dataDirectory`，为空/未注入时回退 `AppSettings::defaultDataDirectory()`；注入 `AppSettings` 时监听 `dataDirectoryChanged` 并转发 `dataDirChanged()`）、`currentDateTime`（`QDateTime`，读取始终返回当前本地时间并按 `currentDateTimeChanged` 通知刷新）与 `env(name[, defaultValue])`；共享时间源 `watchTime([intervalMs])` / `unwatchTime(watchId)` 管理订阅，仅存在订阅时懒创建**单个**按时间边界对齐的单次 `QTimer`（`Qt::PreciseTimer`），每次触发先发 `currentDateTimeChanged()` 再按当前时刻对齐下一次周期，最后一个订阅退订即 `stop()`；未订阅不创建计时器、不缓存可变系统状态；离线时区 API `availableTimeZones()`（基于 `TimeZoneCatalog::allIds()` 的 `{id, isSystem}` 列表，共 105 项，按 UTC 偏移升序，仅本地偏移项 `isSystem=true`，不枚举 `QTimeZone::availableTimeZoneIds()` 系统时区库，不缓存、不联网）与 `timeZoneNow(timeZoneId)`（返回指定时区当前年月日时分秒/星期/UTC 偏移快照，空串/纯空白=系统本地固定偏移 ID，显式 ID 仅接受目录内规范 ID，目录外或无效 ID 返回 `{ok:false,error}`，固定偏移无夏令时） |
| `src/sdk/DeskSdkFile` | C++ | 文件模块 `deskSDK.file`：同步小文件 API `exists` / `stat` / `readText` / `writeText` / `list` / `mkdir` / `remove`；路径仅接受绝对本地路径或 `file://` URL；读取默认上限 1 MiB（最大 8 MiB）、写入上限 8 MiB、列表默认 1000 项（最大 5000 项）；`writeText` 用 `QSaveFile` 原子写；`remove` 拒绝文件系统根目录 |
| `src/sdk/DeskSdkNet` | C++ | 网络模块 `deskSDK.net`：`request(options)` 返回请求 id，`finished(requestId, response)` 异步回报，`cancel` / `cancelAll` 取消；仅 http/https、GET/POST/PUT/PATCH/DELETE/HEAD；`QNetworkAccessManager` 首次请求才创建；用 `QNetworkRequest::setTransferTimeout` 实现超时（无轮询 Timer）；响应体默认上限 4 MiB（最大 16 MiB）；析构中止未完成请求 |
| `src/sdk/DeskSdkDb` | C++ | 数据库模块 `deskSDK.db`：`open(name[, path])` / `close` / `isOpen` / `query` / `exec`（SQLite，`QSQLITE`）；连接名 `[A-Za-z0-9_-]{1,64}`，连接名加 `teakdesk-sdk-` 前缀避免与宿主冲突；`:memory:` 或绝对本地路径/`file://` URL，自动创建父目录；参数为 `?` 位置列表；单条 SQL 一次调用；析构关闭全部连接 |
| `src/sdk/DeskSdkUtils` | C++ | SDK 内部共享纯函数：结果映射构造、本地路径/`file://` URL 解析与校验、数值夹取与时间步长常量（默认 1000 ms、夹取 1000–60000 ms）等，供 Sys/File/Net/Db 复用，不单独暴露给 QML |
| `plugin-templates/<id>/` | QML/JSON | 内置 QML 脚本插件模板（`weather` / `clock` / `container`）：`plugin.json` 清单、入口 QML 脚本（如 `<Widget>.qml`，`import TeakDesk` 使用 `PluginPlaceholder`）与可选图片/图标资源；根项目构建时整目录复制到 `build/<preset>/plugin-templates/`；每个模板可被多次添加，每次复制为独立实例。`file` / `folder` 不属于模板目录，见 `src/ui/components/FileWidget.qml` / `FolderWidget.qml`（内置插件） |
| `src/ui/components/FileWidget.qml` / `FolderWidget.qml` | QML | 内置插件 `file` / `folder` 的界面：随 `qt_add_qml_module` 编译为 `qrc:/qt/qml/TeakDesk/src/ui/components/...`，由 `PluginRegistry` 内置元数据引用；不复制到用户插件目录、不写 `instanceId`。`FolderWidget` 的条目由 `{name, iconSource, path, isDir, modifiedMs, sizeBytes}` 构成：文件与子文件夹条目均可本地选中（单击单选、Ctrl+单击切换、Shift+单击范围多选、Ctrl+Shift 叠加、空白区清除，选中显示 `bgSurfaceActive` + 1px `borderSelected`，不写盘，缩回紧凑态或失效路径被剔除）并支持双击发出 `entryOpenRequested`（经 `DesktopItem` 调 C++ `openFolderEntry` 校验后由 `AppController` 打开系统默认程序）；未选中条目悬停显示 `bgSurfaceHover` + 1px `borderSubtle` 覆盖层并以 `Theme.folderEntryHoverDuration`（120 ms）单次 `opacity` 淡入淡出，悬停开始/结束发 `entryHoverStarted`/`entryHoverEnded` 由 `DesktopSurface` 单次 500 ms `Timer` 延迟显示非交互 tooltip（文件名/修改时间/大小，子文件夹大小 `—`），离开/拖拽/滚动/折叠/切页/隐藏/销毁立即停止；（`FolderWidget` 连接 `entryContextMenuRequested(paths)` → `DesktopItem` 调 `DesktopLayout::showFolderEntriesContextMenu(row, childIndex, paths)`，连接 `backgroundContextMenuRequested()` → `DesktopItem` 调 `DesktopLayout::showPluginContextMenu(row, childIndex)`；插件卡片/标题栏/文件插件整卡右键同样调用 `showPluginContextMenu`，不触发左侧拖动逻辑）仅 `isDir=false` 且 `path` 非空的文件条目可拖出：移动超过 `Theme.space2` 启动拖拽并发出 `entryDragStarted` / `entryDragMoved` / `entryDragEnded`（本地坐标，松手落在自身范围内时 `canceled=true`），子文件夹条目不参与拖拽；`entryMouse` 接受 `Qt.LeftButton | Qt.RightButton`，右键按下未选中条目先改为单选并更新锚点、右键已选中条目保持选中集合，右键释放发 `entryContextMenuRequested(selectedPaths)`，不启动拖动 |
| `src/core/ThemeManager` | C++ | 模式 → 有效明暗（`light` / `dark`）；暴露 Q_PROPERTY；纯函数 `resolveTheme(mode)` |
| `src/core/LanguageManager` | C++ | 安装/卸载 `QTranslator`，调用 `QQmlEngine::retranslate()`，发出 `languageChanged()`；纯函数 `resolveLanguage(mode, uiLanguages)` |
| `src/core/MaterialBackend` | C++ | 抽象接口 `applyToWindow(QWindow*, theme, EffectiveMaterial)` / `detachWindow()` / `capabilities()`；工厂 `instantiate()`；纯函数 `resolveMaterial(requested, capabilities)`；`setRequestedMaterial` 更新有效材质并通知 QML |
| `src/core/AutoStart` | C++ | 开机自启静态接口 `setEnabled(bool)` / `isEnabled()`，各平台在 `src/platform/<os>/` 提供实现 |
| `src/core/ShellContextMenu` | C++ | 系统右键菜单静态接口 `show(QWindow*, const QStringList&)`（必须从平台层实现，Windows 原生、macOS/Linux 共用 `showFallback` 降级菜单）；`showFallback` 用 `QMenu` 提供“打开 / 在文件夹中显示 / 复制路径”，文案经 `QCoreApplication::translate("ShellContextMenu", ...)` 走 i18n |
| `src/core/DesktopContextMenu` | C++ | 主窗口空白区自定义右键菜单（宿主 `QMenu`，非平台实现）：`show(QWindow*, const QList<SystemNewType>&)` 弹出“刷新 / 新建 ▸（文件夹 + 系统新建类型）/ 设置”并返回所选动作、扩展名与显示名；文案经 `QCoreApplication::translate("DesktopContextMenu", ...)` 走 i18n；不新增 QML 菜单、`Timer`、动画或轮询 |
| `src/core/SystemNewTypes` | C++ | 系统支持的文件“新建”类型平台抽象静态接口 `available()`：Windows 枚举 HKCR 下带 `ShellNew` 子键的扩展名并用 `AssocQueryStringW` 取本地化类型名，按类型名排序后返回；macOS/Linux 返回空列表（降级仅“文件夹”）；平台实现位于 `src/platform/<os>/` |
| `src/core/Taskbar` | C++ | 任务栏图标平台适配静态接口 `hideIcon(QWindow*)`：Windows 由 `src/platform/win/WinTaskbar.cpp` 实现，在窗口显示前设置 `WS_EX_TOOLWINDOW`、清除 `WS_EX_APPWINDOW` 并应用扩展样式变化，使窗口不显示任务栏图标与 Alt+Tab 条目；仅由 `WindowManager` 对主窗口调用；macOS/Linux 为空操作降级（保留 Qt 窗口标志）；不新增 `Timer`/动画/轮询 |
| `src/core/DesktopLayer` | C++ | 桌面层窗口平台适配静态接口：`apply(QWindow*)` 使主窗口位于桌面底层且不受系统"显示桌面"影响（Windows 接管主窗口 Z 序策略：紧贴 Z 序最高的可见桌面窗口之上，并监听 explorer 桌面窗口的显示/隐藏/重排事件跟随其提升；macOS 桌面图标窗口层级 + `Stationary` 等行为；Linux X11 `_NET_WM_WINDOW_TYPE_DESKTOP` + `STICKY`/`BELOW`，Wayland 无协议降级），须在窗口首次显示前调用且可重复调用；由 `WindowManager` 仅对主窗口调用；不新增 `Timer`/动画/轮询 |
| `src/core/DesktopWatcher` | C++ | 系统桌面双击监听平台抽象（`QObject`）：`setEnabled(bool)` 幂等启停监听，仅在主窗口隐藏期间启用，检测到系统桌面空白区域左键双击后发出 `desktopDoubleClicked()`；`WindowManager` 连接该信号到 `showMain()` 并在主窗口 `visibleChanged` 时立即启停；平台实现位于 `src/platform/<os>/`（Windows 轻量 `WH_MOUSE_LL` 钩子 + 系统双击阈值 + explorer 桌面窗口判定 + `AccessibleObjectFromPoint` 排除桌面图标，macOS `NSEvent` 全局监听 + 窗口/无障碍图标判定，Linux 空操作降级）；不新增 `Timer`/动画/轮询/线程/第三方库 |
| `src/core/AutoStartManager` | C++ | 监听 `AppSettings::autoStartChanged` 并写入/移除系统自启项（启动时也按配置同步一次），失败记 `teakdesk.core` 警告 |
| `src/core/Logging` | C++ | 日志分类：`teakdesk.app` / `teakdesk.core` / `teakdesk.platform` |
| `src/platform/win/` | C++ | `WinMaterialBackend`：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_BLURBEHIND`，避免 `ACRYLICBLURBEHIND` 在 Win10 拖动窗口时发滞；拖动期间保持开启，不关闭/不重建）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`）；`WinAutoStart`：写/删 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 的 `TeakDesk` 值；`WinShellContextMenu`：`IContextMenu` 原生资源管理器右键菜单（同父目录多选 `SHBindToParent` + `IShellFolder::GetUIObjectOf` 多 PIDL；跨父目录 `SHGetDesktopFolder` + 完整 PIDL；`IContextMenu2/3` 菜单消息经 `QAbstractNativeEventFilter` 转发；原生 `GetCursorPos` 定位、`SetForegroundWindow`/`PostMessage(WM_NULL)`、`TrackPopupMenuEx` + `InvokeCommand`；使用 `shell32`/`ole32`/`uuid`）；`WinTaskbar`：主窗口设置 `WS_EX_TOOLWINDOW`、清除 `WS_EX_APPWINDOW` 移除任务栏与 Alt+Tab 图标；`WinDesktopLayer`：实测 Windows 10 的"显示桌面"并不最小化主窗口（窗口保持可见、未最小化），而是显示一个全屏桌面窗口 `WorkerW` 并把它提到 Z 序顶部，底层窗口被其盖住；把窗口挂接为桌面（`Progman`/`WorkerW`）子窗口的做法会导致窗口收不到鼠标输入并在切换时闪现，已否定。最终方案：Windows 下不使用 `WindowStaysOnBottomHint`（Qt 会强制 `HWND_BOTTOM`，把窗口压到 `Progman` 之下且无法跟随提升的桌面窗口），由 `apply` 安装 `QAbstractNativeEventFilter`（仅处理主窗口 HWND）接管 Z 序策略——任何 Z 序变更（`WM_WINDOWPOSCHANGING` 且非 `SWP_NOZORDER`）都把 `hwndInsertAfter` 设为 Z 序最高的可见桌面窗口（`Progman`/`WorkerW`，按 explorer 进程识别）的前一个窗口（`SetWindowPos` 的 `hWndInsertAfter` 语义为"位于其后/其下"，故取前驱才能紧贴其上方），并用 `SetWinEventHook`（`EVENT_OBJECT_SHOW`/`HIDE`/`REORDER`，`WINEVENT_OUTOFCONTEXT`，仅响应 explorer 桌面窗口）在显示桌面时按同一策略重新定位，使主窗口紧贴被提升的 `WorkerW` 之上而不被盖住、平时仍低于所有应用窗口；另用 `DwmSetWindowAttribute(DWMWA_TRANSITIONS_FORCEDISABLED)` 关闭过渡动画，并丢弃系统 `SC_MINIMIZE`、于 `WM_SIZE(SIZE_MINIMIZED)` 时立即 `SW_SHOWNOACTIVATE` 恢复作为兜底；全程不激活窗口、无轮询、无 Timer；共享助手 `WinDesktopWindow`（`WinDesktopWindow.h/.cpp`）集中维护 explorer 进程 ID、`Progman`/`WorkerW` 识别与最高可见桌面窗口/前驱计算供 `WinDesktopLayer` 与 `WinDesktopWatcher` 复用；`WinDesktopWatcher`：主窗口隐藏期间安装 `WH_MOUSE_LL` 低级鼠标钩子，按 `GetDoubleClickTime()` 与 `SM_CXDOUBLECLK`/`SM_CYDOUBLECLK` 判定左键双击（忽略注入事件），将桌面空白判定排队到主线程，用 `WindowFromPoint` + `GetAncestor(GA_ROOT)` 确认落在 explorer 桌面窗口且 `AccessibleObjectFromPoint` 角色非列表项/图形/链接（排除桌面图标）后发出信号，钩子回调不拦截原始事件，主窗口显示即 `UnhookWindowsHookEx`；链接 `oleacc`；`WinSystemNewTypes`：枚举 HKCR 下带 `ShellNew` 子键的 `.ext` 键，过滤非法扩展名后用 `AssocQueryStringW(ASSOCF_INIT_DEFAULTTOSTAR, ASSOCSTR_FRIENDLYDOCNAME)` 获取本地化友好类型名（失败回退扩展名），按类型名忽略大小写排序，失败返回空列表；链接 `shlwapi` |
| `src/platform/mac/` | ObjC++ | `MacMaterialBackend`：`NSVisualEffectView`（behindWindow）；`MacAutoStart`：写/删 `~/Library/LaunchAgents/com.teakdesk.TeakDesk.plist`；`MacShellContextMenu`：调用共享 `ShellContextMenu::showFallback`；`MacTaskbar`：`hideIcon` 空操作降级；`MacDesktopLayer`：取 `winId()` 对应 `NSView` 的 `NSWindow`，设置 `level = kCGDesktopIconWindowLevel + 1`（桌面图标之上、普通应用窗口之下）与 `collectionBehavior = Stationary \| CanJoinAllSpaces \| IgnoresCycle`（Mission Control / 显示桌面不推移该窗口，随所有空间显示），`isExcludedFromWindowsMenu = YES`、`hidesOnDeactivate = NO`；`MacDesktopWatcher`：主窗口隐藏期间通过 `NSEvent addGlobalMonitorForEventsMatchingMask:` 监听左键双击（`clickCount >= 2`），用 `CGWindowListCopyWindowInfo` 排除其它应用窗口覆盖、`AXUIElementCopyElementAtPosition` 尝试排除图标/静态文本角色（无辅助功能权限时自动降级），经主线程排队发出信号，停用时移除监听；`MacSystemNewTypes`：返回空列表（无统一 ShellNew 注册表，主窗口空白区右键“新建”仅保留“文件夹”） |
| `src/platform/linux/` | C++ | `LinuxMaterialBackend`：降级实现（半透明着色，无原生模糊）；`LinuxAutoStart`：写/删 `~/.config/autostart/teakdesk.desktop`；`LinuxShellContextMenu`：调用共享 `ShellContextMenu::showFallback`；`LinuxTaskbar`：`hideIcon` 空操作降级；`LinuxDesktopLayer`：仅 `xcb` 平台生效（`QGuiApplication::platformName() == "xcb"`），经 `QGuiApplication::platformNativeInterface()->nativeResourceForIntegration("connection")` 取 `xcb_connection_t*`，在显示前写入 `_NET_WM_WINDOW_TYPE = _NET_WM_WINDOW_TYPE_DESKTOP` 并把 `_NET_WM_STATE` 替换为 `STICKY + BELOW`（Qt 映射窗口时会合并而非覆盖该属性）；EWMH 桌面类型窗口不受"显示桌面"影响并由 WM 压在最底层；Wayland 无对应协议，不做任何操作（降级为普通底层窗口，显示桌面会隐藏）；链接 `libxcb`；`LinuxDesktopWatcher`：空操作降级（保持三端可编译，桌面双击显示主窗口不在 Linux 生效）；`LinuxSystemNewTypes`：返回空列表（同 macOS 降级，仅保留“文件夹”） |
| `src/ui/*.qml` | QML | 五个窗口（`MainWindow` / `SettingsWindow` / `PluginMarketWindow` / `FolderSettingsWindow` / `ClockSettingsWindow`）、`Theme.qml` 令牌单例、通用组件（含 `BaseWindow`、`DialogWindow`、`DialogCard`、`DialogListBox`、`DialogActionBar`、`DesktopSurface`、`DesktopItem`、`DesktopContainer`、`DesktopResizeHandle`、`PluginTitleBar`、`PluginPlaceholder`、`TextInputField`、`Checkbox`、`ScrollBar`、设置页 `GeneralSettingsPage` / `AppearanceSettingsPage`） |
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
| `storage/dataDirectory` | 本地绝对目录路径（字符串；`file://` URL 读取/写入时转本地路径，空值/相对路径/非本地 URL 回退默认，规范化 `QDir::cleanPath`） | `QStandardPaths::AppDataLocation`（`QDir::cleanPath` 规范化；异常空路径返回空串） | 应用数据目录：QML 属性 `AppSettings.dataDirectory`、只读常量 `defaultDataDirectory`；同时驱动 `deskSDK.sys.dataDir` 与文件夹列表拖出文件的保存位置 `<数据目录>/desktop`；不迁移既有 `settings.ini`/`desktop.json`/插件实例目录 |
| `clock/style` | `digital` / `analog` | `digital` | 桌面区时钟全局样式（未知值回退 `digital`） |
| `clock/timeZones` | 逗号分隔的 UTC/UTC 偏移规范 ID（`UTC` 或 `UTC±HH:MM`，覆盖 `-12:00` 到 `+14:00` 每 15 分钟一档，如 `UTC+08:00,UTC`） | 系统当前本地 UTC 偏移对应规范 ID（偏移 0 或系统时区不可用回退 `UTC`） | 时钟显示的时区列表（全局；仅接受 `TimeZoneCatalog` 目录内规范 ID，trim、忽略空与目录外 ID、去重保序；加载时旧 IANA 城市/`Etc/*` 与非规范固定偏移（如 `Etc/GMT-8`、`Asia/Shanghai`、`UTC+00:00`）按当前偏移迁移为等价规范 ID（如 `UTC+08:00`、`UTC`）；清理后为空回退本地偏移规范 ID；设置页/setter 至少保留一个时区；固定偏移无夏令时） |
| `clock/timeZoneNames` | JSON 对象字符串（键为 UTC/UTC 偏移规范 ID、值为自定义显示名称，如 `{"UTC+08:00":"北京"}`） | `{}`（空映射） | 时区自定义名称全局映射（QML 属性 `clockTimeZoneNames`，`QVariantMap`）；仅保存目录内且当前已选中的规范 ID，值 trim 且空名称视为未设置（删除映射项）；非法 JSON/非对象/非字符串值忽略；加载时旧时区键按 `TimeZoneCatalog` 迁移到规范 ID，显式规范键优先于迁移键；取消勾选某时区时同步清理对应项；映射为空时移除该键；未设置时时钟显示 UTC/UTC 偏移时区 ID |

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
  "pageCount": 3,
  "currentPage": 0,
  "items": [
    { "pluginId": "file", "x": 24, "y": 24, "width": 96, "height": 96, "path": "C:/Users/demo/notes.txt" },
    { "pluginId": "folder", "x": 160, "y": 24, "width": 320, "height": 200, "path": "C:/Users/demo/Pictures",
      "filter": { "extensions": ["png", "jpg"], "sort": "modified", "display": "list" } },
    { "pluginId": "container", "instanceId": "container-9c0d1e2f", "x": 160, "y": 96,
      "children": [
        { "pluginId": "weather", "instanceId": "weather-3a4b5c6d", "width": 260, "height": 180 },
        { "pluginId": "clock", "instanceId": "clock-7e8f9a0b", "width": 188, "height": 120, "path": "/home/demo/clock.txt" }
      ]
    },
    { "pluginId": "weather", "instanceId": "weather-9a0b1c2d", "page": 1, "x": 24, "y": 24, "width": 220, "height": 144 }
  ]
}
```

- 顶层条目包含 `pluginId`（模板 id 或内置插件 id `file`/`folder`）、坐标 `x`/`y`、可选 `page`（压缩后的桌面页索引，缺省 0，仅大于 0 时写入，加载时按页号升序压缩为连续页）；模板插件额外记录实例目录名 `instanceId`，内置插件不写 `instanceId`；普通插件可含尺寸 `width`/`height` 与 `collapsed`；容器条目含 `children` 子项数组（每项 `pluginId`、模板插件的 `instanceId`、可选 `width`/`height`、可选 `collapsed`、可选 `path`、文件夹可选 `paths`、文件夹可选 `filter`）与可选 `collapsed`，容器自身宽高由子项推导、不写入文件；名称、可缩放能力与最小/最大尺寸由实例清单（内置插件为内置元数据）决定，不写入文件。外部拖入产生的文件/文件夹条目写入本地绝对路径 `path`（顶层与容器子项一致，吸收/脱离/容器析构时随条目保留，重启后用于显示自带名称与系统图标；路径失效时仍按文件名显示并回退通用系统图标）。文件夹可绑定多个目录：`path` 为首个/主目录（决定插件名称与图标），绑定多个目录时额外写入 `paths`（全部绝对目录数组，第一项与 `path` 相同）；单目录仅写 `path`，加载时缺省 `paths` 回退 `path`。文件夹条目（顶层与容器子项）可含 `filter` 对象，字段为 `extensions`（小写无前导点扩展名数组，空=全部）、`recursive`（布尔，是否递归遍历子文件夹）、`sort`（`name` 按文件名升序 / `modified` 按修改日期降序，默认 `name`）与 `display`（`grid` 网格 / `list` 列表，默认 `grid`）；缺省或非法字段按默认值处理，默认过滤（`extensions` 为空且 `recursive=false`、`sort=name`、`display=grid`）时不写入 `filter`；写入时 `extensions` 恒写，`recursive` 仅在开启时写，`sort` 仅在 `modified` 时写，`display` 仅在 `list` 时写；`path`/`paths` 与 `filter` 随容器吸收/脱离/析构与持久化保留。不足两个子项的容器不写入文件。`collapsed` 缺省为 `false`，仅在 `true` 时写入；折叠只对当前显示标题栏的插件生效，有效高度为标题栏高度 24px，内容尺寸 `width`/`height` 始终保留展开尺寸，展开即恢复；不显示标题栏的插件忽略 `collapsed` 且不可折叠。
- 多桌面页字段：桌面页数始终等于“有插件的页数 + 1”，末尾始终保留一个空页，不设固定上限（空桌面 1 页；N 个有插件页时共 N+1 页）。根 `pageCount` 仅作为派生值写入并在加载时忽略旧值（按条目页号重新计算）；根 `currentPage` 为当前页索引（从 0 开始），缺省/负值/非数值回退 0，指向不存在/空页或越界时打开末尾空页；`items` 仍为扁平数组，所有页条目共用同一数组，条目可选整数 `page`（缺省 0，负值/非数值按 0，仅大于 0 时写入）。各页的组件、坐标、尺寸、折叠、容器与子项彼此独立。加载时把非空条目按旧 `page` 升序压缩为连续页 0..N-1，追加末尾空页 N；若旧 `currentPage` 对应某个原非空页则映射到其压缩后索引，否则打开末尾空页。旧版文件无 `page` 字段时全部条目归入第 0 页（有插件则 2 页、无插件则 1 页）、无 `currentPage` 时当前第 0 页；旧两页均有插件的文件加载后自动变为 3 页（第 2 页为空）。运行时向当前空页添加或拖入插件后自动追加新的末尾空页；删除某页最后一个插件后移除该空页、后续页整体前移，当前页落到新的末尾空页。MVP 不提供新增/删除页 UI，页码不设固定上限（受插件总数约束）。
- 加载时忽略文件缺失、解析失败、未知插件 id、非数值/非有限坐标；非法条目静默跳过，不影响其它条目。内置 `file`/`folder` 直接使用内置元数据（不读取/复制实例目录；若条目带有非空 `instanceId` 则视为异常并跳过），模板插件按 `instanceId` 查实例。容器子项全部非法/缺失导致容器为空时跳过该容器（不创建容器实例）；容器仅剩一个子项时析构为顶层普通条目并放在容器原左上角坐标（不创建容器实例）。旧版数据中缺 `instanceId` 的模板插件条目加载时从对应模板复制生成实例并回写 `instanceId`；条目指向的实例目录缺失、清单损坏或 `id` 与 `pluginId` 不一致时跳过该条目（容器跳过非法/未知/嵌套容器子项）。加载时按条目 `page` 归入旧页并按页号升序压缩为连续有插件页，再追加一个末尾空页；映射旧 `currentPage` 后把当前页条目载入模型，其余页（含末尾空页）保存在 `m_inactivePages`。
- 尺寸兼容：`width`/`height` 缺省或非法时回退插件默认尺寸；可缩放插件按清单最小/最大尺寸夹取；固定尺寸插件忽略持久化尺寸、始终使用默认尺寸。旧版 `version: 1` 只有 `pluginId`/`x`/`y` 的扁平 `desktop.json` 可直接读取（同样归入第 0 页）。
- 写入时机：添加插件后、外部拖入创建插件后（`dropUrls`）、应用文件夹设置后（`applyFolderSettings`）、文件成功移入文件夹后（移除文件插件并保存）、文件夹列表文件成功拖出后（新增顶层文件插件并保存）、拖动或缩放松手后（`finishItemDrop` / `finishChildDrag` / `commitItemPosition`）、切换折叠状态后（`setCollapsed` / `setChildCollapsed`）、通过标题栏菜单删除插件后（`removeItem` / `removeChild`）、切换桌面页时（`setCurrentPage`）；拖动/缩放过程中只更新内存模型，不逐帧写盘；使用 `QSaveFile` 原子写入并自动创建目录。
- 新增组件默认放入当前桌面页的两列网格：左列 `x=24`、右列 `x=272`，行起点 `y=24`、行步进 `176`，满两列换下一行；容器插件不可通过市场添加（`addPlugin` 拒绝 `isContainer` 插件）；`file`/`folder` 为内置插件，不在模板目录与市场中，仍可由外部拖入或内部 `addPlugin` 创建（不复制实例目录）。
- 外部拖入定位：`DesktopLayout::dropUrls` 仅接受 `QUrl::isLocalFile()` 且路径存在（`QFileInfo::isDir()` → `folder`，`isFile()` → `file`）的 URL，并跳过未知/容器/加载失败的插件；文件夹自动绑定该目录路径（过滤为默认不过滤），文件绑定该文件路径；插件中心对齐拖放点，先 `DesktopPlacement::clampToViewport` 保留 8px 边距，再 `pushOutOfAll` 避让当前桌面页已有顶层项（已有项位置不变，最小 8px 间距）；定位、防重叠与网格排布均按含名称换行额外高度的有效尺寸 `effectiveHeight`/`effectiveChildHeight` 计算，若弹开结果仍与任一项不足 8px 间距（常见于一次拖入多个项目、桌面边缘/行满时的往复弹开），则以理想落点为锚点按 `组件尺寸 + 8px` 步长生成覆盖视口的网格候选，选择离落点最近且与所有已有项保持 8px 间距的空槽位，从而保证多项目拖入自动排布、互不重叠；所有新项一次性 `beginInsertRows`/`endInsertRows` 追加到当前页并写盘；不读取文件内容，记录本地绝对路径 `path` 并写入 `desktop.json`。
- 文件夹设置与过滤：`FolderFilter` 保存 `extensions`（小写无点、去重，空=全部）、`recursive`（是否遍历子文件夹）、`sort`（`FolderSort::Name` 默认 / `FolderSort::ModifiedTime`）与 `display`（`FolderDisplay::Grid` 默认 / `FolderDisplay::List`）。`folderSettingsData(row, childIndex)` 返回目标文件夹当前设置：`path`（主目录）、`paths`（全部目录数组，主目录在首）、逗号连接的 `extensions`、布尔 `recursive`、字符串 `sort`（`"name"` / `"modified"`）与字符串 `display`（`"grid"` / `"list"`）。`applyFolderSettings(row, childIndex, settings)` 仅用于修改已有文件夹（顶层 `row >= 0, childIndex = -1` 或容器子项 `row >= 0, childIndex >= 0`）：校验目标合法；读取 `paths` 数组（兼容旧单个 `path` 字符串），逐项将 `file://` 转本地路径、trim 后要求非空且为存在目录，按绝对路径去重并保持顺序，全部通过后才写入；扩展名按逗号/分号/空格拆分并忽略 `*`（全部）；`recursive` 读取布尔值（缺省 false）；`sort` 仅接受 `"name"` / `"modified"`（缺省或非法回退 `"name"`），`display` 仅接受 `"grid"` / `"list"`（缺省或非法回退 `"grid"`）；失败返回 `{ok:false,error}`（错误文案走 `tr()`），成功时更新主路径 `path`（首个目录）、`extraPaths`（其余目录）与过滤、清空条目缓存、发出相应角色变更（容器子项重排并更新 `children`，顶层文件夹发送 `FolderEntriesRole` 与 `FolderDisplayRole`）并写盘。真实列表由 `folderEntriesFor(pluginId, path, extraPaths, filter)` 生成：仅 `folder` 且至少有一个有效根目录时按根目录顺序遍历；每个目录用 `QDir::entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)` 只读元数据（不含隐藏文件、跳过符号链接目录，不读取文件内容）：直接子文件夹始终作为条目加入且不受扩展名过滤影响，直接子文件按扩展名（忽略大小写）过滤；`recursive=true` 时继续递归其子目录，按规范路径记录已访问目录并在多根/嵌套根间按绝对路径去重，避免循环与重复条目；收集全部匹配条目后按 `filter.sort` 全局排序：`Name` 按名称忽略大小写升序（a-z，同名时按区分大小写名称与绝对路径稳定排序），`ModifiedTime` 按 `modifiedMs` 降序（近到远，非法/缺失时间排在最后，时间相同按名称升序），排序后截断至最多 100 项；每项 `{name, iconSource, path, isDir, modifiedMs, sizeBytes}`（`iconSource` 复用 `image://fileicon/path/<base64url>`，目录同样使用路径系统图标；`path` 为绝对本地路径、`isDir` 标识子文件夹，仅用于列表条目选择/双击打开校验、文件条目拖出校验与 QML 区分，不参与持久化；`modifiedMs`/`sizeBytes` 供悬停提示，来自既有 `QFileInfo`，不额外读盘）；结果按目录列表+扩展名+递归+排序方式缓存在 `m_folderEntriesCache`（显示方式不参与条目生成与缓存键，切换显示方式复用缓存），仅在设置变更、文件成功移入文件夹或文件夹列表文件成功拖出时清空，不轮询、不监听目录变化；模型角色 `folderEntries` 与 `folderDisplay`（以及子项数据同名字段）同步提供给 QML，显示方式变化时发 `FolderDisplayRole`/`FolderEntriesRole`，容器行经 `ChildrenRole` 刷新。文件夹列表滚动由插件 QML 自绘（纯 `QtQuick` `Flickable` + 共享 `ScrollBar`，`DesktopItem` 通过可选 `scrollBy(delta)` 接口将滚轮事件转发给插件），不引入动画或定时器。
- 文件/文件夹外观：插件清单或内置定义通过 `backgroundVisible` 声明是否绘制卡片底色与边框（内置文件/文件夹为 `false`，天气/时钟/容器为 `true`），通过 `usesFileIcon` 声明是否使用条目名称与系统图标（内置文件/文件夹为 `true`）。模型角色 `pluginName` 在路径非空且插件声明 `usesFileIcon` 时取 `QFileInfo(path).fileName()`，否则回退插件显示名；角色 `iconSource` 由 `DesktopLayout` 生成（有路径 → `image://fileicon/path/<base64url>`，无路径 → `image://fileicon/generic/<pluginId>`，非文件图标插件为空）；角色 `backgroundVisible` 取实例清单声明（缺失实例信息时默认 `true`），并通过 `DesktopContainer` 子项数据同步给子项；`path` 随吸收/脱离/容器析构保留，随模型一起持久化。宿主 QML 对 `backgroundVisible=false` 插件默认不绘制卡片底色，但文件夹插件（`pluginId === "folder"`）由 `DesktopItem` 绘制半透明底色 `bgFolderSurface`；紧凑态（不显示标题栏）静止无边框，文件夹列表态（无背景但 `titleBarVisible=true`）绘制与容器一致的 1px `borderStrong` 边框，按下/拖动/缩放中统一显示 `borderSelected` 边框。名称换行高度：`DesktopLayout::cardLabelExtraHeight` 对文件图标卡片态（`usesFileIconFor && !titleBarVisibleFor`，按原始宽高判定，保证文件夹 96×96 仍为图标态）用 `QFont`/`QFontMetricsF`/`QTextLayout` 按 `PluginPlaceholder` 的 12px Medium 字体、左右各 12px 内边距、最多两行、`WrapAtWordBoundaryOrAnywhere` 规则计算换行额外高度（不超过单行高度则 0），计入 `effectiveHeight`/`effectiveChildHeight`、`itemRect`、碰撞/磁吸/容器换行/拖入定位，但**不写入持久化尺寸**；结果按“显示名称 + 宽度”缓存在 `m_labelExtraCache`，避免拖动/缩放每帧重复文字排版，语言刷新 `retranslate()` 时清空。
- 当前页顶层数组顺序即当前页顶层项顺序（其余页按页号缓存，互不干扰）；容器内 `children` 顺序即自动换行顺序，拖动容器子项到另一槽位时按最近槽位重排并写回该顺序；不提供独立排序/删除字段；实例只从用户插件目录按 `instanceId` 读取，不加载其它路径文件；删除顶层项/子项（含容器析构、容器整体删除）时对不再被任何条目（含其它桌面页）引用的 `instanceId` 调用 `PluginRegistry::removeInstance()` 递归删除实例目录。
- 容器尺寸规则：容器仅在至少含两个子项时存在；子项少于两个时立即删除容器（仅剩一个子项则恢复为顶层普通条目并移到容器原左上角位置，为空则直接移除），不写盘；非空容器先以 `max(360, 最大子项宽度 + 16)` 为排版上限执行自动换行（显示标题栏且折叠的子项按标题栏高度 24px 计算，其余按含名称换行额外高度的有效高度计算），再把宽度收窄到实际占用最右边界 + 8（不保留右侧空列）；高度 `24(标题栏) + 8(上内边距) + 各行高度与 8px 行间距 + 8(下内边距)`；子项在容器内位置由 `DesktopPlacement::flowLayout` 计算并作为模型子项角色 `x`/`y`（容器根坐标）、`collapsed` 与 `titleBarVisible` 提供。
- 折叠语义：标题栏高度常量 `kPluginHeader = 24`（与 `Theme.pluginHeader` 及 `containerHeader` 布局一致）；标题栏显隐由清单 `titleBarVisible` 声明决定（按插件原始尺寸计算：`always` 恒为 true，`never` 恒为 false，`{"whenLargerThan":{"width":N,"height":M}}` 在 `width > N || height > M` 时为 true；天气/时钟/容器 `always`，文件 `never`，文件夹 `whenLargerThan` 96×96）；模型角色 `titleBarVisible` 标识当前是否显示标题栏，模型角色 `collapsed` 标识折叠状态，`ItemHeightRole`、子项数据/矩形、`itemRect` 与 `snapPosition` 均使用有效高度：显示标题栏且折叠时为 24px，否则为原始 `height` 加图标卡片名称换行额外高度（`cardLabelExtraHeight`；显示标题栏进入列表态或非文件图标卡片时为 0）；防重叠/弹开/容器自动换行/视口夹取全部基于有效高度；吸收/脱离/容器创建时保留 `collapsed` 标记，加载时若插件当前不显示标题栏则忽略并按未折叠处理；折叠中的顶层项、折叠容器及其子项拒绝 `resizeItem`/`resizeChild`（返回当前有效矩形）；不显示标题栏的插件拒绝 `setCollapsed`/`setChildCollapsed`；容器自身折叠时宽高按展开内容计算（保持展开后宽度与展开后内容信息），有效高度仅为标题栏 24px。

### 3.2 QML 脚本插件模板、内置插件与实例

- 模板目录：`plugin-templates/<id>/` 为内置 QML 脚本插件模板（`weather`、`clock`、`container`），每个目录含 `plugin.json` 清单、入口 QML 脚本（`script` 指向相对路径，如 `ClockWidget.qml`）与可选图片/图标资源；根 `CMakeLists.txt` 通过自定义目标在构建时整目录复制到 `${CMAKE_BINARY_DIR}/plugin-templates/`（不再使用 `add_subdirectory(plugins)`、动态库或 `TeakDeskPlugin.h`）。后续可由服务端数据整体替换该目录以更新内置模板。
- 内置插件：`file`（文件）与 `folder`（文件夹）属于内置插件，不走 QML 模板化，不放入 `plugin-templates/`，也不复制实例目录或写入 `instanceId`。其元数据内置于 `PluginRegistry::buildBuiltins()`（id、名称/描述/翻译上下文、默认/最小/最大尺寸、可缩放、标题栏/背景/系统图标能力、`container=false`、`isBuiltin=true`），QML 界面随应用资源编译：`src/ui/components/FileWidget.qml` 与 `FolderWidget.qml` 加入 `qt_add_qml_module(... QML_FILES ...)`，`widgetSource()` 返回 `qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml` / `FolderWidget.qml`；`installInstance("file"/"folder")` 返回空，模板扫描与实例扫描忽略保留 id。模板目录缺失时内置插件仍可用。
- 清单 `plugin.json`：

```json
{
  "id": "weather",
  "name": "Weather",
  "description": "Placeholder for a weather widget.",
  "translationContext": "WeatherPlugin",
  "script": "WeatherWidget.qml",
  "width": 220,
  "height": 144,
  "resizable": true,
  "minWidth": 180,
  "minHeight": 120,
  "maxWidth": 0,
  "maxHeight": 0,
  "titleBarVisible": "always",
  "backgroundVisible": true,
  "usesFileIcon": false
}
```

- 清单字段（模板/实例）：必填 `id`（模板目录名一致，实例中仍为模板 id）、`name`、`description`、`translationContext`、`script`（相对插件目录的现有 QML 文件）、`width`、`height`、`resizable`、`titleBarVisible`；可选 `minWidth`/`minHeight`（缺省等于默认宽高）、`maxWidth`/`maxHeight`（`0` 表示无插件内上限）、`container`（默认 `false`）、`backgroundVisible`（默认 `true`）、`usesFileIcon`（默认 `false`），任选越界/非法字段将跳过该模板/实例。`titleBarVisible` 取值为 `"always"`、`"never"` 或 `{"whenLargerThan":{"width":N,"height":M}}`（N、M 为正数，宽 > N 或高 > M 时显示）。`script` 不得为绝对路径或跳出插件目录。
- 模板与内置插件默认值：`weather` 220×144（可缩放，min 180×120，标题栏 `always`，占位外观）、`clock` 188×120（可缩放，min 160×100，标题栏 `always`，通过 `deskSDK.sys` 共享时间源与 `timeZoneNow()` 时区快照按全局样式显示所选时区（显示自定义名称，未设置时显示 UTC/UTC 偏移时区 ID）的时间/日期/星期，支持翻页数字（仅数字值变化时短时翻页动画，无循环/Timer）/静态表盘与多时区自动换行网格）、`container` 360×120（固定，`"container": true`，标题栏 `always`，仅由宿主自动创建/吸收，不进入插件市场；实际尺寸由子项自动计算）；内置 `file` 96×96（固定，标题栏 `never`，`backgroundVisible=false`、`usesFileIcon=true`，`FilePlugin` 文案、qrc `FileWidget.qml`）、内置 `folder` 96×96（可缩放，min 96×96，标题栏 `whenLargerThan` 96×96，`backgroundVisible=false`、`usesFileIcon=true`，`FolderPlugin` 文案、qrc `FolderWidget.qml`，图标/列表双态）。
- 用户插件目录与实例（仅模板插件）：默认 `QStandardPaths::AppDataLocation + "/plugins"`（测试中由 `DesktopLayout` 默认派生为测试 `desktop.json` 同级 `plugins/`）。`PluginRegistry::installInstance(templateId)` 把模板目录递归复制为唯一实例目录 `<templateId>-<8位hex>` 并解析实例清单（`instanceId` 为目录名，`id` 为模板 id）；模板可多次安装，每项拥有不同实例目录；实例自带完整清单/QML/资源，互不影响。`removeInstance(instanceId)` 从索引移除并递归删除目录。内置 `file`/`folder` 不通过模板实例化：无实例目录、`instanceId` 为空、持久化不写 `instanceId`；若加载到带非空 `instanceId` 的内置插件条目视为异常并跳过。`desktop.json` 模板插件条目保存 `pluginId`（模板 id）与 `instanceId`；加载时按 `instanceId` 查实例，无 `instanceId` 的旧模板插件数据用模板安装实例并标记迁移，加载结束后回写。实例缺失/清单损坏/`id` 与 `pluginId` 不一致时跳过该条目。删除条目/子项、容器析构或容器整体删除后，对不再被引用的实例调用 `removeInstance()` 删除文件与配置。
- 发现与本地化：`PluginRegistry` 扫描模板目录要求目录名与清单 `id` 一致、跳过不含 `plugin.json` 的目录；存在但解析失败时告警并跳过；保留 id `file`/`folder` 对应的残留模板或实例目录一律忽略。`refreshTemplates()` 在 `availablePlugins()` 读取市场列表时重新扫描模板目录；名称/描述用 `translationContext` + `QCoreApplication::translate()` 读取 `i18n/teakdesk_zh_CN.ts` 译文（模板与内置插件同样支持）；英文文案通过 `PluginRegistry.cpp` 中 `QT_TRANSLATE_NOOP` 锚点让 `lupdate` 提取（`ClockPlugin`/`ContainerPlugin`/`FilePlugin`/`FolderPlugin`/`WeatherPlugin` 上下文），模板 QML 文案由 `lupdate src plugin-templates` 提取。
- 按需创建与加载：市场列表与 `availablePlugins()` 只读模板清单并过滤 `isContainer`（`file`/`folder` 本就不在模板目录，市场仅列时钟/天气），不复制任何模板；`addPlugin()` 添加模板插件时复制模板生成实例，添加内置插件时不复制；`dropUrls()` 外部拖入创建文件/文件夹使用内置定义、不复制实例；`finishItemDrop()` 自动创建容器复制容器模板；`load()` 仅为旧数据中缺失 `instanceId` 的模板插件复制模板迁移。`DesktopItem` 的 `Loader` 按模型角色 `widgetSource` 加载插件 QML：模板插件为实例脚本的本地文件 URL（如 `file:///.../plugins/clock-1a2b3c4d/ClockWidget.qml`），内置文件/文件夹为应用 qrc URL（如 `qrc:/qt/qml/TeakDesk/src/ui/components/FolderWidget.qml`）；未引用/未创建的模板不复制、不解析脚本。
- 插件界面：插件 QML 根组件暴露 `pluginName`、`titleBarVisible` 与 `iconSource` 属性（文件夹额外暴露 `entries` 与 `displayMode`，宿主绑定模型 `folderEntries` 与 `folderDisplay`；默认复用 `PluginPlaceholder`，或自绘根组件并在内部复用 `PluginPlaceholder`），由 `DesktopItem` 的 `Loader` 按 `widgetSource` 加载并绑定；`DesktopItem` 暴露只读属性 `hostContentVisible`（`root.visible && widgetLoader.visible && Window.window !== null && Window.window.visible && visibility 非 Minimized/Hidden`，同时覆盖窗口隐藏、最小化、顶层折叠与容器折叠），若加载项声明了 `hostVisible` 属性则将其绑定到 `hostContentVisible`（时钟插件据此在内容实际可见时订阅共享时间源、不可见时退订）；若加载项声明了 `clockStyle` / `clockTimeZones` / `clockTimeZoneNames` 属性则分别绑定到 `AppSettings.clockStyle` / `AppSettings.clockTimeZones` / `AppSettings.clockTimeZoneNames`（全局样式、时区列表与自定义名称映射由宿主注入，插件不直接访问 `AppSettings`）。时钟模板 `ClockWidget.qml` 自绘根组件：声明 `pluginName`/`titleBarVisible`/`iconSource`/`hostVisible`/`clockStyle`/`clockTimeZones`/`clockTimeZoneNames`，绑定 `deskSDK.sys.currentDateTime` 并以它作为依赖，对 `clockTimeZones`（为空时回退系统本地时区 `""`）逐项调用 `deskSDK.sys.timeZoneNow(id)` 生成每秒刷新的时区快照数组；`zoneDisplayName(entry)` 优先取 `clockTimeZoneNames[id]` 去空白后的非空名称，否则回退 `entry.timeZoneId`（仅按 UTC/UTC 偏移时区 ID 展示与选择）；`clockStyle` 经 `Loader` 在数字与表盘两个内联组件间切换：数字样式为翻页时钟（无 `Timer`/循环，仅数字值变化时单次约 200 ms 翻页动画），`FlipDigit` 以 `Theme.clockFlipCardTop/Bottom/Seam/Border` 绘制上下半卡、中缝与圆角描边，复用 `FlipHalf` 半卡与两个 `Rotation` 翻页薄片（旧上半 0°→-90°、新下半 90°→0°，单程 `Theme.clockFlipHalfDuration`，初始加载/样式切换/尺寸变化不播放），`FlipClock` 顶部为 `HH:mm` 四张大翻页卡（`Theme.clockFlipBigWidth/Height`；四张卡取 `formatHourMinuteDigits` 返回的 4 位 `HHmm` 纯数字，冒号由独立图元绘制）与 accent 冒号、右侧底部对齐两张秒数小翻页卡（`Theme.clockFlipSecondsWidth/Height`），下方依次居中显示名称（`fontBody`、`fontWeightMedium`、`textPrimary`，单行省略）与日期 `yyyy-MM-dd` + 本地化星期（`fontCaption`、`textSecondary`）；`FlipClock` 列宽取单元格文本宽且时间行相对列宽水平居中，避免标签撑满列宽后翻页数字贴左；数字样式统一使用自动换行 `Grid`（可用宽取 `gridWidth = max(0, flick.width - 2 * scaledSpace2)`，列数按 `(gridWidth + gridGap) / (flipBaseWidth * contentScale + gridGap)` 计算，其中 `flipBaseWidth` 由翻页尺寸与 `Theme.space1` 推导、`gridGap = scaledSpace2`，单列时居中占满 `gridWidth` 并保留左右 `scaledSpace2` 外间距），单元格缩放 `cellScale = clamp(min(contentScale, cellWidth / flipBaseWidth), Theme.clockMinScale, contentScale)`，每个时区一个 `FlipClock`（名称与日期在下方），内容超出视口时可通过 `Flickable` 滚轮滚动；表盘按自动换行 `Grid`（同样使用 `gridWidth = max(0, flick.width - 2 * scaledSpace2)` 并保留左右外间距，列数按 `gridWidth` 与 `analogCellWidth = clockAnalogCellWidth * labelScale`（`labelScale = min(contentScale, clockLabelMaxScale)`，文字与单元格基准宽达到上限后不随高度继续放大，避免把多时区挤成单列）计算；单时区块宽取 `max(analogCellWidth, gridWidth)` 铺满可用网格宽，多时区块宽取 `max(analogCellWidth, dialSize)`（表盘较小时按基准宽紧凑排列，表盘随高度放大时块跟随表盘增大）并整体居中，块间距 `scaledSpace2`，避免单元格均分拉宽导致多个时钟间距过大、同时保证多时钟表盘同样随卡片高度放大；实际表盘边长按每列可用宽度 `maxCellWidth = (gridWidth - (列数 - 1) * scaledSpace2) / 列数`、内容区高度扣减上下内边距（`dialVerticalInset = scaledSpace1 / 2`）/表盘到标签间距 `scaledSpace1`/标签列隐式高度后的可用值及 `clockDial * clockMaxScale` 取小动态填充，减少单时区/大卡片外圈留白；表盘始终在上、标签始终在下，不因宽卡片切换为左右并排）显示静态圆形表盘（`bgSurface`、`radiusFull`、`borderStrong` 外框、12 刻度与 `rotation` 绑定的时/分/秒针，无动画），下方复用 `ZoneCaption` 依次居中显示名称与日期/本地化星期（与数字样式一致，标签缩放取 `min(clockScale, clockLabelMaxScale)` / `labelScale` 上限），内容超出可滚轮滚动（插件暴露 `scrollBy(delta)` 供宿主 `DesktopItem.dragArea.onWheel` 转发）；数字与表盘 delegate 均以固定数量模型 + 索引绑定避免每秒重建；通过 `watchTime()`/`unwatchTime()` 在 `Component.onCompleted`、`hostVisible`/窗口可见性变化与 `Component.onDestruction` 维护订阅；不含 `Timer`/网络/硬编码令牌，仅数字翻页在数字值变化时播放单次短时动画（见 `docs/UI_DESIGN.md` 第 6 节）。`titleBarVisible` 为真时 `DesktopItem` 顶部按需加载 `PluginTitleBar`（标题居中、设置/折叠按钮，按钮不参与键盘焦点且间距 `space1`），插件本体从标题栏下方开始，为假时不创建标题栏且插件本体占满整个组件。设置按钮点击弹出纯 QML 菜单（挂到 `Window.contentItem`，不引入 `QtQuick.Controls`），含"设置"与"删除"项：文件夹插件（顶层或容器子项）点击"设置"调用 `WindowManager.openFolderSettings(row, childIndex)` 打开文件夹设置对话框，其它插件"设置"为占位无动作；删除信号由宿主调用 `DesktopLayout.removeItem` / `removeChild`。`DesktopItem` 按模型角色 `backgroundVisible` 与 `pluginId` 决定底色：`backgroundVisible=true` 使用 `bgSurfaceActive`，文件插件（`pluginId === "file"`）透明无底色，文件夹插件（`pluginId === "folder"`）使用半透明底色 `bgFolderSurface`；紧凑态静止无边框，文件夹列表态（显示标题栏）绘制容器式 `borderStrong` 边框，按下/拖动/缩放中统一为 `borderSelected` 边框；并把模型角色 `iconSource` 绑定到插件根组件。内置文件/文件夹插件紧凑态（`src/ui/components/FileWidget.qml` / `FolderWidget.qml`）复用 `PluginPlaceholder` 以 64px 系统图标显示实际名称（无占位图元方框）；`FolderWidget.qml` 列表态按 `titleBarVisible` 切换为真实文件与子文件夹条目（按 `displayMode` 网格卡片（72×84 纵向固定卡片，36px 系统图标 + 最多两行名称省略），或整行列表：24px 系统图标 + 单行名称；按 `entries` 显示；未选中无底色无边框，选中显示 `bgSurfaceActive` 底色与 1px `borderSelected` 描边，未选中悬停显示 `bgSurfaceHover` + 1px `borderSubtle` 并以 `Theme.folderEntryHoverDuration`（120 ms）单次 `opacity` 淡入淡出；悬停停留 `Theme.folderTooltipDelay`（500 ms）后由 `DesktopSurface` 显示非交互 tooltip（文件名、修改时间、大小；子文件夹大小 `—`）；为空时显示本地化空提示）；条目支持本地选择（单击单选、Ctrl+单击切换、Shift+单击范围多选、Ctrl+Shift 叠加、点击空白清除）与双击打开（双击发 `entryOpenRequested` 信号，由宿主 `DesktopItem` 调 C++ `DesktopLayout::openFolderEntry` 校验，经 `AppController` 使用 `QDesktopServices` 调起系统默认程序；插件不直接访问系统 API），不读取文件内容；选择状态仅 QML 本地临时保存、不写 `desktop.json`；拖出仍仅文件条目。`DesktopSurface` 与 `DesktopContainer` 将模型角色 `pluginId`、`folderEntries`、`folderDisplay` 传递给 `DesktopItem`（容器子项的 `folderEntries` 经 `childItems` 与并行 JS 数组同步、`folderDisplay` 经 `ListModel` 同步）。插件 QML 通过 `import TeakDesk` 使用 `Theme` 令牌与 `PluginPlaceholder`；内置 `file`/`folder` 的 QML 位于 `src/ui/components/`；模型 `pluginId` 为模板 id 或内置插件 id，宿主持久化/文件夹逻辑继续按 `folder`/`file` 判断。
- 模板与用户目录解析：`DesktopLayout::defaultTemplateDirectory()` 优先可执行文件同级 `plugin-templates/`；macOS 追加 `../PlugIns/plugin-templates` 与开发构建的 `../../../plugin-templates`；Linux 追加 `../lib/teakdesk/plugin-templates`。`DesktopLayout::defaultUserPluginDirectory()` 返回 `QStandardPaths::AppDataLocation + "/plugins"`。测试通过编译宏 `TEAKDESK_TEST_TEMPLATE_DIR` 显式传入构建目录 `plugin-templates/`，用户插件目录默认落在临时 `desktop.json` 同级 `plugins/` 下保证隔离。
- 缩放与吸附：`DesktopResize` 纯函数按 `Edges`（left/right/top/bottom）保持对边固定，结合插件最小/最大尺寸、视口尺寸与 8px 边距计算新矩形；`DesktopSnap` 在相邻边对边时使用 ±`kGap`（8px）目标线，桌面边界目标线为 8px 与 `viewport - 8px`，同边/中线仍为精确目标线；夹取范围亦保留 8px 边距。
- 文件拖入文件夹（松手拦截）：`DesktopLayout::findFolderDropTarget(items, dropRect, &folderPath)` 在全部顶层项与未折叠容器的子项中查找与文件落点矩形（`child.width` × `effectiveChildHeight` / `itemRect`）满足 `DesktopPlacement::isDeepOverlap`（深度 >24px）且主目录 `path` 非空的 `folder` 插件，多个命中时按重叠深度最大者；仅扫描当前页内存模型，不读取目录/文件内容。`finishItemDrop` 对顶层 `file`、`finishChildDrag` 对容器内 `file` 子项在防重叠/重排/建容器之前调用该查找，命中后调用共享 `moveFileToDirectory(sourcePath, folderPath, false, &destinationPath)`（与文件夹列表文件拖出共用同一移动实现）：要求源与目标存在且分别为文件/目录，主目录用 `canonicalFilePath`、源目录用 `absoluteDir().canonicalPath()` 比较（Windows/macOS 忽略路径大小写），已在目标目录直接返回成功无操作；目标目录存在同名文件时由 `uniqueDestinationPath()` 自动重命名为 `name (1).ext`/`name (2).ext` 且不覆盖既有文件；优先 `QFile::rename`，失败回退 `QFile::copy` 后 `QFile::remove(source)`，删除源失败则移除副本并返回失败；成功时清空 `m_folderEntriesCache`、从工作副本移除该文件条目（子项移除后调用 `normalizeContainerAfterRemoval` 归一化容器）、`applyWorking(..., true)` 结构重置并写盘；失败时顶层将坐标恢复到拖动前 `dragOrigin` 并按差异持久化，子项保持原槽位与容器模型而不建容器；源/目标无效、源文件已失效或文件夹未绑定主目录（`path` 为空）不触发拦截，继续原有防重叠/重排流程；多目录文件夹仅使用主目录 `path`。
- 文件夹列表文件拖出与拖入文件夹：`DesktopLayout::dropFolderEntry(row, childIndex, entryPath, dropX, dropY, viewportW, viewportH)` 校验 `row`/`childIndex` 对应目标（顶层 `childIndex < 0` 或容器内 `folder` 子项；目标顶层/容器已折叠、非文件夹、未绑定主目录则拒绝），并通过 `folderEntriesFor` 校验 `entryPath` 是当前列表中 `isDir=false` 的真实文件条目（使用 `shortcut` 风格本地路径规范化与 `sameLocalPath` 比较）；松手点位于源文件夹矩形内（顶层 `itemRect`，容器子项按容器矩形 + 子项位置与有效高度计算）时拒绝，不修改文件、不创建任何目录。随后从模型后往前扫描全部顶层 `folder` 与未折叠容器内的 `folder` 子项，跳过源文件夹自身，取矩形包含落点且主目录 `path` 非空的目标（多个重叠命中取上层绘制者，返回目标主目录路径）；命中时调用共享 `moveFileToDirectory(sourcePath, targetFolderPath, false, &destinationPath)` 把真实文件移动/重命名到目标主目录（仅主目录 `path`；同名冲突 `uniqueDestinationPath()` 自动重命名且不覆盖；优先 `QFile::rename`，失败回退 `QFile::copy` 后删除源、删除源失败清理副本并失败）；成功不新增/移动桌面插件、不写 `desktop.json`，调用 `refreshFolderEntries()` 清空 `m_folderEntriesCache` 并只对 folder 行发 `FolderEntriesRole`、含 folder 子项的容器行发 `ChildrenRole` `dataChanged` 刷新源与目标列表；目标路径无效/非目录、源失效或移动失败返回 false，不改源也不回退 desktop；未命中文件夹时走原拖出逻辑：`moveFileToDesktopDirectory(sourcePath, m_dataDirectory, &destinationPath)`——`m_dataDirectory` 由 `setDataDirectory()` 规范化（空值/相对路径/非本地 URL 回退 `QStandardPaths::AppDataLocation`）；校验根路径后调用共享 `moveFileToDirectory(sourcePath, <dataDir>/desktop, true, &destinationPath)`（懒创建 desktop 目录；源目录与 desktop 规范路径相同时视为无需移动直接返回源绝对路径；`uniqueDestinationPath()` 按 `note.txt` → `note (1).txt` → `note (2).txt`（无扩展名/点开头文件名保持基础名）循环直至不存在；优先 `QFile::rename`，失败回退 `QFile::copy` 后 `QFile::remove(source)`，删除源失败则 `remove(destination)` 清理副本并返回失败）；成功后校验内置 `file` 元数据，清空 `m_folderEntriesCache`，用与 `dropUrls` 共享的 `placeNewItem`（先 `pushOutOfAll` 留 8px 间距，再不足 8px 时回退最近空网格位）在落点创建内置 `file` 顶层项（`path=destinationPath`，无 `instanceId`、不复制模板），追加到当前页、结构重置并写盘；失败保持模型不变不写盘；不读取文件内容、不逐帧 IO。
- 系统右键菜单：`DesktopLayout::showPluginContextMenu(row, childIndex)` 校验 row 与 childIndex 指向存在的顶层或容器子项 file/folder 插件（childIndex >= 0 时须为容器且索引有效）；绑定路径经 `folderEntryAbsolutePath` 规范化后存在且类型匹配（file 须 `isFile`、folder 须 `isDir`），通过后发 `pluginContextMenuRequested(absolutePath, row, childIndex)`；`showFolderEntriesContextMenu(row, childIndex, entryPaths)` 复用 `folderBindingAt` + `resolveFolderEntry(..., false)` 校验目标文件夹未折叠且每个条目仍在当前列表，再校验文件系统存在、去重保序（文件与子文件夹均可），非空时发 `folderEntriesContextMenuRequested(paths)`；`AppController` 连接信号调用平台 `ShellContextMenu::show(WindowManager::mainWindow(), paths)`。菜单关闭后 `finishPluginContextMenu(row, childIndex, path)` 核对模型位置仍匹配该路径：若目标路径已不存在或类型不符，顶层调用 `removeItem(row)`、容器子项调用 `removeChild(row, childIndex)`（按容器析构规则归一化并写盘）；无论是否移除都调用 `refreshFolderEntries()`。列表条目菜单关闭仅调用 `refreshFolderEntries()`。`refreshFolderEntries()` 清空 `m_folderEntriesCache`，对顶层 `folder` 行发 `FolderEntriesRole` `dataChanged`、对含 `folder` 子项的容器行发 `ChildrenRole` `dataChanged`，不写盘、不新增定时器或动画。Windows 平台实现见 `docs/ARCHITECTURE.md` 平台差异；同父目录多选用父 `IShellFolder::GetUIObjectOf` 多 child PIDL，跨父目录用桌面 `IShellFolder::GetUIObjectOf` 完整 PIDL，`IContextMenu2/3` 菜单消息经 `QAbstractNativeEventFilter` 在 `TrackPopupMenuEx` 期间转发并在 `InvokeCommand` 前移除；使用原生 `GetCursorPos` 定位，释放全部 PIDL/COM/菜单句柄。macOS/Linux 使用共享 `QMenu` 降级菜单（打开/在文件夹中显示/复制路径）。
- 主窗口空白区右键菜单：`DesktopSurface.qml` 的 `pageSwipeArea` 接收左右键，右键（不触发拖动/切页/双击隐藏）经 `canvas.mapFromItem` 换算为画布坐标后调用 `DesktopLayout::showDesktopContextMenu(x, y, canvas.width, canvas.height)`；C++ 校验有限数值与视口尺寸后发出 `desktopContextMenuRequested(x, y, viewportWidth, viewportHeight)`。`AppController` 连接该信号：调用 `DesktopContextMenu::show(WindowManager::mainWindow(), SystemNewTypes::available())` 弹出 C++ `QMenu`（刷新 / 新建 ▸ / 设置），返回后执行：`Refresh` → `DesktopLayout::refreshFolderEntries()`（仅清空缓存并通知当前页 folder 行与含 folder 子项容器行）；`NewFolder`/`NewFile` → `DesktopLayout::createDesktopEntry(extension, displayName, x, y, viewportWidth, viewportHeight)`；`Settings` → `WindowManager::openSettings()`。`createDesktopEntry` 将 `<数据目录>/desktop` 懒创建为创建目录（`storageRootPath` 规范化，空值/相对路径回退 `AppDataLocation`），文件夹名 `tr("New Folder")`、文件名 `tr("New %1").arg(displayName).ext`（`extension` 空=文件夹；扩展名与类型名过滤非法文件名字符），经 `uniqueDestinationPath` 同名重命名为 `name (1).ext`/`name (1)`；文件用 `QFile::open(WriteOnly | NewOnly)` 创建空文件；随后复用 `dropUrls({QUrl::fromLocalFile(createdPath)}, x, y, viewportWidth, viewportHeight)` 在当前页按落点居中/8px 避让/视口夹取创建内置 `file`/`folder` 插件并写盘，成功调用 `refreshFolderEntries()`；任一步失败回滚刚创建的占位文件/文件夹、不改模型不写盘，返回 `{ok, path, error}` 由 `AppController` 记 `teakdesk.app` 警告。插件卡片/容器/标题栏/文件夹列表自带的左右键消费位于上层，不会冒泡到空白区菜单；容器 `bodyBlocker`、`headerDrag` 与 `DesktopResizeHandle` 扩展为消费右键（左键功能按 `leftPressed` 隔离）；右键不新增 `Timer`/动画/轮询。
- 文件夹列表条目选择与双击打开：`FolderWidget` 维护 QML 本地临时选择状态 `selectedPaths`（条目路径数组）与 `selectionAnchorPath`（不写 `desktop.json`，`entries` 变化时剔除已失效路径，组件重建重置）；文件与子文件夹条目均可选中，左键按下按修饰键更新选择（无修饰单击单选并设锚点、Ctrl+单击切换并更新锚点、Shift+单击从锚点到当前项按列表顺序连续选中并替换现有选择、Ctrl+Shift 在原选择上叠加、点击列表空白区清除），选中样式为 `Theme.bgSurfaceActive` 底色与 1px `Theme.borderSelected` 描边（无动画）；双击条目发 `entryOpenRequested(path)`，`DesktopItem` 调用 `DesktopLayout::openFolderEntry(row, childIndex, entryPath)`：C++ 复用文件夹目标解析与条目校验（目标为顶层/容器子项文件夹且未折叠、条目仍在 `folderEntriesFor` 当前列表中、路径存在于文件系统，文件与子文件夹均可），通过后发出 `folderEntryOpenRequested(path)`；`AppController` 连接该信号并以 `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` 调起系统默认程序（文件→默认应用，子文件夹→系统文件管理器）；校验失败静默不动作、不写盘、无动画/`Timer`；文件条目拖出仍只允许 `isDir=false` 且忽略选择集合（仅拖当前按下条目），子文件夹不参与拖出。
- 文件夹列表条目悬停与延迟提示：`FolderWidget` 条目 `MouseArea` 开启 `hoverEnabled`；未选中条目悬停覆盖层（`bgSurfaceHover` + 1px `borderSubtle`）只在鼠标进入/离开时对 `opacity` 做单次 `Theme.folderEntryHoverDuration`（120 ms）`Easing.OutCubic` 淡入淡出（选中态保持 `bgSurfaceActive` + `borderSelected` 静态优先，不做位移/缩放/布局动画、不循环、不用 `Timer`）；条目悬停进入/移动/离开发 `entryHoverStarted` / `entryHoverMoved` / `entryHoverEnded`，`DesktopItem` 映射到画布后调用 `DesktopSurface.showEntryHover` / `moveEntryHover` / `hideEntryHover`；`DesktopSurface` 使用单个单次 `Timer`（`repeat: false`、`interval: Theme.folderTooltipDelay`=500 ms，仅等待期间运行）到时在画布 `z: 30` 显示非交互 tooltip（`enabled: false`，`bgSurface` + 1px `borderStrong`、`radiusMd`，文件名/修改时间 `yyyy-MM-dd HH:mm`/大小自动 B/KB/MB/GB，子文件夹大小 `—`；显示在鼠标指针右下方（水平/垂直偏移 `space2`，随指针在条目内移动实时更新；右侧超出画布时夹取、底部空间不足时翻到指针上方并在画布内夹取）），离开/拖拽/滚动/折叠/切页/窗口隐藏/销毁立即隐藏并 `stop()`，非轮询；元数据 `modifiedMs`/`sizeBytes` 随 `folderEntriesFor` 缓存（来自既有 `QFileInfo`，不额外读盘/不读文件内容/不监听外部修改）。
- 防重叠与容器（松手处理）：`DesktopPlacement` 定义重叠深度 `min(overlapWidth, overlapHeight)` 与阈值 24px；拖动按下（或首次 `moveItem`）记录被拖项拖动前左上角 `dragOrigin`；顶层拖动松手调用 `DesktopLayout::finishItemDrop(row, viewportW, viewportH)`：轻微重叠（深度 ≤24）中，若与另一顶层项（普通插件或容器）的重叠深度 >8px 且 ≤24px，并且沿水平（中心 x 相对大小）或垂直（中心 y 相对大小）方向相对拖动前发生翻转（容器可参与），则被拖项占据对方原左上角位置，非拖动项紧邻排在被拖项朝拖动前来向的一侧（从右/下方来越过则在其右/下方，从左/上方来越过则在其左/上方），保持 8px 间距并与被拖项左/上边对齐（同时穿越两轴时取重叠较浅轴），保留各自尺寸、内容与折叠状态并夹取视口（夹取后仍重叠则按 8px 弹开）；其余轻微重叠（含深度 ≤8px 或未穿越）沿穿透较小轴弹开到 8px 间距并夹取视口；严重重叠（>24）时两个普通插件创建容器（仅收纳触发创建的这两个插件，原有顺序作为子项顺序、容器位于两者包围盒左上并夹取视口；新容器若与其它顶层项重叠，保持新容器位置并调用 `resolveNewContainerOverlaps` 将重叠的其它顶层项依次按 `pushOutOfAll` 弹开留 8px 间距，不吸收其它插件），拖到已有容器上则吸收为子项；容器拖动到普通插件上严重重叠时吸收，容器与容器不嵌套改为弹开；已有容器增容后与其它顶层项重叠按弹开处理。容器子项拖动松手调用 `finishChildDrag(containerRow, childIndex, absX, absY, viewportW, viewportH)`：子项中心在容器矩形内时按子项中心到现有槽位中心的最近距离确定目标槽位，移动 `children` 顺序并 `relayout`（未改变顺序则仅回到自动布局），保存顺序；中心在容器外则脱离容器、先与原子项弹开，再追加为顶层项并参与防重叠；若脱离后容器只剩一个子项则删除容器并把剩余子项恢复为顶层并移到容器原左上角位置，为空则直接删除（结构重置并保存）。删除接口：`removeItem(row)` 删除顶层行（删除容器时连同其子项整体移除）；`removeChild(containerRow, childIndex)` 删除容器子项后复用同一容器归一化逻辑（剩余 ≥2 重新自动换行并发 `dataChanged`，剩余 1 析构为顶层并移到容器原左上角，剩余 0 移除容器），立即写盘。子项缩放调用 `resizeChild(...)` 按插件约束及容器/视口剩余空间更新尺寸，随后重排容器并发出容器行 `ChildrenRole`/尺寸变更；容器不可手动缩放。结构变化（创建/吸收/脱离/删除容器）使用模型重置通知 QML，单行位置/尺寸/子项顺序变化使用 `dataChanged`。

### 3.3 插件 SDK 门面（deskSDK）

- 定位：所有 QML 插件（模板插件与内置文件/文件夹）需要调用宿主 C++ 能力时，统一通过 QML 根上下文对象 `deskSDK` 访问，不直接访问 `AppSettings` / `DesktopLayout` / `WindowManager` 等宿主单例，也不直接调用平台 API；无需额外 `import`。`deskSDK` 由 `AppController` 创建并持有（`DeskSDK` 同时以 `QML_ELEMENT` + `QML_SINGLETON` 类型名 `DeskSDK` 注册），在 `WindowManager` 构造加载 QML 前通过 `QQmlEngine::rootContext()->setContextProperty("deskSDK", sdk)` 注入；QML 侧只保证访问 `deskSDK.sys` / `deskSDK.file` / `deskSDK.net` / `deskSDK.db`，四个子模块类标记 `QML_ANONYMOUS`、由 `DeskSDK` 以父子所有权创建，不单独注册为 QML 单例。退出顺序：`AppController` 析构时必须先销毁 `WindowManager`（连同全部窗口与插件 QML），再由 QObject 基类销毁 `DeskSDK`，保证 QML 销毁阶段读到的 `deskSDK` 仍有效、`Component.onDestruction` 可正常退订；插件 QML 仍应对 `deskSDK` 判空（`typeof deskSDK !== "undefined" && deskSDK`），避免异常销毁顺序下绑定或析构访问空对象报错。
- 结果约定：除 `sys` 只读属性和 `net.request` / `cancel` / `db.isOpen` 外，SDK 方法统一同步返回 `QVariantMap`（QML 普通对象）：成功 `{ok: true, error: ""}`，失败 `{ok: false, error: "<本地化错误文案>"}`，并按方法在结果中追加字段；不使用异常，不在 SDK 内弹窗或写日志；错误文案通过 `tr()` 提供，需随 `lupdate` 提取译文。所有同步方法运行在 GUI 主线程，插件应只处理小数据，避免长时间阻塞界面；异步网络请求通过 `finished` 信号回报。
- 路径约定（`file` / `db`）：路径参数接受绝对本地路径（如 `C:/Users/demo/a.txt`、`/tmp/a.txt`）或 `file://` URL；相对路径、`http(s)://` 等其它 scheme、空串一律返回 `{ok:false,error}`；不自动解析 `~`。`sys.dataDir` 读取设置 `storage/dataDirectory`（默认 `QStandardPaths::AppDataLocation`，用户修改后发出 `dataDirChanged()`）供插件存放自己的数据。
- `deskSDK.sys` 系统模块：只读属性 `appName`（应用名）、`appVersion`（版本号）、`platform`（`"windows"` / `"macos"` / `"linux"` / `"unknown"`）、`homeDir`（用户主目录）、`dataDir`（应用数据目录；动态属性，跟随设置 `storage/dataDirectory`，读取注入的 `AppSettings::dataDirectory`，为空/未注入时回退 `AppSettings::defaultDataDirectory()`；设置变更时发出 `dataDirChanged()`，绑定自动刷新）、`tempDir`（系统临时目录）；`env(name[, defaultValue])` 读取环境变量，未设置时返回 `defaultValue`（缺省空串）；共享时间源：
  - `currentDateTime`：只读 `QDateTime`（QML 中为 `Date`），读取始终返回当前本地时间；其值在共享时间源每次触发 `currentDateTimeChanged()` 时刷新，QML 绑定自动重算。未订阅时属性仍可读取但不会主动触发变化通知。
  - `watchTime([intervalMs])` → 返回正的订阅 id（`int`，从 1 递增）；`intervalMs` 缺省 1000 ms，夹取 1000–60000 ms（越界或非法值按夹取结果处理）。首次订阅时懒创建共享时间源的单个单次 `QTimer`（`Qt::PreciseTimer`），按最近的下一个时间边界调度（`delay = interval - (now % interval)`，`now % interval == 0` 时取完整 `interval`），触发时先发出 `currentDateTimeChanged()` 再按当前时刻重新对齐下一周期；多个订阅共享同一计时器，实际周期取最短的已订阅间隔。
  - `unwatchTime(watchId)` → bool：`watchId` 有效且存在时移除订阅并返回 `true`；无效/已退订返回 `false`。最后一个订阅移除后立即 `stop()` 计时器；再次订阅会重新创建/启动。析构时计时器随 `DeskSdkSys` 父对象销毁。
  - 示例：`readonly property date now: (typeof deskSDK !== "undefined" && deskSDK) ? deskSDK.sys.currentDateTime : new Date(0)`；`Component.onCompleted: timeWatchId = deskSDK ? deskSDK.sys.watchTime() : 0`；`Component.onDestruction: if (timeWatchId !== 0 && typeof deskSDK !== "undefined" && deskSDK) deskSDK.sys.unwatchTime(timeWatchId)`。插件必须在内容不可见（窗口隐藏、最小化、折叠或宿主 `hostVisible` 为假）时退订。
  - 离线时区（无网络请求、不缓存、不创建定时器）：
    - `availableTimeZones()` → 数组，每项 `{id, isSystem}`：`id` 为 `UTC` 或固定偏移 `UTC±HH:MM` 规范 ID（覆盖 `-12:00` 到 `+14:00` 每 15 分钟一档，共 105 项，不含城市与 `Etc/*`）；`isSystem` 标识是否为系统当前本地 UTC 偏移对应的固定偏移 ID（仅一项为 true）。来源为共享目录 `TimeZoneCatalog::allIds()`，按 UTC 偏移升序排列，不再枚举 `QTimeZone::availableTimeZoneIds()`；仅供时钟设置对话框在打开时调用一次，不常驻缓存。
    - `timeZoneNow(timeZoneId)` → `{ok, error, timeZoneId, offsetSeconds, isSystem, year, month, day, hour, minute, second, weekday}`：返回该时区当前时间快照。`timeZoneId` 为空串（或仅空白）表示系统当前本地 UTC 偏移对应的固定偏移 ID；显式 ID 仅接受目录内规范 ID（`UTC` 或 `UTC±HH:MM`），城市 ID、`Etc/*`、非规范写法（如 `UTC+00:00`）或目录外/无效 ID 返回 `{ok:false, error:"<本地化错误>"}`。`month` 为 1–12，`weekday` 为 0–6（0=Sunday，与 JS `Date.getDay()` 一致），`offsetSeconds` 为该固定偏移的秒数（无夏令时）；`isSystem` 为 `true` 当且仅当返回 ID 等于当前本地固定偏移 ID。因 QML 将 `QDateTime` 转为 JS `Date` 时始终按本地时区显示，时钟插件必须使用本方法返回的字段渲染各时区时间，而不直接格式化 `currentDateTime`。
- `deskSDK.file` 文件模块：
  - `exists(path)` → `{ok,error,exists}`；`stat(path)` → 路径合法时 `ok:true`，`exists:false` 表示不存在，存在时附 `isFile/isDir/isSymlink/size/lastModified/readable/writable/name/suffix/path`。
  - `readText(path[, maxBytes])`：UTF-8 文本，默认上限 1 MiB、可指定 1–8 MiB（越界夹取）；超过上限或非文件返回 `{ok:false,error}`，成功附 `{text,size,path}`（`size` 为字节数）。
  - `writeText(path, text[, createDirectories])`：UTF-8 原子写（`QSaveFile`），默认自动创建父目录，单次文本上限 8 MiB（UTF-8 字节）；成功附 `{bytesWritten,path}`；失败不破坏原文件。
  - `list(path[, maxEntries])`：列出目录直接子项（含隐藏项，不含 `.`/`..`），目录优先、名称忽略大小写排序；默认 1000 项、可指定 1–5000 项（越界夹取）；返回 `{entries:[{name,path,isDir,isFile,size,lastModified}], truncated, count, path}`，`lastModified` 为 ISO 8601 字符串。
  - `mkdir(path)`：递归创建目录，已存在目录返回 `ok:true, created:false`；路径为已存在文件时失败。
  - `remove(path[, recursive])`：删除文件、符号链接或目录；目录非递归时仅可删除空目录；`recursive=true` 递归删除；拒绝文件系统根目录（如 `/`、`C:/`）；成功返回 `{ok:true,error:""}`。
- `deskSDK.net` 网络模块：
  - `request(options)` → 返回请求 id（`"req-N"`），立即返回、不阻塞；校验失败同样返回 id，并在事件循环下一轮异步发出 `finished` 错误结果。`options` 键：`url`（必填，仅 http/https 且 host 非空）、`method`（`GET`/`POST`/`PUT`/`PATCH`/`DELETE`/`HEAD`，默认 `GET`，忽略大小写）、`headers`（对象，键值转 UTF-8，拒绝含 CR/LF 的键值）、`body`（字符串，UTF-8 发送；GET/HEAD 不允许非空 body）、`timeoutMs`（传输超时，默认 15000，夹取 100–120000）、`maxResponseBytes`（响应体上限，默认 4 MiB，夹取 1024–16 MiB）。`QNetworkAccessManager` 首次合法请求时创建；超时使用 `QNetworkRequest::setTransferTimeout`，无轮询 Timer。
  - `finished(requestId, response)`：每次请求恰好发出一次；`response` 含 `{ok,status,headers,body,error}`，`headers` 键为小写、重复头以 `", "` 合并，`body` 按 UTF-8 解码为字符串（二进制内容可能失真）。`ok` 仅当无传输错误、未超限、未取消且 HTTP 状态在 200–399 时为 true；HTTP 4xx/5xx 仍返回 `status`/`headers`/`body` 但 `ok:false` 且 `error` 非空。超过 `maxResponseBytes` 会中止请求并返回 `ok:false` 与大小超限错误；取消返回 `ok:false` 与取消错误。
  - `cancel(requestId)` → bool（是否找到并中止进行中的请求，结果经 `finished` 回报）；`cancelAll()` 取消全部进行中请求。析构时中止并断开全部未完成请求。
- `deskSDK.db` 数据库模块（SQLite）：
  - `open(name[, path])`：`name` 必填且匹配 `[A-Za-z0-9_-]{1,64}`，`path` 缺省为 `":memory:"`，否则为绝对本地路径或 `file://` URL（不存在则创建文件，自动创建父目录）；同名连接已存在时先关闭再重新打开；成功附 `{path}`（`:memory:` 原样返回）。`close(name)` 关闭连接（未打开时幂等成功）；`isOpen(name)` 返回 bool。
  - `query(name, sql[, params])` → `{ok,error,columns,rows,rowCount}`：`sql` 为单条 SQL，`params` 为位置参数数组（对应 `?` 占位）；`columns` 为列名数组，`rows` 为行对象数组（键为列名；重复列名后者覆盖前者）；SQLite 值映射：整数/浮点/文本/空值按 QML 数值、字符串、null/undefined 返回，BLOB 以 Base64 字符串返回，日期时间以 ISO 8601 字符串返回；超过 JS 安全整数范围（±2^53-1）的 64 位整数会损失精度。结果集不设行数上限，调用方应使用 `LIMIT` 控制数据量。
  - `exec(name, sql[, params])` → `{ok,error,changes,lastInsertId}`：执行 INSERT/UPDATE/DELETE/DDL 等，`changes` 为受影响行数，`lastInsertId` 为最近插入行 id（不适用时为空值）；事务通过连续 `exec` 执行 `BEGIN` / `COMMIT` / `ROLLBACK` 管理。连接名自动加 `teakdesk-sdk-` 前缀；模块析构关闭全部 SDK 连接。
- 性能约束：除时钟插件通过 `sys` 共享时间源走时与 `sys.timeZoneNow()` 获取时区快照外，占位插件不调用 SDK；`sys.dataDir` 仅读取内存中的 `AppSettings::dataDirectory()`，不访问文件系统，也不在启动时创建数据目录或 `desktop` 子目录；未订阅时钟时主窗口空载不创建共享时间计时器，也不创建 `QNetworkAccessManager`、不打开数据库连接、不产生网络/文件/数据库活动；`sys.availableTimeZones()` 基于共享 `TimeZoneCatalog` 生成 105 项目录（不枚举系统时区库），仅在时钟设置对话框创建时调用一次且不缓存，`sys.timeZoneNow()` 为纯 `QTimeZone`/`QDateTime` 计算（每秒每时区一次，固定偏移无夏令时）；共享时间源是零轮询规则的唯一窄例外（单个边界对齐单次 `QTimer`，订阅清零即停），SDK 其它部分不包含定时器轮询；`Qt6::Sql` 链接的基线内存/打包影响按 `docs/PERFORMANCE.md` 复核。

## 4. 启动流程

```
main()
 ├─ QApplication（applicationName/organizationName = "TeakDesk"）
 ├─ setQuitOnLastWindowClosed(false)
 ├─ QQuickStyle::setStyle("Basic")
 ├─ SingleInstanceGuard: 已有实例 → 发送 "activate" → return 0
 ├─ QQmlEngine 创建
 └─ AppController:
      ├─ AppSettings（读取十项设置）
      ├─ DesktopLayout（读取 desktop.json 的桌面页与各页组件列表；由 AppController 注入 `settings->dataDirectory()` 并通过 `dataDirectoryChanged` 同步 `setDataDirectory`；连接 `folderEntryOpenRequested` → `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` 调起系统默认程序；连接 `pluginContextMenuRequested` / `folderEntriesContextMenuRequested` → `ShellContextMenu::show(WindowManager::mainWindow(), paths)` → `finishPluginContextMenu` / `refreshFolderEntries`）
      ├─ ThemeManager（解析有效明暗 light / dark）
      ├─ MaterialBackend::instantiate()（按平台创建后端并探测能力）
      ├─ LanguageManager（按设置安装 QTranslator，绑定 QML 引擎）
      ├─ AutoStartManager（按配置同步系统自启项）
      ├─ DeskSDK（`DeskSDK(this, m_settings)` 创建 SDK 门面与 sys/file/net/db 子模块，`sys.dataDir` 读取设置并跟随变更）
      ├─ TrayController（托盘 + 菜单，连接信号）
      ├─ WindowManager：setRequestedMaterial → 注入根上下文 `deskSDK` + 注册 FileIconProvider → 创建 DesktopWatcher（仅在主窗口隐藏时启用） → loadFromModule("TeakDesk", "MainWindow") → Taskbar::hideIcon(主窗口) → DesktopLayer::apply(主窗口) + watchPrimaryScreen → applyMaterial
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

### 5.1.1 时钟标题栏“设置” → 时钟设置对话框

```
时钟标题栏设置按钮 → 菜单“设置” → DesktopItem::openPluginSettings()
  └─ WindowManager::openClockSettings()
       ├─ 已存在？ → show() + raise() + requestActivate()
       └─ 不存在？ → 动态加载 ClockSettingsWindow → applyToWindow(当前有效材质/主题) → show() + requestActivate()
```

时钟设置对话框（`ClockSettingsWindow.qml`，与 `FolderSettingsWindow.qml` 共用 `DialogWindow` 对话框壳、`DialogCard` 卡片、`DialogListBox` 列表框与 `DialogActionBar` 底部操作栏，视觉与交互样式统一，并共用 `WindowManager` 辅助窗口生命周期）在创建时回填本地草稿（`draftStyle` / `draftZones` / `draftZoneNames`）并调用 `deskSDK.sys.availableTimeZones()` 获取一次时区目录（`UTC` 与固定 `UTC±HH:MM` 共 105 项，按 UTC 偏移升序，`ListView` 懒创建 delegate），搜索框仅按 `id` 实时过滤；草稿内的样式（`SegmentedControl`）、时区勾选（至少保留一个时区，取消最后一个无效）与已选时区行右侧同行别名输入框（`TextInputField`，单行高 `Theme.space6`）均不写入 `AppSettings`；点击“确定”时顺序复用既有 setter 一次性应用草稿：先写 `AppSettings.clockStyle`，再对草稿时区调用 `setClockTimeZoneSelected(id, true)`（新增项），随后对当前列表中不在草稿的项调用 `setClockTimeZoneSelected(id, false)`（先增后减保证始终至少一个，取消项由 C++ 清理旧名称），最后对草稿时区逐项 diff 并调用 `setClockTimeZoneName(id, name)`（空名称删除映射），应用完成后关闭窗口；点击“取消”/关闭按钮/Esc/Alt+F4 丢弃草稿直接关闭，不修改任何设置。关闭（关闭按钮 / Esc / Alt+F4 / 确定后）：

```
ClockSettingsWindow onClosing → 事件接受 → WindowManager::clockSettingsClosed(window)
  ├─ MaterialBackend::detachWindow(window)
  ├─ window->deleteLater()，指针置空
  └─ destroyed 后：engine->trimComponentCache(); engine->collectGarbage()
```

### 5.2 托盘显示/隐藏主窗口

```
右键菜单（文案由 WindowManager.mainVisible 驱动）
  └─ toggleMainRequested()
       ├─ mainVisible == true  → WindowManager::hideMain() → 停止动画、窗口隐藏、不渲染、启用 DesktopWatcher
       └─ mainVisible == false → WindowManager::showMain() → 贴合主屏工作区几何（最小化则先 showNormal）→ show() → 停用 DesktopWatcher（桌面底层固定铺满，不置前/不抢焦点）
空白区/桌面双击：
  ├─ 主窗口可见：DesktopSurface 空白区 pageSwipeArea.onDoubleClicked → WindowManager::hideMain()（插件/容器/标题栏/文件夹列表自身消费事件不触发）→ 露出原桌面并启用 DesktopWatcher
  └─ 主窗口隐藏：DesktopWatcher.desktopDoubleClicked()（系统桌面空白区域左键双击，排除桌面图标/任务栏/其它窗口）→ WindowManager::showMain() → 恢复显示并立即停用 DesktopWatcher
```

- 主窗口无应用标题栏与自带最小化/关闭按钮：按 Alt+F4 触发 `MainWindow` 的 `onClosing` 仍接受事件并调用 `WindowManager::hideMain()` 隐藏到托盘，进程与托盘保持；Windows 下主窗口无任务栏按钮/Alt+Tab 条目，无任务栏关闭/最小化入口；主窗口固定铺满主显示器工作区、不可移动缩放；托盘"显示/隐藏主窗口"流程不变。
- 双击空白显隐由 `DesktopSurface.qml` 与 `DesktopWatcher` 协同：`DesktopSurface` 的空白区 `pageSwipeArea` 始终接收左键（动画中禁用），多页且文件夹设置对话框未打开时才启用水平拖动切页；`onDoubleClicked` 调用 `WindowManager.hideMain()`。`WindowManager` 持有 `DesktopWatcher` 并在主窗口 `visibleChanged` 时设置 `setEnabled(!mainVisible())`，信号直连 `showMain()`；监听只在隐藏期间存在，显示后立即拆除，无轮询定时器、无动画、无新增线程。
- 主窗口窗口层为桌面底层：`MainWindow` 设置 `flags: Qt.Window | Qt.FramelessWindowHint`（非 Windows 平台额外带 `Qt.WindowStaysOnBottomHint` 作为降级兜底；Windows 的底层 Z 序由平台层接管，原因见下）、`resizable: false` 且初始 `visible: false`；`WindowManager` 在创建主窗口后先调用 `Taskbar::hideIcon(m_mainWindow)`（Windows 设置 `WS_EX_TOOLWINDOW`、清除 `WS_EX_APPWINDOW`，隐藏任务栏与 Alt+Tab 入口），再调用 `DesktopLayer::apply(m_mainWindow)` 使主窗口不受系统"显示桌面"影响（Windows：平台层以原生事件过滤器接管主窗口 Z 序策略——任何 Z 序变更都落到 Z 序最高的可见桌面窗口（`Progman`/`WorkerW`）的前一个窗口之后（即紧贴其上方），并监听 explorer 桌面窗口的显示/隐藏/Z 序变化事件；实测"显示桌面"是 explorer 显示一个全屏 `WorkerW` 并提到 Z 序顶部而非最小化窗口，主窗口因此紧贴其上方而不被盖住、平时仍低于所有应用窗口，另丢弃 `SC_MINIMIZE` 并撤销 `ShowWindow` 最小化作为兜底；macOS：桌面图标层级 + `Stationary` 等行为；Linux X11：`_NET_WM_WINDOW_TYPE_DESKTOP` + `STICKY`/`BELOW`；Wayland 降级）。主窗口几何按主屏 `availableGeometry()` 同步，连接主屏切换与工作区/分辨率变化信号自动重新贴合，不创建轮询定时器；显示/恢复不调用 `raise()` 或 `requestActivate()`，不抢当前应用焦点；隐藏后露出原桌面，再次显示恢复桌面底层铺满；设置窗口、插件市场弹窗与两个设置对话框仍为普通窗口，显示在主窗口之上。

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
标题栏 onPressed（仅显示标题栏的窗口） / 缩放热区 onPressed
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
- `BaseWindow` 统一挂载 `GlassSurface`、`EffectLayer`、`AppTitleBar` 与缩放热区；`showTitleBar` 默认 `true`，`MainWindow` 设为 `false` 不显示应用标题栏与品牌区（`titleBarHeight` 为 0），其余窗口保持标题栏；`showBorder` 默认 `true` 并透传给 `GlassSurface` 绘制 1px 外框，`MainWindow` 设为 `false` 关闭外框使背景图片/材质覆盖到窗口边缘；`MainWindow` / `SettingsWindow` / `PluginMarketWindow` / `FolderSettingsWindow` / `ClockSettingsWindow` 仅通过属性与信号定制尺寸、标题、`resizable`、`backgroundImage` 与关闭行为；`FolderSettingsWindow` 与 `ClockSettingsWindow` 复用的 `DialogWindow` / `DialogCard` / `DialogListBox` 位于 `src/ui/components/`。
- 主窗口、设置窗口与插件市场弹窗共用同一特效选择；任一时刻只有活动窗口播放动画，其它窗口暂停在静态帧，隐藏/最小化/失焦同样暂停；窗口拖动期间通过显式 `windowMoving` 与 x/y 去抖暂停在当前进度，拖动结束约 250 ms 后从暂停处继续（不重头开始）。

### 5.6 背景图片

```
AppSettings.backgroundImage（本地路径）/ backgroundImageUrl（file URL，只读派生）
  └─ BaseWindow.qml（MainWindow 设置 backgroundImage: AppSettings.backgroundImageUrl、showBorder: false；SettingsWindow 保持默认空值与 showBorder: true）→ GlassSurface { backgroundImage; showBorder }
       ├─ Image（PreserveAspectCrop，sourceSize 限制为窗口尺寸以控制解码内存）
       ├─ 着色层 alpha = 有图片时 fillAlpha × Theme.alphaImageTint，否则 fillAlpha
       └─ 外框仅在 showBorder=true 时可见（主窗口不绘制，背景图片/材质直达四边）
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

### 5.7.1 数据目录设置

```
GeneralSettingsPage "选择…" → WindowManager::chooseDataDirectory()
  └─ chooseFolder(AppSettings.dataDirectory()) （QFileDialog::getExistingDirectory，取消/空值不修改）
       └─ AppSettings::setDataDirectory(chosen)
            ├─ sanitizeDataDirectory：file:// → 本地路径；空/相对/非本地 → 默认 AppDataLocation；QDir::cleanPath
            ├─ 值变化才写入 storage/dataDirectory + sync() + emit dataDirectoryChanged()
            ├─ AppController 连接 → DesktopLayout::setDataDirectory() （后续拖出文件保存到 <dataDir>/desktop）
            └─ DeskSDK(this, m_settings) → DeskSdkSys 监听 dataDirectoryChanged → emit dataDirChanged()
                  └─ QML 绑定 deskSDK.sys.dataDir 自动刷新

GeneralSettingsPage "重置"（仅非默认时可见）→ AppSettings.dataDirectory = AppSettings.defaultDataDirectory
```

不迁移既有 `settings.ini`、`desktop.json` 与插件实例目录；`<数据目录>/desktop` 仅在首次成功拖出文件时懒创建。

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
第一进程 QLocalServer::newConnection → 读取到 activate → WindowManager::showMain()（恢复桌面底层固定铺满并显示，不置前/不抢焦点）
```

Windows 本地管道按会话隔离；macOS/Linux 在服务名中附带用户名避免多用户冲突。

### 5.10 插件市场与桌面布局

```
托盘右键"插件市场" → TrayController::pluginMarketRequested()
  └─ WindowManager::openPluginMarket()
       ├─ 已存在？ → show() + raise() + requestActivate()
       └─ 不存在？ → 动态加载 PluginMarketWindow → applyToWindow(当前有效材质/主题) → show() + requestActivate()

PluginMarketWindow 点击"添加"（modelData.pluginId：仅时钟 / 天气模板；容器为自动创建、文件/文件夹为内置插件，均不在市场）
  ├─ DesktopLayout::addPlugin(pluginId)
  │    ├─ 模板插件：PluginRegistry::installInstance(pluginId) → 复制模板为唯一实例目录 <id>-<8位hex> 并校验清单（失败则忽略）
  │    ├─ 内置插件：直接使用内置元数据与 qrc QML，不复制实例目录、不写 instanceId
  │    └─ 追加模型项（pluginId + 可选 instanceId + 默认尺寸）+ 写 desktop.json
  ├─ WindowManager::showMain()（确保主窗口可见：恢复桌面底层固定铺满，不置前/不抢焦点）
  └─ window.close() → WindowManager::pluginMarketClosed(window) → 销毁窗口实例（同设置窗口生命周期）

FolderSettingsWindow（关闭即销毁，WindowManager::folderSettingsClosed(window)）
  └─ 由文件夹标题栏"设置"打开（DesktopItem.openPluginSettings → WindowManager::openFolderSettings(row, childIndex)）
       ├─ 目标顶层文件夹：row 为顶层行，childIndex = -1
       ├─ 目标容器子项文件夹：row 为容器行，childIndex 为子项索引
       ├─ 点击"添加" → WindowManager::chooseFolder(lastPath)（追加到路径列表并选中新条目）
       ├─ 确认（底部“确定”）→ DesktopLayout::applyFolderSettings(row, childIndex, {paths, extensions, recursive, sort, display})
       │    ├─ 校验目标/路径/扩展名/sort/display；失败返回 {ok:false,error} 在对话框内显示
       │    └─ 成功：更新 path/filter、清缓存、刷新 folderEntries/名称/图标/folderDisplay → 写 desktop.json
       └─ 取消（底部“取消”）/关闭：仅关闭对话框，不改动任何设置；关闭后 WindowManager 将 folderSettingsRow / folderSettingsChildIndex 重置为 -1 并发出 folderSettingsTargetChanged，恢复主窗口空白区切页

启动/读取 desktop.json → DesktopLayout::load()
  └─ PluginRegistry 加载内置插件元数据、扫描模板目录与用户插件实例 → 解析根 currentPage 与条目 page（缺省 0，负值/非数值按 0；忽略旧 pageCount）→ 校验条目坐标/尺寸
       ├─ 内置 file/folder 直接按内置元数据解析（不读实例目录；带非空 instanceId 视为异常跳过）
       └─ 模板插件按 instanceId 查实例（旧数据缺 instanceId 时从模板安装并回写）
       └─ 未在 desktop.json 中的实例不解析脚本；未知/损坏/实例缺失/pluginId 不一致条目静默跳过；folder 条目的 path/filter 随条目载入
       └─ 非空旧页按 page 升序压缩为连续页 0..N-1 并追加末尾空页 N（pageCount=N+1）；旧 currentPage 命中非空页则映射到压缩索引，否则打开末尾空页；缺省/负值当前页回退 0

MainWindow → DesktopSurface.qml（透明全窗桌面面板，Repeater model: DesktopLayout 仅当前页）
  ├─ 无应用标题栏/品牌区：showTitleBar=false；内容铺满窗口，背景图片/材质/颜色/EffectLayer 透过空白区可见；窗口几何由 WindowManager 固定贴合主显示器工作区（无缩放热区）
  ├─ 空白区水平拖动切页：位于画布之下的透明 MouseArea 按下记录起点并清空 raisedItem；拖动中 abs(dx) > Theme.space2(8px) 且 abs(dx) > abs(dy) 后锁定并将 pageOffset 设为 clamp(dx, -width, width) 跟手平移；松手时已锁定水平拖动且 abs(dx) > Theme.pageSwipeThreshold(48px) 且 abs(dx) > abs(dy) 调用 completeSwipe(step)，否则 reboundPage() 回弹；onCanceled 同样回弹
  │    ├─ dx < 0 → step +1；dx > 0 → step -1；拖动不足或垂直位移更大不移动页面
  │    ├─ 插件/容器/子项 MouseArea 优先消费事件不触发切页；WindowManager.folderSettingsRow >= 0（文件夹设置对话框打开）、pageAnimating 为真或 pageCount <= 1 时禁用；拖动跟手阶段不运行动画，松手后动画期间 canvas.enabled=false
  │    ├─ 切页/回弹平移动画：DesktopSurface 单个 NumberAnimation（property: pageOffset，duration: Theme.pageSlideHalfDuration(160ms)，Easing.OutCubic）按 pageMotionPhase 复用（1 滑出 / 2 滑入 / 3 回弹）——completeSwipe 从当前偏移滑出至 -step*root.width（若已拖至屏外则跳过）→ onFinished 调用 setCurrentPage(currentPage+step) 并将 pageOffset 置为 step*root.width、phase=2 → 滑入至 0；reboundPage 从当前偏移滑回 0；phase 2/3 结束复位 pageOffset=0、pageAnimating=false、phase=0；无 Timer/循环/初始加载不播放，root.width<=0 时直接切页或直接复位
  │    └─ DesktopLayout::setCurrentPage(page)：按 pageCount 取模双向循环（末页下一页=首页、首页上一页=末页），暂存当前页、载入目标页、重置模型、清空拖动状态；同页无动作 → 写 desktop.json（派生 pageCount、currentPage、items[].page）
  ├─ 分页圆点：DesktopSurface 底部居中非交互 Row（z: 3），Repeater model: pageCount，每页一个圆点（space2 直径 / space1 间距 / radiusFull；当前页 accent，其余 textDisabled）；始终显示（空桌面 1 个圆点），圆点自身无动画/无 Timer/不拦截点击，当前页高亮在切页模型切换时即时更新
  ├─ DesktopItem Loader（source: widgetSource；模板插件为实例脚本本地文件 URL，内置 file/folder 为 qrc URL）加载插件 QML；固定/可缩放由 resizable 决定
  ├─ 标题栏：模型 role titleBarVisible（清单 titleBarVisible 规则按当前宽高判定）决定是否创建 PluginTitleBar 与内容顶部偏移
  ├─ 外观：模型 role backgroundVisible（清单声明）决定卡片底色/边框，文件夹插件（pluginId === "folder"）额外使用 Theme.bgFolderSurface 半透明底色；role iconSource 经 image://fileicon 提供系统图标
  ├─ 名称：模型 role pluginName 由 DesktopLayout 计算（带 path 的文件/文件夹取 QFileInfo::fileName，否则插件本地化名称）
  ├─ 文件夹列表：模型 role folderEntries 与 folderDisplay（与 childrenData[].folderEntries / folderDisplay，容器内子项经 DesktopContainer.childFolderEntries 并行数组透传 folderEntries、ListModel 传递 folderDisplay）绑定到 FolderWidget.entries / displayMode（每项 `{name, iconSource, path, isDir, modifiedMs, sizeBytes}`），按排序方式显示真实过滤文件与子文件夹条目及系统图标，按显示方式渲染网格（72×84 纵向卡片 + 最多两行名称）或列表（整行图标 + 单行名称，复用同一 Flow/Repeater/选择与拖拽逻辑），支持滚动
  ├─ 文件夹列表条目拖出/拖入：FolderWidget 条目 MouseArea 左键按下先按单击/Ctrl/Shift/Ctrl+Shift 更新本地选择（选中 `bgSurfaceActive` + `borderSelected`），仅 `isDir=false && path !== ""` 且移动超过 Theme.space2 后启动拖拽，发 entryDragStarted/Moved/Ended（本地坐标；松手在自身范围内 canceled=true）→ DesktopItem 映射到 surface 画布、DesktopSurface 显示静态 entryGhost（图标+名称，无动画/不拦截指针）→ 松手在文件夹外调用 DesktopLayout::dropFolderEntry(row, childIndex, path, dropX, dropY, viewportW, viewportH)
  │    ├─ C++ 校验目标/条目/落点在源文件夹外 → 查找落点矩形内的另一个已绑定主目录文件夹插件（顶层或未折叠容器子项，跳过源自身，多个命中取上层）→ 命中：共享 moveFileToDirectory 移入目标主目录（同名自动重命名、失败不改源/不回退 desktop）→ refreshFolderEntries() 清条目缓存并向 folder 行发 FolderEntriesRole、含 folder 子项的容器行发 ChildrenRole，不写盘、不创建插件
  │    └─ 未命中：moveFileToDesktopDirectory → 共享 moveFileToDirectory（懒建 <dataDirectory>/desktop、同名自动重命名、rename 失败回退 copy+remove 源）→ 清 folderEntriesCache → placeNewItem 在落点避让已有顶层项 → 追加内置 file 顶层插件（path=新路径）→ 结构重置写盘
  ├─ 文件/文件夹插件与列表条目系统右键菜单：DesktopItem.dragArea（标题栏/文件与紧凑文件夹整卡）与 bodyBlocker（列表内容空白）右键 → DesktopLayout::showPluginContextMenu(row, childIndex) 校验路径存在且类型匹配 → pluginContextMenuRequested(path,row,childIndex) → AppController → core/ShellContextMenu::show(WindowManager::mainWindow(), {path})（Windows 原生 IContextMenu；macOS/Linux 降级 QMenu）→ finishPluginContextMenu(row,childIndex,path)（目标路径失效/类型不符则 removeItem/removeChild，再 refreshFolderEntries）
  │    └─ FolderWidget 条目右键：右键未选中条目先改为单选并更新锚点、右键已选中条目保持选中集合；右键释放发 entryContextMenuRequested(selectedPaths) → DesktopItem → DesktopLayout::showFolderEntriesContextMenu(row,childIndex,paths) 校验目标文件夹未折叠、条目仍在当前列表且存在、去重保序 → folderEntriesContextMenuRequested(paths) → AppController → ShellContextMenu::show(mainWindow, paths) → refreshFolderEntries()；列表空白右键发 backgroundContextMenuRequested() 走插件自身路径菜单
  ├─ 主窗口空白区右键菜单：pageSwipeArea（左右键，右键只消费不触发左键拖动/双击）→ canvas.mapFromItem 画布坐标 → DesktopLayout::showDesktopContextMenu(x,y,w,h) → desktopContextMenuRequested → AppController → core/DesktopContextMenu::show(mainWindow, SystemNewTypes::available())（宿主 QMenu：刷新 / 新建 ▸（文件夹 + Windows ShellNew 类型，按本地化类型名排序；macOS/Linux 仅文件夹）/ 设置）
  │    ├─ 刷新 → DesktopLayout::refreshFolderEntries()（仅当前页 folder 行/含 folder 容器行）
  │    ├─ 新建 → DesktopLayout::createDesktopEntry(extension, displayName, x,y,w,h)：懒建 <数据目录>/desktop → 过滤扩展名/类型名 → uniqueDestinationPath 同名重命名 → 建文件夹或空文件 → 复用 dropUrls 在当前页落点创建内置插件并写盘 → refreshFolderEntries()；失败回滚占位并返回 {ok:path:error}
  │    └─ 设置 → WindowManager::openSettings()
  ├─ 文件夹列表条目选择与双击打开：FolderWidget 本地 selectedPaths/selectionAnchorPath（不持久化，entries 变化剔除失效路径），文件与子文件夹条目均可选；单击单选并设锚点、Ctrl+单击切换并更新锚点、Shift+单击从锚点到当前项连续选择（Ctrl+Shift 叠加）、空白区清除；双击条目发 entryOpenRequested(path) → DesktopItem → DesktopLayout::openFolderEntry(row, childIndex, path) 校验目标未折叠、条目仍在当前列表且文件系统存在 → folderEntryOpenRequested(path) → AppController QDesktopServices::openUrl(QUrl::fromLocalFile(path))（文件默认应用、子文件夹系统文件管理器）；校验失败静默不动作、不写盘、不读取内容
  ├─ 文件夹列表条目悬停与提示：FolderWidget 条目 MouseArea hoverEnabled，未选中条目悬停覆盖层 opacity 以 Theme.folderEntryHoverDuration（120ms）Easing.OutCubic 单次淡入淡出（选中态静态、无循环/Timer/尺寸动画）；悬停开始/移动/结束发 entryHoverStarted/entryHoverMoved/entryHoverEnded → DesktopItem 映射画布 → DesktopSurface.showEntryHover/moveEntryHover/hideEntryHover 启动/停止单个单次 Timer（interval: Theme.folderTooltipDelay=500ms，repeat: false）→ 到时显示画布 z:30 非交互 tooltip（文件名/本地修改时间 yyyy-MM-dd HH:mm/大小 B·KB·MB·GB，子文件夹 —；显示在鼠标指针右下方（水平/垂直偏移 `space2`，随指针在条目内移动实时更新；右侧超出画布时夹取、底部空间不足时翻到指针上方并在画布内夹取））；离开/拖拽/滚动/折叠/切页/隐藏/销毁立即隐藏并 stop；元数据 modifiedMs/sizeBytes 随 folderEntriesFor 缓存（来自既有 QFileInfo，不额外读盘/不读内容/不监听外部修改）
  ├─ 拖动：显示标题栏的插件仅标题栏空白区（DesktopItem.dragArea 高度为 Theme.pluginHeader）可按住拖动；主体其余区域由不处理拖动的 bodyBlocker MouseArea 消费左键，避免点击/拖动穿透到 DesktopSurface 空白区误触发切页；文件与紧凑态文件夹 dragArea 占满整卡；容器主体空白区同样由 bodyBlocker 消费左键；标题栏按钮 z 高于拖拽层优先消费点击
  ├─ 拖动实现：按住拖动热区 → surface 坐标 + DesktopLayout::snapPosition(index, x, y, w, h)（高度使用含名称换行额外高度的有效高度）
  │    ├─ DesktopSnap::snap：其它组件/桌面边界 8px 吸附 + 相邻组件与边界留 8px + 视口夹取（留 8px）
  │    └─ DesktopLayout::moveItem(index, x, y, commit=false)：仅更新当前页内存模型
  ├─ 缩放（仅 resizable）：热区 DesktopResizeHandle 命中边/角 → DesktopItem 记录起始矩形与按下点
  │    └─ DesktopLayout::resizeItem(index, startRect, dx, dy, handle, w, h, commit=false)
  │         └─ DesktopResize::resize（最小/最大 + 视口 8px 约束）→ 更新模型
  ├─ 松手：顶层拖动 → DesktopLayout::finishItemDrop(index, w, h)；子项拖动 → finishChildDrag(containerRow, childIndex, absX, absY, w, h)；缩放 → commitItemPosition(row) → 写 desktop.json（位置与尺寸）
  │    └─ 文件插件（顶层或子项）落点深度重叠 >24px 的已绑定文件夹：共享 moveFileToDirectory 按同名自动重命名移入主目录（优先 rename，失败回退 copy+remove 源）→ 清条目缓存 + 移除文件插件（子项按容器析构规则归一化）+ 结构重置写盘；同目录视为成功；源无效/最终失败时顶层恢复拖动前位置或子项保持原槽位，不创建容器
  └─ 外部拖入：MainWindow 根层 DropArea → DesktopSurface.handleExternalDrop() 换算到画布坐标
       └─ DesktopLayout::dropUrls(urls, x, y, canvasW, canvasH) → QFileInfo 判定 folder/file，记录本地绝对 path（folder 默认过滤）
            → 使用内置 file/folder 元数据（不复制模板/不创建实例目录）→ 落点居中夹取 + pushOutOfAll 8px 避让（失败/不足 8px 时最近空网格位自动布局）+ 追加到当前页模型 + 写 desktop.json

语言切换 → LanguageManager::languageChanged → DesktopLayout::retranslate()
  └─ 桌面组件名称 dataChanged + availablePluginsChanged（插件市场与桌面名称即时刷新）
```

- 桌面布局逻辑全部在 C++：`DesktopLayout` 负责当前页模型、非当前页缓存、切页与持久化、删除时清理不再引用的实例，`PluginRegistry` 负责模板/实例清单解析与模板复制/实例删除，`DesktopSnap`/`DesktopResize` 为无副作用纯函数便于单测；QML 仅负责热区、坐标映射、鼠标事件与绘制；外部拖入的文件类型判定（`QFileInfo`）与定位避让同样在 C++ `dropUrls`，QML 只转发 URL 并换算落点坐标；文件拖入文件夹的目标查找、按同名自动重命名移动（与文件夹列表拖出共用 `moveFileToDirectory`）、缓存清理与容器归一化全部在 C++ `finishItemDrop` / `finishChildDrag`，QML 仅上报松手坐标；文件夹列表条目选择由 QML 本地手势与 `Theme` 令牌样式维护（不持久化），双击打开的目标/条目校验与 `folderEntryOpenRequested` 信号在 C++ `openFolderEntry`，`AppController` 通过 `QDesktopServices` 调起系统默认程序；文件夹列表文件拖出/拖入的目标校验、落点文件夹查找、移入目标主目录或 `<数据目录>/desktop`、自动重命名、缓存清理/角色刷新与顶层 `file` 插件创建全部在 C++ `dropFolderEntry`，QML 仅做条目拖拽手势、静态预览与坐标映射；右键菜单的路径/条目校验、信号与关闭后刷新/移除失效插件在 C++ `DesktopLayout`，平台菜单调用集中在 `ShellContextMenu` 平台层，QML 仅上报右键与选中集合（不引入 `QtQuick.Controls` 或自绘系统菜单）；标题栏插件拖拽区限制为标题栏高度由 QML `DesktopItem.dragArea` 根据 `titleBarVisible` 计算，非标题栏主体由 `bodyBlocker`（容器同理）消费左键避免误触发空白区切页；切页判定与拖动跟手平移（`pageOffset` 直接随指针更新，松手 `abs(dx) > Theme.pageSwipeThreshold` 且 `abs(dx) > abs(dy)` 时完成切页，未超过则回弹）在 QML 仅做手势过滤、视觉平移与方向计算，实际取模循环、暂存/载入/写盘与模型重置在 C++ `setCurrentPage`；平移/切页动画仅为 `DesktopSurface` 内单个 `NumberAnimation` 按 `pageMotionPhase` 复用（松手后滑出/滑入两段或回弹一段，`Translate` 视觉位移，不改几何；无动画时 `pageOffset=0`；无 `Timer`/循环），释放后动画期间禁用切页与插件交互；分页圆点为纯 QML 静态图元（`Repeater` 按 `pageCount` 生成，自身无动画/无 `Timer`/无交互）。
- 文件图标由 C++ `FileIconProvider`（`QQuickImageProvider` 的 `Pixmap` 模式）同步返回：`image://fileicon/generic/<file|folder>` 用于无路径条目（市场占位/路径失效回退），`image://fileicon/path/<base64url>` 按路径取系统图标；`QFileIconProvider` 首次请求时延迟创建，图标尺寸夹取 16–128px；取图源时显式指定 DPR=1.0，按 alpha 裁掉透明留白后等比居中缩放到统一方形画布；Windows jumbo（256px）图源有效内容不足目标尺寸 3/4 时回退请求 48px EXTRA_LARGE 图源并取内容更大者，避免低分辨率文件类型图标显示极小；不读取文件内容。
- 桌面置顶仅属于视图层：`DesktopSurface` 画布记录当前 `raisedItem`，顶层 `Loader` 据此在 `z: 2` 与 `0` 间切换；顶层组件拖动/缩放提升自身，容器内子项拖动/缩放提升其 `DesktopContainer`，松手/取消在写模型前清除，不影响 C++ 模型顺序与持久化。
- 首版插件为三个 QML 模板（天气/时钟/容器，清单默认值见 3.2）加两个内置插件（`file`/`folder`，元数据内置于 `PluginRegistry`、QML 位于 `src/ui/components/` 并经 qrc 加载，不复制实例目录、不写 `instanceId`）；插件市场仅展示时钟/天气（文件与文件夹为内置插件，经外部拖入或 `addPlugin` 创建；容器仅自动创建）；未添加插件不复制模板、不解析脚本；点击添加后关闭插件市场并显示主窗口。模板插件的模型 `instanceId` role 标识实例目录，内置插件 `instanceId` 为空；`widgetSource` 对模板插件指向实例脚本的本地文件 URL，对内置插件指向 qrc URL；删除/容器析构时按引用关系清理已不再使用的实例目录。
- 桌面区视口为 `DesktopSurface` 内部画布（全窗透明面板扣除内边距 `space2`）；所有坐标、吸附与缩放约束均在当前桌面页的画布坐标系内。
- 顶层项操作（添加、拖入、移动、缩放、折叠、删除、容器创建/吸收/重排）仅作用于当前桌面页，其它页缓存保持不变；添加/拖入使空页变为有插件页时自动追加新的末尾空页并发出 `pageCountChanged`，删除某页最后一个插件时移除该空页、后续页前移并把当前页定位到新的末尾空页；切换页面时按页数取模循环并写盘；文件夹设置目标行仅对当前页有效，文件夹设置对话框打开期间禁用空白区切页，关闭后恢复。

## 6. 窗口生命周期规则

| 窗口 | 创建时机 | 关闭行为 | 备注 |
|---|---|---|---|
| 主窗口 | 启动时 1 次 | 隐藏（不销毁），进程继续驻留托盘 | 无应用标题栏/品牌区，透明桌面面板铺满整窗；启动即按主显示器工作区固定铺满并位于桌面底层（Windows 由 `DesktopLayer` 的 Z 序策略保证、其它平台用 `Qt::WindowStaysOnBottomHint`；`DesktopLayer` 同时使其不受系统"显示桌面"影响：Windows 跟随 explorer 提升的桌面窗口、macOS 桌面图标层级 + `Stationary`、Linux X11 `_NET_WM_WINDOW_TYPE_DESKTOP`），覆盖原桌面壁纸与图标，不可移动缩放，不置前/不抢焦点；Windows 平台层移除任务栏图标与 Alt+Tab 条目；Alt+F4/托盘隐藏/双击主窗口空白区均隐藏，隐藏期间由 `DesktopWatcher` 监听系统桌面空白区双击恢复显示（显示后立即停用监听）；应用退出时随应用销毁 |
| 设置窗口 | 首次打开时动态创建 | 销毁（`deleteLater`），释放 QML 对象与纹理，随后裁剪 QML 组件缓存并触发 GC | 设置状态在 C++，不随窗口销毁丢失 |
| 插件市场弹窗 | 首次点击托盘"插件市场"动态创建 | 同上：关闭即销毁并裁剪 QML 缓存 | 单实例；仅展示时钟/天气，添加后关闭并显示主窗口；桌面布局状态在 `DesktopLayout`，不随窗口销毁丢失 |
| 文件夹设置对话框 | 点击文件夹标题栏"设置"动态创建 | 同上：关闭即销毁并裁剪 QML 缓存 | 单实例；记录目标顶层行 `targetRow` 或容器子项 `targetChildIndex`，仅修改已有文件夹；取消不影响布局 |
| 时钟设置对话框 | 点击时钟标题栏"设置"动态创建 | 同上：关闭即销毁并裁剪 QML 缓存 | 单实例；全局样式、时区列表与时区自定义名称映射即时写入 `AppSettings` 并作用于所有时钟组件，不随窗口销毁丢失 |

窗口 QML 根节点约定：`MainWindow.qml` / `SettingsWindow.qml` / `PluginMarketWindow.qml` / `FolderSettingsWindow.qml` / `ClockSettingsWindow.qml` 均派生自 `BaseWindow.qml`（根类型 `Window`，`flags: Qt.Window | Qt.FramelessWindowHint`，窗口 `color` 透明），其中两个设置对话框经 `DialogWindow.qml` 复用固定 560×560 壳、Esc 关闭与内容边距；`MainWindow` 额外设置非 Windows 平台的 `Qt.WindowStaysOnBottomHint` 降级兜底（Windows 由 `WinDesktopLayer` 接管 Z 序）、初始 `visible: false`、`resizable: false`、`showBorder: false`，几何由 `WindowManager` 同步，不显示 `AppTitleBar` 与品牌区；其余窗口保留 40px 标题栏；填充、材质与背景由 `BaseWindow` 内的 `GlassSurface` 负责，特效由 `EffectLayer` 负责；拖动/缩放统一经 `BaseWindow::startWindowMove()` / `startResize(edges)` 调用 `startSystemMove()` / `startSystemResize()`，并由 `WindowManager::beginWindowMove/endWindowMove` 管理拖动期间的模糊挂起与两阶段恢复。新增窗口直接派生 `BaseWindow` 即可复用统一窗口壳。`WindowManager::createWindow()` 对所有 QML 窗口在首次显示前设置 `QQuickWindow::setPersistentGraphics(false)` 与 `setPersistentSceneGraph(false)`，窗口隐藏或关闭时释放图形/场景图资源（再次显示时重建，显示效果不变）。应用退出时 `AppController` 析构先 `delete m_windowManager` 销毁全部窗口及插件 QML，随后基类析构才销毁 `DeskSDK`，防止根上下文 `deskSDK` 先变空导致退出阶段 QML 绑定/退订报错。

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

- QML 可直接读写：`AppSettings`（`themeMode`、`material`、`effect`、`backgroundImage`、`backgroundImageUrl`（只读）、`language`、`autoStart`、`dataDirectory`、`defaultDataDirectory`（只读常量）、`clockStyle`、`clockTimeZones`（只读列表）、`clockTimeZoneNames`（只读映射）属性与 `setClockTimeZoneSelected(timeZoneId, selected)` / `setClockTimeZoneName(timeZoneId, name)` 方法）、`ThemeManager.effectiveTheme`、`MaterialBackend.effectiveMaterial` / `MaterialBackend.degraded`、`LanguageManager.effectiveLanguage`、`WindowManager` 的方法（`openSettings`、`settingsClosed`、`openPluginMarket`、`pluginMarketClosed`、`openFolderSettings`、`folderSettingsClosed`、`openClockSettings`、`clockSettingsClosed`、`hideMain`、`showMain`、`toggleMain`、`chooseBackgroundImage`、`chooseDataDirectory`、`beginWindowMove`、`endWindowMove`）、`DesktopLayout` 的只读属性 `availablePlugins` / `currentPage` / `pageCount` 与方法（`setCurrentPage`、`addPlugin`、`moveItem`、`resizeItem`、`commitItemPosition`、`snapPosition`、`dropUrls`、`dropFolderEntry`、`openFolderEntry`、`showPluginContextMenu`、`showFolderEntriesContextMenu`、`removeItem`、`removeChild`）、`Theme` 令牌单例。`iconSource` 仅作为 `Image.source` 的 URL 由 QML 消费，QML 不得自行拼装 `image://fileicon` 路径。
- 模型角色 `pluginId` 表示模板 id 或内置插件 id（保留宿主对 `folder`/`file` 的内置特判与 QML 判断），`instanceId` 表示模板插件的唯一实例目录名（内置插件为空）；`widgetSource` 为模板实例入口脚本的本地文件 URL 或内置插件的 qrc URL，仅由 `DesktopItem` 的 `Loader` 消费。
- 插件 QML 只允许 `import QtQuick` 与 `import TeakDesk`（使用 `PluginPlaceholder` 与 `Theme` 令牌），不得访问插件外的 C++ 服务或平台 API；插件间不得互相引用；模板插件脚本由本地文件 URL 加载、内置 file/folder 由 qrc URL 加载，需在构建/冒烟中验证 `import TeakDesk` 可用。
- 其余 C++ 类型不对 QML 暴露（`TrayController`、`SingleInstanceGuard`、`AppController`、`AutoStartManager`、`AutoStart`、`Taskbar`、`DesktopWatcher`、`DesktopContextMenu`、`SystemNewTypes` 与各平台后端类仅内部使用；`Taskbar`、`DesktopLayer`、`DesktopWatcher` 仅由 `WindowManager` 调用）。
- 新增 QML 可见 C++ 类型必须注册进 `TeakDesk` 模块并在此文档登记。
