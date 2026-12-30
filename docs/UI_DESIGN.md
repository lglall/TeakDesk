# UI_DESIGN — 界面与主题设计规范

## 1. 设计原则

- **克制**：效率工具，界面只服务于内容与设置，默认不做装饰性元素；"外观 → 特效"是默认关闭的可选装饰层，供需要氛围感的用户主动开启。
- **令牌驱动**：所有颜色、间距、圆角、字号、时长只通过 `Theme` 单例引用，组件内不出现魔法值。
- **明暗同源**：同一套语义令牌映射浅色/深色两套色值，组件不感知主题。
- **材质是叠加层**：窗口 = 材质底（原生毛玻璃/纯色）+ 半透明着色层 +（主窗口可选）背景图片/特效 + 1px 边框；内容控件不随材质变化。
- **默认零动效**：默认不使用任何动画，所有交互状态切换即时生效；仅有四类白名单例外：默认关闭的可选特效层、时钟数字翻页、桌面拖动切页/回弹与文件夹条目悬停淡入淡出（见第 6 节）。QML `Timer` 尽量少用而非绝对禁止，仅允许事件驱动的单次延时（`repeat: false`，用完/离开/隐藏即停，见第 6 节与 `docs/PERFORMANCE.md`）。

## 2. 设计令牌（`src/ui/Theme.qml` 单例）

### 2.1 颜色令牌

| 令牌（属性名） | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `bgWindow` | `#F5F6F8` | `#1B1D21` | 窗口底色（纯色材质填充 / 毛玻璃材质的着色基底） |
| `bgSurface` | `#FFFFFF` | `#23262B` | 卡片、控件表面 |
| `bgSurfaceHover` | `#F0F1F3` | `#2C3036` | 悬停底色 |
| `bgSurfaceActive` | `#E6E8EB` | `#353A41` | 按下 / 分段控件轨道底色 |
| `bgFolderSurface` | `#8CFFFFFF` | `#992C3036` | 文件夹插件半透明底色（浅色约 55% 白、深色约 60% 深灰，保留背景图片/毛玻璃透出，承托图标、文字与边框） |
| `borderSubtle` | `#E1E4E8` | `#2E3238` | 卡片描边、分隔线 |
| `borderStrong` | `#C9CED4` | `#3D424A` | 普通窗口 1px 外框（主窗口不绘制） |
| `borderSelected` | `#6F7A86` | `#97A2AE` | 桌面插件选中/拖动/缩放描边（低饱和中性石板灰，相对相邻表面对比度 ≥ 3:1） |
| `textPrimary` | `#1B1D21` | `#ECEEF1` | 主文字 |
| `textSecondary` | `#5A6069` | `#A3A9B3` | 说明、未选中项、分组标题 |
| `textDisabled` | `#9AA0A8` | `#6B717A` | 占位/禁用文字 |
| `accent` | `#A55A24` | `#E19A5C` | 主强调色（柚木色，呼应 Teak） |
| `accentHover` | `#8F4E1F` | `#EBAE77` | 强调色悬停 |
| `accentPressed` | `#7A421A` | `#F2C08F` | 强调色按下 |
| `textOnAccent` | `#FFFFFF` | `#1A1208` | 强调色上的文字（对比度 ≥ 4.5:1） |
| `danger` | `#C53A2F` | `#F07267` | 关闭按钮悬停底色 |
| `textOnDanger` | `#FFFFFF` | `#FFFFFF` | 危险色上的图标 |
| `focusRing` | `#A55A24` | `#E19A5C` | 键盘焦点描边 2px |

**色彩分层规范**：
- 中性层：`bgWindow` / `bgSurface` / `bgSurfaceHover` / `bgSurfaceActive` 承担明暗与状态底色；描边按层级递增为 `borderSubtle`（静置卡片）< `borderStrong`（容器与窗口外框）< `borderSelected`（桌面插件选中/拖动/缩放），交互强调靠明度对比而非高饱和色。
- 强调层：`accent`（柚木暖色）只用于主要操作（主按钮、开关、分段控件选中、当前页圆点）与键盘焦点 `focusRing`，不作为桌面插件整框描边，避免暖橙/黄色边框在深色卡片、毛玻璃或背景图上突兀抢视觉。
- 语义层：`danger` 仅用于删除/危险操作；`borderSelected` 在浅色/深色下相对 `bgSurfaceActive` 与 `bgSurface` 的对比度均 ≥ 3:1，保证选中边界清晰但不刺眼。
- 透底层：文件夹插件使用 `bgFolderSurface` 半透明底色（文件插件仍保持透明无底色），在毛玻璃、纯色与背景图片上均保留一定的背景透出，同时为图标、文字、选中描边与列表态默认边框提供柔和承托，避免透明区域上单根边框显得突兀；容器内叠加时仍保持半透明效果。

### 2.2 间距 / 圆角 / 字号 / 字重

| 类别 | 令牌 | 值 |
|---|---|---|
| 间距 | `space1` ~ `space6` | 4 / 8 / 12 / 16 / 24 / 32 px |
| 缩放热区 | `resizeEdge` / `resizeCorner` | 6 / 12 px（`BaseWindow` 与 `DesktopItem` 共用） |
| 切页滑动阈值 | `pageSwipeThreshold` | 48 px（主窗口空白区拖动松手后完成切页的最小水平位移，需大于 `space2` 锁定距离且水平位移大于垂直位移；未超过则回弹，见 4.1 / 5.12） |
| 切页滑动动画 | `pageSlideHalfDuration` | 160 ms（拖动跟手阶段无动画；松手后切页滑出/滑入各一段，总计约 320 ms，未超过阈值回弹一段 160 ms；`Easing.OutCubic`，仅滑动松手后运行一次，无循环/`Timer`，见 5.12 / 第 6 节） |
| 分页指示圆点 | 复用 `space2` / `space1` / `radiusFull` / `accent` / `textDisabled` | 圆点直径 8px、间距 4px、全圆；当前页 `accent`，其余 `textDisabled`（不新增令牌，仅指示当前页，非交互） |
| 插件标题栏/容器令牌 | `pluginHeader` / `containerHeader`（别名）/ `containerPadding` / `containerGap` | 24 / 24 / 8 / 8 px（插件标题栏显示时的高度、容器内边距与子项间距，与 C++ `DesktopLayout` 容器布局常量一致） |
| 文件图标 | `fileIconSize` | 64 px（`PluginPlaceholder` 显示系统图标时的边长；无图标占位图元仍为 `space6` = 32px） |
| 时钟表盘 | `clockDial` | 64 px（表盘模式下单个圆形表盘基准边长，随插件内容区缩放，见 5.13） |
| 时钟表盘单元格 | `clockAnalogCellWidth` | 124 px（表盘样式名称/日期/星期标签基准块宽，按 `labelScale` 缩放；多时区按该基准宽紧凑排列，表盘放大时块宽跟随表盘边长，避免均分拉宽造成时钟间距过大、也避免随高度放大时把多时区挤成单列） |
| 时钟标签缩放上限 | `clockLabelMaxScale` | 1.35（时钟名称与日期/星期字号、表盘单元格基准宽的缩放上限；达到上限后文字不再随卡片继续放大，避免日期行过宽挤占表盘空间） |
| 时钟翻页卡 | `clockFlipBigWidth` / `clockFlipBigHeight` / `clockFlipSecondsWidth` / `clockFlipSecondsHeight` | 28 / 44 / 16 / 28 px（数字样式 `HH:mm` 大翻页卡与秒数小翻页卡基准尺寸，随内容缩放与网格单元格缩放派生，见 5.13） |
| 时钟翻页动效 | `clockFlipHalfDuration` | 100 ms（数字翻页单程时长；上下半程共约 200 ms，仅数字变化时触发一次，无循环） |
| 时钟翻页颜色 | `clockFlipCardTop` / `clockFlipCardBottom` / `clockFlipCardSeam` / `clockFlipCardBorder` / `clockFlipDigit` / `clockFlipAccent` | 深浅色均使用深色翻页卡：上半卡 `#1F2228`（浅色 `#343941`）、下半卡 `#16181C`（浅色 `#292D34`）、中缝 `#0B0C0E`（浅色 `#15171B`）、描边 `#454C56`（浅色 `#3A3F47`）、数字 `#F2F4F7`（浅色 `#FFFFFF`）、秒数与冒号 `#EBAE77`（浅色 `#F0B27A`）（保证与宿主背景对比度） |
| 时钟缩放基准 | `clockBaseWidth` / `clockBaseHeight` / `clockMinScale` / `clockMaxScale` | 170 / 88 / 0.6 / 4（单时区翻页时钟实际内容基准宽高：170 与 `flipBaseWidth` 一致，88 覆盖 HH:mm 大卡与名称/日期两行文字及间距；内容区缩放系数 = 宽高比例取小并夹取，用于字号、间距与表盘等比缩放；单时区/表盘单元格会按可用区域进一步放大填充，减少外圈留白） |
| 文件夹条目悬停/提示 | `folderEntryHoverDuration` / `folderTooltipDelay` / `folderTooltipMaxWidth` | 120 ms / 500 ms / 256 px（条目悬停覆盖层 opacity 单次淡入淡出时长；悬停停留后显示 tooltip 的单次延时；tooltip 内容最大宽） |
| 圆角 | `radiusSm` / `radiusMd` / `radiusLg` / `radiusFull` | 6 / 10 / 14 / 999 px |
| 字号 | `fontCaption` / `fontBody` / `fontSubtitle` / `fontTitle` / `fontHeading` / `fontDisplay` | 12 / 13 / 15 / 18 / 22 / 32 px |
| 字重 | `fontWeightRegular` / `fontWeightMedium` / `fontWeightSemiBold` | 400 / 500 / 600 |
| 字体 | `fontFamily`（按平台解析，不打包字体） | Windows：`Microsoft YaHei UI`；macOS：`PingFang SC`；Linux：`Noto Sans CJK SC`（缺失时由 Qt 回退系统字体） |

### 2.3 材质填充透明度与背景层

`Theme` 暴露与材质对应的着色层 alpha（按下表映射到 `bgWindow` 的 rgba）：

| 材质（有效值） | 浅色 alpha | 深色 alpha | 说明 |
|---|---|---|---|
| `solid` | 1.00 | 1.00 | 纯色，默认 |
| `frosted` | 0.65 | 0.60 | 叠在原生毛玻璃背景之上 |
| `frostedDegraded` | 0.88 | 0.88 | 无原生背景模糊支持时的近似（Linux） |

- `Theme.alphaImageTint`（0.35）：有背景图片时着色层在此系数基础上叠加，保证文字可读。
- 主窗口不再提供背景层透明度设置（已移除）；背景图片与着色层始终按上表系数绘制。
- `Theme` 不提供通用交互时长/缓动令牌（交互无动画）；仅提供第 2.4 节的特效专用令牌、时钟翻页动效令牌 `clockFlipHalfDuration` 与文件夹条目悬停/提示令牌 `folderEntryHoverDuration` / `folderTooltipDelay` / `folderTooltipMaxWidth`。

### 2.4 特效令牌

`Theme` 为 `EffectLayer` 暴露颜色、透明度与时长令牌（浅色/深色各一套，避免在 QML 中硬编码）：

| 令牌 | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `effectAuroraA` / `effectAuroraB` / `effectAuroraC` | `#D9844A` / `#3FA7A0` / `#7C6FE0` | `#E19A5C` / `#4FC3B8` / `#8E7CF0` | 极光三条光带（柚木橙 / 青绿 / 紫） |
| `effectAuroraOpacity` | `0.30` | `0.24` | 极光光带整体不透明度 |
| `effectStar` | `#8F4E1F` | `#FFE7C4` | 星空点颜色 |
| `effectStarOpacityMin` / `effectStarOpacityMax` | `0.15` / `0.80` | `0.08` / `0.85` | 星空闪烁透明度区间 |
| `effectMeteor` / `effectMeteorOpacity` | `#A55A24` / `0.85` | `#FFF6E3` / `0.9` | 星空流星颜色与尾迹峰值不透明度 |
| `effectAuroraSlow` / `effectAuroraMid` | `18000 ms` / `14000 ms` | 同左 | 极光往复漂移周期 |
| `effectStarTwinkleMin` / `effectStarTwinkleMax` | `1600 ms` / `3800 ms` | 同左 | 星空单次明暗周期范围 |

## 3. 材质规范

### 3.1 表现定义

| 材质 | 组成 | 平台实现 |
|---|---|---|
| 纯色 `solid` | 不透明 `bgWindow` + 普通窗口 1px `borderStrong` 外框（主窗口不绘制外框） | 无平台调用（成本最低） |
| 毛玻璃 `frosted` | 原生背景模糊 + 半透明着色层 + 外框 | Windows：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_BLURBEHIND`）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`）。macOS：`NSVisualEffectView`（`blendingMode = BehindWindow`，`material = UnderWindowBackground`，`state = Active`，appearance 随有效明暗）。Linux：降级 `frostedDegraded`（α 0.88，无模糊） |

> 透明、液态玻璃（`transparent` / `liquidGlass`）已移除，不保留 UI 入口与实现代码；历史配置值回退 `solid`。历史材质值 `acrylic` 映射为 `frosted`。
>
> 原生层（`MaterialBackend`）只负责启用/关闭系统背景模糊（及 Win11/macOS 的明暗外观）；窗口着色与背景图片均由 QML `GlassSurface` 提供。

### 3.2 降级矩阵

- Windows 10：无 Mica；毛玻璃用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_BLURBEHIND`（GradientColor `0x01000000` 仅用于启用背景模糊，着色由 QML 层负责）。不使用 `ACCENT_ENABLE_ACRYLICBLURBEHIND`：它在拖动窗口时逐帧重算模糊，实测明显发滞，已废弃。拖动/缩放期间**保持原生模糊开启**，用户全程看到真实毛玻璃；拖滞通过立即暂停 `EffectLayer` 动画重绘规避（见 3.3.1）。
- Windows 11 22H2+：优先 DWM backdrop（`DWMWA_SYSTEMBACKDROP_TYPE`，毛玻璃用 `TransientWindow`）。
- macOS 12+：`NSVisualEffectView`。
- Linux：有合成器 → `frostedDegraded`；无合成器 → 全部退化为 `solid`。

### 3.3 材质切换过渡（防闪）

切换材质时不同时修改 QML 着色层 alpha 与原生毛玻璃开关，采用两阶段过渡（C++ `WindowManager` 编排，不使用 QML 动画）：

- 纯色 → 毛玻璃：先以旧的不透明 QML 着色层覆盖窗口并开启原生模糊；延迟 60 ms（`kMaterialSettleMs`）待合成器稳定后再切换 `MaterialBackend.effectiveMaterial`，让 QML 着色层降到毛玻璃 alpha。
- 毛玻璃 → 纯色：先立即切换 `effectiveMaterial` 让 QML 着色层变为不透明（覆盖原生模糊），延迟 60 ms 后再关闭原生模糊。
- Linux 等无原生模糊切换的平台直接即时切换，无延迟。
- 快速连续切换时后一次请求会取消前一次未完成的定时过渡，保证最终状态与设置一致。

### 3.3.1 窗口拖动/缩放期间的状态（保留毛玻璃）

- 进入系统移动或缩放前，`BaseWindow` 通过 `WindowManager.beginWindowMove(window)` 将 `windowMoving` 置为 `true` 立即暂停 `EffectLayer` 动画；原生毛玻璃**保持开启**，拖动/缩放全程可见真实模糊；macOS/Linux 不操作原生视图。
- `GlassSurface` 始终保持 `alphaFrosted` 半透明着色，不切换为不透明，也不会因拖动改变着色形态。
- 系统移动/缩放循环返回后调用 `WindowManager.endWindowMove(window)`，以 200 ms 单次去抖等待停止操作（期间 `x`/`y` 变化会续期）；超时后清除 `windowMoving` 恢复特效动画。
- 拖动期间发生材质/主题切换时按 3.3 的两阶段过渡正常应用到所有窗口；同一时刻只有一个窗口处于移动/缩放状态。
- `EffectLayer` 同步读取 `hostMoving` 暂停动画，避免阻塞式系统移动循环期间动画继续重绘放大拖滞；原生模糊不关闭、不重建，避免拖动时毛玻璃消失或闪烁。

### 3.4 降级提示

当 `EffectiveMaterial != AppSettings.material` 时，设置窗口"材质"行下方显示一行 caption（`textSecondary`、`fontCaption`）：

- zh_CN：`当前环境不支持毛玻璃效果，已降级显示。`
- en：`Frosted glass is unavailable on this system; a fallback appearance is used.`

## 4. 窗口规范

通用：

- 公共窗口壳：`src/ui/components/BaseWindow.qml`（根类型 `Window`）统一提供无边框/透明窗口、`GlassSurface`、`EffectLayer`、`AppTitleBar` 与可缩放热区；`showTitleBar` 默认 `true`，`MainWindow.qml` 设为 `false`（不显示应用标题栏与品牌区，`titleBarHeight` 为 0），其余窗口保持默认。`MainWindow.qml`、`SettingsWindow.qml`、`PluginMarketWindow.qml`、`FolderSettingsWindow.qml` 与 `ClockSettingsWindow.qml` 均从 `BaseWindow` 派生（其中两个设置对话框再派生自共享 `DialogWindow`，统一固定 560×560、Esc 关闭与内容边距），只声明各自尺寸、标题、关闭行为与内容区。`MainWindow` 覆盖窗口标志为 `Qt::Window | Qt.FramelessWindowHint | Qt.WindowStaysOnBottomHint`、`resizable: false` 并初始 `visible: false`，几何由 `WindowManager` 按主屏工作区同步；`WindowManager` 在主窗口创建后调用平台层 `Taskbar::hideIcon()`（Windows 设为工具窗口移除任务栏与 Alt+Tab 图标，macOS/Linux 为空操作降级）。修改材质、背景图片挂载、标题栏或特效只需改 `BaseWindow.qml`。`BaseWindow` 暴露 `windowMoving` 状态与 `startWindowMove()` / `startResize(edges)` 方法，统一包裹系统移动/缩放调用并通知 `WindowManager` 暂停/恢复特效（原生毛玻璃不关闭）。
- 无边框窗口：`flags: Qt.Window | Qt.FramelessWindowHint`，窗口 `color` 透明；窗口为直角（设置/市场等普通窗口依赖系统合成与 1px 外框界定边界，不做遮罩圆角；主窗口关闭外框）。
- 外框：设置/市场等普通窗口绘制 1px `borderStrong`；主窗口设置 `showBorder: false` 不绘制外框，避免背景图片/材质边缘被 1px 线条覆盖。
- 标题栏高度 40px（仅 `showTitleBar: true` 的窗口）；可拖拽区域 = 标题栏除按钮外区域；拖动用 `startWindowMove()`（内部调用 `startSystemMove()` 并通知 `WindowManager` 暂停/恢复特效），失败才走手动兜底。主窗口无标题栏，不提供拖动移动。
- 缩放：四边 6px、四角 12×12 不可见热区，调用 `startResize(Qt.Edges)`（内部调用 `startSystemResize()` 并通知 `WindowManager` 暂停/恢复特效）；主窗口 `resizable: false` 不提供缩放热区，设置窗口/插件市场弹窗/设置对话框保持可缩放配置。
- 焦点：键盘 Tab 可达所有交互控件，焦点控件显示 2px `focusRing` 描边。

### 4.1 主窗口（`MainWindow.qml`）

| 项 | 规格 |
|---|---|
| 窗口几何 | 启动时由 `WindowManager` 按主显示器工作区 `QScreen::availableGeometry()` 固定铺满（保留任务栏可用区域）；不可移动、不可缩放（无最小/最大尺寸限制，不创建缩放热区）；主屏分辨率/任务栏位置或显隐变化时自动重新贴合，无轮询定时器 |
| 窗口层级 | `flags: Qt.Window | Qt.FramelessWindowHint`（非 Windows 平台额外带 `Qt.WindowStaysOnBottomHint` 作为降级兜底；Windows 的底层 Z 序由平台层接管），始终位于普通应用窗口之下、点击不置顶、显示/恢复时不置前/不抢焦点，覆盖原桌面壁纸与图标；不受系统"显示桌面"（Win+D / 任务栏显示桌面按钮 / macOS 显示桌面 / Linux 显示桌面）影响的能力由 C++ 平台层 `DesktopLayer::apply` 提供（Windows 撤销系统触发的最小化并禁用过渡动画，macOS 桌面图标窗口层级，Linux X11 桌面窗口类型）；Windows 平台层通过 `Taskbar::hideIcon` 设置 `WS_EX_TOOLWINDOW` 并清除 `WS_EX_APPWINDOW`，主窗口不显示任务栏图标与 Alt+Tab 条目；初始 `visible: false`，由 `WindowManager::showMain()` 贴合几何后显示；Alt+F4 / 托盘"隐藏主窗口" / 双击主窗口空白区域隐藏到托盘并露出原桌面（Windows 无任务栏关闭/最小化入口），主窗口隐藏期间双击系统桌面空白区域（排除桌面图标、任务栏与其它窗口）恢复显示（`DesktopWatcher`） |
| 标题栏 | 无应用标题栏：`showTitleBar: false`，不显示 `AppTitleBar`、品牌区/副标题及自带最小化/关闭按钮；窗口标题仍为 "TeakDesk"（Windows 下不显示在任务栏与 Alt+Tab） |
| 内容区 | 无外边距与品牌区：`DesktopSurface` 四边贴边铺满整个窗口（透明无卡片底色/圆角/描边，保留 `GlassSurface` 背景图片/材质/颜色与 `EffectLayer` 特效可见；`GlassSurface` 设置 `showBorder: false` 无 1px 外框），画布内边距 `space2` |
| 桌面区 | 多桌面页（页数 = 有插件的页数 + 1，末尾始终保留一个空页，不设固定上限；当前页 `DesktopLayout.currentPage`，无新增/删除页 UI；向空页添加/拖入插件自动追加新的末尾空页；删除某页最后一个插件后移除该空页、后续页前移，当前页落到新的末尾空页）；各页组件独立（添加、外部拖入、删除、拖动、缩放、折叠、容器操作只作用于当前页）；每页无组件时居中显示引导文案（`fontBody`、`textDisabled`，走翻译："从托盘打开插件市场，添加图标或小组件。"）；组件以绝对坐标排布在画布内，可拖拽、可磁吸，不滚动；主窗口任意位置可接收外部拖入的本地文件/文件夹（见 5.12）；空白区域（无组件/容器覆盖处）左键双击隐藏主窗口到托盘（插件/容器/标题栏/文件夹列表自身消费事件不触发），右键弹出宿主 C++ 菜单（刷新 / 新建 ▸（文件夹 + Windows ShellNew 系统新建类型；macOS/Linux 仅文件夹）/ 设置，不触发切页、拖动或隐藏；见 5.12），并支持按住鼠标左键水平拖动：超过 `Theme.space2`（8px）且水平位移大于垂直位移后画布跟手水平平移（限制在单窗口宽度内）；松手时若水平位移超过 `Theme.pageSwipeThreshold`（48px）且大于垂直位移，向左滑进入下一页、向右滑回到上一页，末页向左滑回首页、首页向右滑回末页（双向循环），否则回弹回当前页；拖动/点击插件、容器或容器子项不触发切页；文件夹设置对话框打开期间禁用切页；底部居中显示与页数相同的圆点（`Theme.space2` 直径、`Theme.space1` 间距、`Theme.radiusFull`，当前页 `Theme.accent`、其余 `Theme.textDisabled`，仅指示不响应点击）；松手后播放单次平移动画（超阈值切页：当前页从当前偏移继续向滑动方向滑出、模型切换后新页从反方向滑入，两段各 `Theme.pageSlideHalfDuration` 160ms；未超阈值回弹：当前页从当前偏移滑回 0，单段 160ms；`Easing.OutCubic`，无 `Timer`/循环；拖动跟手阶段不运行动画，释放后动画期间禁用切页与插件交互、重复滑动忽略）；圆点高亮随切页即时更新且自身无动画 |
| 桌面组件 | 空占位卡片默认底色 `bgSurfaceActive`、`radiusMd`、1px `borderSubtle`；文件插件（模型角色 `backgroundVisible: false`）不显示卡片底色，紧凑态静止无边框且仅在按下/拖动/缩放中显示 1px `borderSelected` 边框（低饱和中性石板灰，不使用 `accent` 强调色）；文件夹插件同样声明 `backgroundVisible: false`，但由 `DesktopItem` 绘制半透明底色 `bgFolderSurface`（浅色约 55% 白 / 深色约 60% 深灰，保留背景图片与毛玻璃透出，容器内叠加仍半透明），紧凑态静止无边框、仅交互中显示 1px `borderSelected` 边框，文件夹列表态（显示标题栏）静止显示与容器一致的 1px `borderStrong` 边框；交互中组件提升至其它组件之上；标题栏是否显示由插件按当前尺寸控制（模型角色 `titleBarVisible`）：显示时顶部为 24px 通用标题栏 `PluginTitleBar`（插件名 `fontCaption`、`fontWeightMedium`、`textSecondary` 水平居中省略；右侧依次为设置按钮与折叠按钮，紧凑 `IconButton` 16×16 + QML 图元图标），设置按钮点击弹出含"设置 / Settings"与"删除 / Delete"的菜单（文件夹插件的"设置"打开文件夹设置对话框，时钟插件的"设置"打开时钟设置对话框，其它插件暂为占位无动作）；标题栏下方内容区：天气等占位插件由 `PluginPlaceholder` 提供，时钟插件由 `ClockWidget.qml` 按全局时钟样式与所选时区（默认系统当前本地 UTC 偏移对应的固定偏移时区）显示实时时间与日期：仅按 UTC/UTC 偏移时区 ID（`UTC` 与 `UTC±HH:MM`，不含城市与 `Etc/*`）展示与选择，每个时区可设置全局自定义名称（别名），未设置时显示该固定偏移 ID；数字样式为翻页时钟（`HH:mm` 四张大翻页卡 + 右侧两张秒数小翻页卡，仅数字值变化时单次短时翻页动画、无 `Timer`/循环，名称居中显示在各自时钟下方，日期与本地化星期在名称下方），单时区居中并保留左右外间距、多时区按自动换行网格排列并可滚动；表盘样式为可滚动的静态圆形表盘网格（每时区一个表盘，下方始终依次为自定义名称/回退时区 ID 与日期/本地化星期，不因宽卡片改为左右并排），内容随插件卡片尺寸等比缩放，按秒更新（详见 5.13）；模型角色 `iconSource` 非空（文件/文件夹）时 `PluginPlaceholder` 显示系统图标（`Theme.fileIconSize` 64px，按窗口像素比取清晰尺寸，图标与名称间距 `space1`）+ 真实名称（`fontCaption`、`fontWeightMedium`、`textPrimary`，最多两行省略），名称换行时模型有效高度向下增长、图标顶部位置保持不变（不会被文字顶高）；`iconSource` 为空时显示 `space6` 方形占位图元 `bgSurface`、`radiusSm`、1px `borderStrong` + 插件本地化名称（居中省略）；不显示标题栏时内容区占满整个组件且不可折叠。折叠时仅保留标题栏高度并隐藏内容区，再次点击恢复；默认尺寸为天气 220×144、时钟 188×120、文件 96×96、文件夹 96×96；时钟/天气/文件夹可缩放（最小 160×100 / 180×120 / 96×96，最大由视口约束），文件固定尺寸；文件恒不显示标题栏；文件夹 96×96 紧凑态为无标题栏图标（复用 `PluginPlaceholder`），任一方向拉大超过 96px 进入列表态显示标题栏与容器式外边框并呈现真实文件条目网格（绑定目录过滤后的直接子文件，条目无卡片底色/无边框，72×84 纵向固定卡片、`Theme.space6 + Theme.space1` 36px 系统图标 + 最多两行 `fontCaption` 文件名省略，无匹配时居中显示本地化空提示）；容器卡片尺寸由子项自动推导，不可从插件市场添加 |
| 容器组件 | 外层卡片 `bgSurface`、`radiusMd`、1px `borderStrong`（拖动中边框切换为 `borderSelected`，其所在顶层 Loader 置顶；容器内子项拖动或缩放时容器整体置顶）；顶部 24px 复用同一个 `PluginTitleBar`（标题居中 + 设置/折叠按钮；设置菜单"删除"连同容器与子项整体移除），标题栏空白区域即拖动条（悬停与拖动均保持系统默认箭头光标，不显示手形）；折叠时隐藏全部子项，仅保留标题栏；内容区左右/底部内边距 8px，子项按自动换行网格排列、间距 8px，子项复用桌面组件外观、标题栏（依各子项 `titleBarVisible` 按需显示）与缩放手柄；容器正常至少含两个子项；子项少于两个时由 C++ 立即删除容器（仅剩一个子项时恢复为顶层普通组件并移动到容器原左上角位置，为空则直接移除；QML 空占位仅作防御性兜底）；容器无缩放手柄、不可嵌套 |
| 交互 | 显示标题栏的插件仅支持按住标题栏空白区域拖动（`DesktopItem.dragArea` 高度取 `Theme.pluginHeader`，插件内容区不响应拖动；主体非标题栏区域由 `bodyBlocker` 消费左键，不穿透触发桌面空白区切页，容器主体空白区同理）；文件插件与 96×96 紧凑图标态文件夹不显示标题栏，仍可按住整卡任意位置拖动；容器与容器内显示标题栏的子项沿用标题栏空白区域拖动。拖动时每帧调用 C++ `snapPosition` 计算 8px 磁吸与边界夹取（相邻组件边对边与桌面边界均留 8px，同边/中线精确）；可缩放插件四边/四角为缩放热区（`Theme.resizeEdge` 6px、`Theme.resizeCorner` 12px），悬停显示 `SizeHorCursor` / `SizeVerCursor` / `SizeFDiagCursor` / `SizeBDiagCursor`，拖拽时由 C++ `resizeItem` 计算新矩形；松手调用 `finishItemDrop`（普通组件，文件落点深度重叠 >24px 的已绑定文件夹优先走“文件拖入文件夹”）/ `finishChildDrag`（容器子项）/ `commitItemPosition`（缩放）保存位置与尺寸；文件插件（顶层或容器子项）拖到已绑定主目录的文件夹插件（顶层或未折叠容器子项）且落点深度重叠 >24px 时不创建容器，改为把真实文件移入文件夹主目录、刷新列表并移除桌面文件插件（失败时顶层恢复拖动前位置或子项保持原槽位，不建容器，见 AC-31）；文件夹列表态的文件条目可按住拖出（移动超过 `Theme.space2` 8px 显示静态图标+名称预览；在源文件夹范围外松手时先判断落点是否位于另一个已绑定主目录的文件夹插件矩形内（顶层或未折叠容器子项），命中则把真实文件移入目标主目录（同名自动重命名、不创建桌面插件、失败不改源）；否则移动到 `<数据目录>/desktop` 并还原为新顶层文件插件，见 AC-34/AC-37；子文件夹条目不参与拖拽）；文件/文件夹插件卡片与文件夹列表条目右键直接弹出系统资源管理器等价菜单（Windows 原生 `IContextMenu`，macOS/Linux 降级菜单；不新增自绘 QML 菜单、无动画/定时器/`Timer`）：文件夹列表条目右键已选中项作用于整个选中集合、右键未选中项先改为单选该项，右键列表空白/标题栏/紧凑文件夹/文件插件卡片作用于插件绑定路径（见 AC-38）；主窗口空白区域右键弹出宿主 C++ `QMenu`（刷新 / 新建 ▸（文件夹 + 系统新建类型）/ 设置，见 5.12 与 AC-42），容器/标题栏/缩放手柄/文件夹列表等均消费右键不穿透；其余情况轻微重叠弹开、严重重叠自动收纳为容器（新建容器占用其它顶层项位置时将其它项弹开留 8px 间距而非移动新容器）；容器头部拖动整体移动，子项可在容器内拖动松手按最近槽位更换排列位置，拖出容器恢复独立；容器仅剩一个子项时自动删除容器并恢复剩余子项为顶层（为空则直接移除）；拖动或缩放中的顶层组件、容器以及含正在拖动/缩放子项的容器始终渲染在其它顶层项之上，无动画、无阴影、无吸附辅助线；切页仅由空白区滑动触发，不改变其它页组件；当前页的拖动/缩放/删除/折叠/容器操作立即写入 `desktop.json`，切页时也会保存当前页与页号 |

### 4.2 设置窗口（`SettingsWindow.qml`）

| 项 | 规格 |
|---|---|
| 尺寸 | 固定 640×460，不可缩放 |
| 标题栏 | 左：标题"设置 / Settings"（`fontBody`、`fontWeightMedium`）；右：关闭按钮；Esc 触发关闭 |
| 布局 | 标题栏下方左右布局：左侧导航栏（宽 156px，右边 1px `borderSubtle` 分隔线），右侧内容区（内边距 `space4` / 左右 `space5`） |
| 左侧导航 | `SidebarItem` 列表：常规（默认选中）、外观；切换只改选中项与右侧页面，无动画 |
| 右侧页面 | 顶部页面标题（`fontTitle`、`fontWeightSemiBold`、`textPrimary`）→ 设置卡片（`bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`；行间距 `space3`）；常规/外观页底部均显示占位提示（`fontCaption`、`textDisabled`："更多选项持续完善中。"） |
| 关闭 | 关闭 = 窗口销毁（内存释放） |

设置项布局（`SettingRow`）：左侧标签列（标题 `fontBody` `fontWeightMedium` `textPrimary` + 可选说明 `fontCaption` `textSecondary`），右侧控件右对齐；行最小高度 44px。

| 分类 | 设置项 | 控件与选项 |
|---|---|---|
| 常规 | 界面语言 | `Dropdown` 下拉列表：跟随系统 / 中文 / English（语言名称用母语写法不翻译） |
| 常规 | 开机启动 | `ToggleSwitch`（默认关） |
| 常规 | 数据目录 | 路径 `Text`（`fontCaption`、`textSecondary`、中部省略、最大宽度 `Theme.space6 * 3`）+ `TextButton` "选择…"（主按钮，调用 `WindowManager.chooseDataDirectory()` 弹原生目录选择器）+ `TextButton` "重置"（仅 `AppSettings.dataDirectory !== AppSettings.defaultDataDirectory` 时可见，点击恢复默认路径） |
| 外观 | 背景图片 | `TextButton` "选择图片…"/"更换图片…"（主按钮）+ "清除"（仅已选图片时显示）；点击主按钮调用 C++ `WindowManager.chooseBackgroundImage()` 弹原生文件对话框（png/jpg/jpeg/webp/bmp），不引入 `QtQuick.Dialogs` |
| 外观 | 材质 | `SegmentedControl`：纯色 / 毛玻璃；降级时下方显示降级提示 |
| 外观 | 颜色 | `SegmentedControl`：浅色 / 深色（默认浅色，不跟随系统） |
| 外观 | 特效 | `Dropdown`：不使用（默认，`none`）/ 极光（`aurora`）/ 星空（`starlight`）；驱动 `AppSettings.effect` |

### 4.3 插件市场弹窗（`PluginMarketWindow.qml`）

| 项 | 规格 |
|---|---|
| 尺寸 | 固定 480×560，不可缩放，非模态；单实例，关闭即销毁 |
| 标题栏 | 左：标题"插件市场 / Plugin Market"（`fontBody`、`fontWeightMedium`）+ 应用图标；右：关闭按钮；Esc 关闭 |
| 内容区 | 顶部一行引导文案（`fontBody`、`textSecondary`）："选择要添加到主窗口的插件。"；下方列表卡片（`bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`） |
| 插件条目 | 纵向排列（间距 `space3`）；每行卡片 `bgSurfaceActive`、`radiusMd`、1px `borderSubtle`、内边距 `space3`：左侧 `space6` 占位图元（`bgSurface`、`radiusSm`、1px `borderStrong`）→ 中间名称（`fontSubtitle`、`fontWeightMedium`、`textPrimary`）+ 描述（`fontCaption`、`textSecondary`，换行）→ 右侧 `TextButton` "添加"（主按钮） |
| 内置条目 | 按模板 `pluginId` 排序：时钟（Clock / 显示所选时区的时间与日期。）/ 天气（Weather / 天气小组件占位。）两个可手动添加条目；文件与文件夹为内置插件（不进入模板目录与市场，仅由外部拖入或 `addPlugin` 创建）及容器模板 `"container": true`（仅由拖动严重重叠自动创建）不在市场展示；来自安装目录 `plugin-templates/<id>/plugin.json` 模板清单（打开市场时刷新扫描），点击"添加"复制模板插件为唯一实例（时钟实时走时、天气占位），无在线下载 |
| 交互 | 点击时钟/天气"添加"：调用 `DesktopLayout.addPlugin(pluginId)` 追加占位组件到桌面 → `WindowManager.showMain()` 显示主窗口（恢复桌面底层固定铺满，不置前） → 关闭本弹窗（触发销毁） |

### 4.4 文件夹设置对话框（`FolderSettingsWindow.qml`）

| 项 | 规格 |
|---|---|
| 尺寸 | 通过共享 `DialogWindow` 固定 560×560（紧凑尺寸），不可缩放，非模态；单实例，关闭即销毁；仅用于修改已有文件夹（标题栏"设置"，顶层或容器子项） |
| 标题栏 | 左：标题"文件夹设置 / Folder Settings"（`fontBody`、`fontWeightMedium`）；右：关闭按钮；Esc 取消并关闭（共享 `DialogWindow` 统一处理 Esc 与标题栏关闭） |
| 顶部说明 | 一行说明文案（`fontBody`、`textSecondary`）："选择文件夹展开时要显示的文件夹和文件。" |
| 表单卡片 | 使用共享 `DialogCard`（`bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`、内容间距 `space2` 以压缩纵向空间）；① 文件目录区：小节标题"文件目录"（`fontBody`、`fontWeightMedium`、`textPrimary`）；其下为列表框（使用共享 `DialogListBox`：`bgSurface`、`radiusMd`、1px `borderSubtle`、高 `Theme.space6 * 3`（可视 3 行目录），统一内置右侧 `ScrollBar`），内部 `Flickable` + `Column` + `Repeater` 逐行显示已添加目录（行高 `Theme.space6`，路径 `Text` 单行省略，右侧 `IconButton` 绘制"×"移除该项）；列表条目可点击选中（`selectedPathIndex` 按 `SidebarItem` / `Dropdown` 选中规范高亮：选中行底色 `bgSurfaceActive` + 左侧 3px `accent` 指示条 + 文字 `textPrimary` `fontWeightSemiBold`，未选中文字 `textSecondary`，悬停底色 `bgSurfaceHover`；鼠标点击仅切换选中并清除键盘焦点，不显示 `focusRing` 描边；支持 Tab 聚焦与 Space/Return 选中，键盘聚焦时按全局规范显示 2px `focusRing` 描边），空列表时居中显示提示"尚未添加文件夹。"；内容超出时可滚动（滚轮/拖动滚动条），不引入 `QtQuick.Controls` 与动画。列表框下方仅放置一个左对齐 `TextButton` "添加"（调用 `WindowManager.chooseFolder(lastPath)` 弹原生目录选择器，选中的目录追加到列表并自动选中新条目，忽略空值与重复项）；列表内容区由 `acceptedButtons: Qt.NoButton` 的 `MouseArea` 热区处理滚轮（不拦截点击与条目选中）；② 过滤类型：`SettingRow`（`Layout.minimumHeight: Theme.space6 + Theme.space1` 即 36px），标题"过滤类型："（末尾带冒号），右侧 `TextInputField` 宽 342（与卡片内容区协调），占位提示"例如 png, jpg, txt（逗号分隔，留空为全部）"；③ 递归选项：`Checkbox` "包含子文件夹中的文件"（`checked` 绑定对话框递归状态，切换即时更新本地状态）；④ 排序方式：`SettingRow`（36px），标题"排序方式："，右侧 `SegmentedControl`（选项"按文件名" `name` 默认 / "按修改日期" `modified`，仅改本地草稿；排序方向固定为按文件名升序（a-z，忽略大小写）、按修改日期降序（近到远），不提供升/降序设置）；⑤ 显示方式：`SettingRow`（36px），标题"显示方式："，右侧 `SegmentedControl`（选项"网格显示" `grid` 默认 / "列表显示" `list`，仅改本地草稿）；添加/移除仅改本地列表，点击“确定”时由 C++ 统一校验全部路径 |
| 提示与错误 | 底部不显示过滤说明提示（原"留空或使用 * 表示显示所有类型；文件夹始终显示。"已移除）；校验失败时在卡片下方显示一行错误文案（`fontCaption`、`danger`），不关闭对话框且不改变既有设置 |
| 底部按钮 | 复用共享 `DialogActionBar`（右对齐，"取消"次按钮 + "确定"主按钮，与时钟设置对话框完全一致）：取消调用 `window.close()` 丢弃草稿；确定调用 `window.submit()`，由 `DesktopLayout.applyFolderSettings(targetRow, targetChildIndex, {paths, extensions, recursive, sort, display})` 校验并应用，成功后关闭对话框；所有输入即时无动画 |
| 状态加载 | 打开时调用 `DesktopLayout.folderSettingsData(targetRow, targetChildIndex)` 回填目录列表 `paths`（兼容仅有 `path` 时回退单元素）、扩展名（逗号连接）、`recursive` 复选框、排序方式 `sort` 与显示方式 `display`（缺省/非法回退 `name`/`grid`）；无过滤时对应输入为空、复选框未勾选、排序默认按文件名、显示默认网格 |

### 4.5 时钟设置对话框（`ClockSettingsWindow.qml`）

| 项 | 规格 |
|---|---|
| 入口 | 时钟插件标题栏右上角设置按钮 → 菜单"设置 / Settings"；系统设置窗口不含时钟页 |
| 尺寸 | 通过共享 `DialogWindow` 固定 560×560（紧凑尺寸），不可缩放，非模态；单实例，关闭即销毁（详见 5.17） |
| 标题栏 | 左：标题"时钟设置 / Clock Settings"（`fontBody`、`fontWeightMedium`）；右：关闭按钮；Esc 关闭（共享 `DialogWindow` 统一处理 Esc 与标题栏关闭） |
| 内容区 | 与文件夹设置对话框共用 `DialogWindow` 内容边距与纵向间距（`Theme.space3`）、共享 `DialogCard` 卡片样式、`DialogListBox` 列表框样式与 `DialogActionBar` 底部操作栏；样式卡片（`SettingRow` 高 36px"时钟样式" + `SegmentedControl`：数字 `digital` 默认 / 表盘 `analog`，绑定草稿 `draftStyle`）+ 时区卡片（标题"时区"、说明"选择时钟上显示的时区。至少保留一个时区。"、搜索框 `TextInputField`（占位"搜索时区"）+ `DialogListBox` 内可滚动 `ListView` 复选列表与空态，数据来自 `deskSDK.sys.availableTimeZones()` 仅创建时调用一次，为 `UTC` 与固定偏移 `UTC±HH:MM` 共 105 项、按 UTC 偏移升序）；每行主文案为时区 ID（本地偏移项显示 "%1 (Local)"）；已选时区行在同一行右侧显示可选别名输入框 `TextInputField`（行高保持单行 `Theme.space6`，不再第二行展开），输入仅更新草稿名称映射 |
| 交互 | 打开时回填当前全局设置到草稿（`draftStyle` / `draftZones` / `draftZoneNames`）；样式切换、搜索、勾选与别名输入仅改草稿，不即时写入 `AppSettings`；勾选/取消由草稿维护（至少保留一个时区，取消最后一个无效并保持勾选）；底部共享 `DialogActionBar`："取消"次按钮及标题栏关闭按钮/Esc/Alt+F4 丢弃草稿并关闭、不修改任何设置；"确定"主按钮一次性应用草稿（先增后减时区并清理取消项名称、逐项 diff 名称映射、写样式）并关闭，作用于所有时钟组件（多时区在同一时钟内同时显示，同一时区在全部时钟使用同一名称，名称未设置时显示时区 ID）；无动画、无网络请求；时区 ID 来自 UTC/UTC 偏移规范 ID（`UTC` / `UTC±HH:MM`，英文与数字，不作翻译），别名为用户输入不作翻译；搜索仅按英文时区 ID 匹配 |

## 5. 组件规范（`src/ui/components/`）

### 5.1 `GlassSurface.qml`

窗口最底层：背景图片（可选）+ 材质填充 + 可选 1px 外框（`showBorder` 默认 `true`；主窗口设为 `false`）。

- 属性：`backgroundImage`（`url`，默认空）；`showBorder`（`bool`，默认 `true`，由 `BaseWindow` 透传，主窗口设为 `false` 以让背景图片与材质直达窗口四边）；内部读取 `MaterialBackend.effectiveMaterial` 与 `Theme` 令牌。`fillAlpha` 在毛玻璃（含拖动/缩放期间原生模糊挂起时）始终取 `Theme.alphaFrosted`，不因拖动切换为不透明。
- 层级：背景 `Image`（`fillMode: PreserveAspectCrop`、`asynchronous: true`、`sourceSize` 绑定窗口尺寸以限制解码内存，仅 `backgroundImage` 非空时可见）→ 着色矩形（`bgWindow` × `tintAlpha`，其中 `tintAlpha = 有图片 ? fillAlpha × Theme.alphaImageTint : fillAlpha`）→ 1px 外框（仅 `showBorder: true` 时可见，`borderStrong`）。
- 主窗口传入 `AppSettings.backgroundImageUrl` 且 `showBorder: false`；设置窗口使用默认值（无图片、保留 1px 外框）。
- 不使用 `ShaderEffect`/`MultiEffect`/`ShaderEffectSource`，不做实时模糊，不含任何动画；可选特效由独立的 `EffectLayer` 叠加在内容之上，见 5.11。

### 5.2 `AppTitleBar.qml`

- 属性：`title`、`iconSource`、`showMinimizeButton`、`windowRef`（宿主 Window，用于 `startSystemMove()`）。仅 `BaseWindow.showTitleBar: true` 的窗口显示；主窗口隐藏标题栏且不显示最小化/关闭按钮。
- 40px 高；整条标题栏为拖拽区（`onPressed` 调 `windowRef.startWindowMove()`），按钮覆盖其上不参与拖拽。
- 发出信号：`minimizeClicked()`、`closeClicked()`。
- 布局：左起 `space4` 应用图标 16px + 标题（`fontBody` / `fontWeightMedium`）；右侧按钮组右间距 `space1`、按钮间距 `space1`。

### 5.3 `IconButton.qml`

- 28×28，`radiusSm`，内部 16×16 图标区（默认属性 `glyph` 由调用方放入图形并居中）。
- 状态：默认透明底、图形 `textSecondary`；悬停底色 `bgSurfaceHover`、图形 `textPrimary`。
- `danger: true`（关闭按钮）：悬停底色 `danger`、图形 `textOnDanger`。
- 图形颜色经只读属性 `glyphColor` 提供，调用方图形绑定该属性即可随主题/状态变化（不依赖 `IconImage`）。
- 键盘焦点：`focusable`（默认 `true`）控制是否参与键盘焦点；可聚焦时 `activeFocusOnTab`，焦点时 2px `focusRing` 描边，Space/Return 触发 `clicked()`，点击后获取焦点；`focusable: false` 时不可 Tab 聚焦、点击不获取焦点且不绘制焦点描边。

### 5.4 `SegmentedControl.qml`

- 单选用分段控件；属性：`options: [{ text, value }]`、`currentValue`、`onActivated(value)`。
- 尺寸：高 32px；轨道 `bgSurfaceActive`、`radiusMd`、内边距 2px；选项 `radiusSm`、水平内边距 `space3`、文字 `fontBody`。
- 选中项：底色 `accent`、文字 `textOnAccent`、`fontWeightSemiBold`；悬停 `accentHover`、按下 `accentPressed`。
- 未选中项：文字 `textSecondary`；悬停底色 `bgSurfaceHover`。
- 键盘：获得焦点后左右方向键移动选中；焦点显示 `focusRing`。
- 状态切换为即时颜色变化，无补间动画；宽度不随文字动画变化。

### 5.5 `SettingRow.qml`

- 属性：`title`、`description`（可为空）、默认属性 `control`。
- 布局见 4.2；标签列垂直居中；`description` 为空时不占位。

### 5.6 `Dropdown.qml`

- 下拉选择控件（纯 `QtQuick` 自绘：按钮 + 打开时动态挂到 `Window.contentItem` 的浮层 `ListView`，不使用 `QtQuick.Controls` 的 `Popup` / `ComboBox`）；关闭时销毁浮层对象；属性：`options: [{ text, value }]`、`currentValue`，信号 `activated(value)`。
- 尺寸：高 32px、默认宽 160px（可覆盖）；按钮底色 `bgSurfaceActive`、`radiusMd`、1px `borderSubtle`，文字 `textPrimary`（`fontBody`），右侧自绘下箭头（`textSecondary`）。
- 展开列表：`bgSurface`、`radiusMd`、1px `borderSubtle`、内边距 `space1`；选项高 32px、`radiusSm`，选中项底色 `bgSurfaceActive` + `fontWeightSemiBold`，悬停 `bgSurfaceHover`。
- 交互：点击/空格/回车开合；展开后上下键移动、回车选择、Esc/点击外部关闭；焦点时 2px `focusRing`。

### 5.7 `ToggleSwitch.qml`

- 开关：属性 `checked`（不自行改写，由父级绑定）、信号 `toggled(checked)`。
- 尺寸 40×22，轨道 `radiusFull`：开= `accent`、关= `bgSurfaceActive`，1px `borderSubtle`；滑块 16px 圆形（关= `textSecondary`，开= `textOnAccent`），即时切换无动画。
- 点击/空格/回车触发 `toggled(!checked)`；焦点显示 `focusRing`。

### 5.8 `SidebarItem.qml`

- 左侧导航项：属性 `text`、`selected`，信号 `clicked()`。
- 高 36px、`radiusMd`、左右铺满导航栏；选中底色 `bgSurfaceActive` + 左侧 3px `accent` 指示条 + 文字 `textPrimary` `fontWeightSemiBold`；未选中文字 `textSecondary`，悬停底色 `bgSurfaceHover`。
- 点击/空格/回车触发 `clicked()`；焦点显示 `focusRing`。

### 5.9 `TextButton.qml`

- 文本按钮：属性 `text`、`primary`，信号 `clicked()`，复用 `Item.enabled`。
- 高 30px、`radiusMd`、水平内边距 `space3`、文字 `fontBody` `fontWeightMedium`。
- 主按钮（`primary: true`）：底色 `accent`（悬停 `accentHover`、按下 `accentPressed`）、文字 `textOnAccent`；次按钮：底色 `bgSurfaceActive`（悬停 `bgSurfaceHover`、按下 `borderStrong`）、1px `borderSubtle`、文字 `textPrimary`。
- 禁用：底色 `bgSurfaceActive`、文字 `textDisabled`；焦点显示 `focusRing`；点击/空格/回车触发。

### 5.10 `GeneralSettingsPage.qml` / `AppearanceSettingsPage.qml`

- 两个页面只放设置卡片与占位提示，不持有状态；所有值直接绑定 `AppSettings` / `MaterialBackend`。
- 常规页包含界面语言、开机启动与数据目录三行；数据目录行说明文案为 "Stores files dragged out of folders in its desktop subfolder."，选择通过 `WindowManager.chooseDataDirectory()`（C++ `QFileDialog` 原生目录选择器）完成，不在 QML 中引入 `QtQuick.Dialogs`。
- 背景图片选择通过 `WindowManager.chooseBackgroundImage()`（C++ `QFileDialog`，标题与过滤器走 `tr()` 翻译），不在 QML 中引入 `QtQuick.Dialogs`（避免多部署整套 dialogs/样式插件与额外内存）。

### 5.11 `EffectLayer.qml`

可选装饰特效层（纯 QML 图元，不用 `ShaderEffect`/`MultiEffect`/Canvas，不拦截鼠标）：

- 属性：`effect`（`none` / `aurora` / `starlight`）。当 `effect === "none"` 时 `Loader.active = false`，不实例化任何图元与动画对象（零成本）。
- 挂载：由 `BaseWindow.qml` 统一在内容之上、标题栏（`z: 5`）与缩放热区（`z: 10`）之下以 `z: 4` 放置 `EffectLayer { anchors.fill: parent; effect: AppSettings.effect }`，主窗口、设置窗口与插件市场弹窗自动继承；主窗口 `resizable: false` 无缩放热区，设置/市场窗口缩放热区与 `Dropdown` 浮层不受影响。
- 播放条件：`running` 仅在 `effect !== "none" && Window.window.visible && visibility 非 Minimized/Hidden && Window.window.active` 时为真；窗口隐藏、最小化或失焦（如主窗口被设置窗口覆盖变为非活动）后动画立即暂停并保留静态帧，不产生持续绘制；重新激活后继续。窗口被拖动时，`hostMoving`（由 `BaseWindow.windowMoving` 提供，覆盖 Windows 阻塞式系统移动循环）或 `x`/`y` 变化会将各动画的 `paused` 置为 `true`（暂停在当前进度）；x/y 变化另用单个 250 ms 单次 `Timer` 去抖，拖动期间不重绘，结束后从暂停处继续而非重头开始，避免拖动重绘叠加特效造成卡顿。
- `aurora`（极光）：3 条贯穿窗口高度的斜向软边渐变色带（透明→颜色→透明，宽度约 0.36–0.42 倍窗口宽、高度 2.2 倍窗口高，旋转 -18°/-8°/7°，避免出现硬边），以 `SequentialAnimation`（`InOutSine`）沿 X 轴缓慢往复漂移，颜色与时长取第 2.4 节令牌。
- `starlight`（星空）：28 个 3–5px 圆点，位置/尺寸/闪烁相位在组件创建时由 `Math.random()` 随机生成（每次启动或开启特效布局不同，运行期间保持稳定避免闪烁；窗口缩放时按比例重排），每个点以随机周期在 `effectStarOpacityMin` 与 `effectStarOpacityMax` 间 `InOutSine` 呼吸闪烁；5px 大星点带 4 向星芒——横竖两条渐变细线（透明 → `effectStar` → 透明，长为星径 3 倍即 15px、宽 1px，自身不透明度 0.85）叠在星点上，作为子项随宿主星点透明度同步呼吸，无需额外动画对象。另有偶发流星：单颗串行（不并现），每颗划过前随机决定大小与路径——大流星（约 50% 概率）尾迹 130–160px、高 2.5px、峰值不透明度取 `effectMeteorOpacity`、单次约 1.9–2.4 s；小流星尾迹 70–100px、高 2px、峰值不透明度 0.65 × `effectMeteorOpacity`、单次约 1.4–1.8 s；尾迹渐变（`effectMeteor` → 透明）、旋转 -16°~-30°、起点位置（右侧 0.55–1.1 倍宽、上部 6–28% 高）与间隔（6–15 s）均用 `Math.random()` 逐颗随机；用 `loops: 1` 的单次 `SequentialAnimation` + `onFinished` 重掷参数并重新开始（参数只在动画停止时改写，避免运行期改参引发动画重启循环与绑定循环；等待用 `PauseAnimation`，非定时器轮询），门控与 `root.animating` 联动（活动窗口播放、隐藏/最小化/失焦停止、拖动 `paused` 暂停在当前位置）。

### 5.12 `DesktopSurface.qml`

- 主窗口全窗桌面布局面板：外层 `Rectangle` 透明（`color: transparent`、`radius: 0`、`border.width: 0`），四边贴满窗口并裁剪超出内容；`GlassSurface` 背景图片/材质/颜色与 `EffectLayer` 特效透过空白区域可见；`GlassSurface.showBorder: false` 保证背景图片边缘不被 1px 外框遮挡。
- 内部 `canvas` 画布（四边内边距 `space2`）；每页无组件时在中央显示一行引导文案（`fontBody`、`textDisabled`）；有组件时隐藏引导（实例数按当前页 `DesktopLayout` 模型）。
- 多桌面页：`Repeater { model: DesktopLayout }` 只展示当前页组件；切页由 `DesktopLayout.setCurrentPage(page)` 暂存当前页、载入目标页并重置模型（旧页组件销毁、新页组件重建），各页状态独立保存在 `DesktopLayout`；页数始终为有插件页数 +1（末尾空页）。
- 空白区交互（双击隐藏 + 水平拖动切页 + 右键菜单）：位于 `canvas` 之下、覆盖整个面板的透明 `MouseArea`（`pageSwipeArea`，`acceptedButtons: Qt.LeftButton | Qt.RightButton`，不显示手形光标），仅在 `!pageAnimating` 时启用（不做多页限制，保证单页也能双击隐藏与右键菜单）；左键按下用本地 `leftPressed` 标记隔离（右键不进入拖动/切页状态），`onDoubleClicked` 仅左键调用 `WindowManager.hideMain()`；水平拖动切页另受 `swipeEnabled = DesktopLayout.pageCount > 1 && WindowManager.folderSettingsRow < 0` 约束：按下记录起点并清空 `raisedItem`；拖动时在 `abs(dx) > Theme.space2`（8px）且 `abs(dx) > abs(dy)` 后锁定水平拖动，随后将 `pageOffset` 设为 `clamp(dx, -root.width, root.width)` 实现画布跟手水平平移（垂直或轻微抖动不移动页面）；松手时若已锁定水平拖动、`abs(dx) > Theme.pageSwipeThreshold`（48px）且 `abs(dx) > abs(dy)`：`dx < 0` 目标步进 +1、`dx > 0` 目标步进 -1，调用 `completeSwipe(step)` 完成切页（目标页号由 C++ `DesktopLayout.setCurrentPage` 按页数取模实现双向循环：末页下一页回首页、首页上一页回末页）；未超过阈值（含拖动不足或水平位移不大于垂直位移）调用 `reboundPage()` 从当前 `pageOffset` 回弹到 0；鼠标取消（`onCanceled`）同样回弹并复位拖动状态。插件/容器/子项/文件夹列表自带的拖拽与点击 `MouseArea` 位于上层优先消费事件，因此只有空白区域双击会隐藏、拖动会切页；空白区域右键（`mouse.button === Qt.RightButton`，不触发切页/双击/拖动）在 `onClicked` 中经 `canvas.mapFromItem` 换算画布坐标调用 `DesktopLayout.showDesktopContextMenu(point.x, point.y, canvas.width, canvas.height)`，由 `AppController` 弹出宿主 C++ `QMenu`（刷新 / 新建 ▸（文件夹 + Windows ShellNew 系统新建类型，按类型名排序；macOS/Linux 仅文件夹）/ 设置），不新增 QML 菜单、`Timer` 或动画；容器 `bodyBlocker`/`headerDrag` 与 `DesktopResizeHandle` 消费右键防止穿透；圆点本身不参与动画。
- 切页/回弹平移动画：`DesktopSurface` 根属性 `pageOffset`（当前平移量）、`pageSlideStep`（±1）、`pageMotionPhase`（0 空闲 / 1 滑出 / 2 滑入 / 3 回弹）与 `pageAnimating`；`canvas` 通过 `Transform { Translate { x: root.pageOffset } }` 平移（不改 `anchors`/`width`/`height`/`Layout`，不触发重排）。单个 `NumberAnimation`（`target: root`、`property: "pageOffset"`、`duration: Theme.pageSlideHalfDuration`、`Easing.OutCubic`）按阶段复用：`completeSwipe(step)` 设 `pageAnimating=true`、`phase=1`，从当前 `pageOffset` 动画到 `-step * root.width`；若当前已拖到该目标位置（整屏拖出）则跳过滑出直接切页滑入；`onFinished` 在 `phase=1` 时调用 `DesktopLayout.setCurrentPage(currentPage + step)` 并将 `pageOffset` 置为 `step * root.width`、`phase=2`，再从反方向屏外动画到 0；`reboundPage()` 设 `pageAnimating=true`、`phase=3`，从当前 `pageOffset` 动画到 0；`phase` 2 或 3 结束及 `onFinished` 统一复位 `pageOffset=0`、`pageAnimating=false`、`phase=0`。释放后动画期间 `canvas.enabled: false`、切页 `MouseArea` 禁用，重复滑动与插件点击/拖动被忽略；拖动跟手阶段不运行动画（`pageOffset` 直接随指针更新）。无 `Timer`、无循环、非触发不运行，`root.width <= 0` 时 `completeSwipe` 直接切页、`reboundPage` 直接复位不作动画。
- 分页圆点：位于 `canvas` 之上（`z: 3`）、底部居中（`bottomMargin: Theme.space3`）的非交互 `Row` + `Repeater { model: DesktopLayout.pageCount }`；每个圆点 `width/height: Theme.space2`、`radius: Theme.radiusFull`、间距 `Theme.space1`，`index === DesktopLayout.currentPage` 时 `Theme.accent` 否则 `Theme.textDisabled`；始终显示（空桌面 1 页时显示 1 个圆点），自身无动画、无 `Timer`、不响应点击、不拦截插件鼠标事件，高亮在切页模型切换时即时更新。
- `Repeater { model: DesktopLayout }` 的 delegate 为 `Loader`，按模型角色 `isContainer` 选择 `DesktopContainer` 或 `DesktopItem`，传入 `surface: canvas`、`itemIndex: index` 以及模型角色 `pluginId` / `pluginName` / `posX` / `posY` / `itemWidth` / `itemHeight` / `resizable` / `collapsed` / `titleBarVisible` / `backgroundVisible` / `iconSource` / `widgetSource` / `folderEntries` / `folderDisplay` / `children`。
- 置顶：画布维护 `raisedItem`（当前拖动/缩放中的顶层组件或其所在容器）与 `raiseItem` / `releaseItem`；对应 `Loader` 的 `z` 绑定为 `canvas.raisedItem === itemLoader.item ? 2 : 0`，其余顶层 Loader 为 `0`，保证拖动对象及其容器内子项不被其它顶层项遮挡；松手/取消在模型变更前释放；切页时清空。
- 外部拖入：主窗口根层 `DropArea`（覆盖整个主窗口，非视觉图元）在 `onDropped` 中仅当 `drop.hasUrls` 时调用 `DesktopSurface.handleExternalDrop(drop.urls, dropArea, drop.x, drop.y)`；`DesktopSurface` 用 `canvas.mapFromItem` 把落点换算为画布坐标后调用 `DesktopLayout.dropUrls(urls, x, y, canvas.width, canvas.height)`，新项加入当前桌面页。C++ 对每个项目先按落点居中并尝试 8px 弹开，若结果仍与已有项不足 8px 间距则改用最近空网格位（步长 = 组件尺寸 + 8px），保证一次拖入多个项目时自动排布且互不重叠。QML 不判断文件类型、不读写文件、不添加视觉层与动画；不支持拖入的 URL 由 C++ 静默忽略。
- 文件夹列表条目拖出预览：`canvas` 维护 `entryDragActive` / `entryDragIcon` / `entryDragName` / `entryDragX` / `entryDragY` 及 `showEntryGhost` / `moveEntryGhost` / `hideEntryGhost`；拖拽期间在画布 `z: 20` 显示静态预览 `Rectangle`（`enabled: false` 不拦截指针，`color: Theme.bgSurface`、`radius: Theme.radiusMd`、1px `borderSelected`，内为 `space6` 图标 + `fontCaption` 名称单行省略，跟随光标偏移 `space2`），无动画/无 `Timer`；`DesktopItem` 将 `FolderWidget` 本地坐标映射到画布并调用上述函数，松手或组件销毁时隐藏；悬停在目标文件夹插件上时不新增额外高亮图元，直接按落点判定。
- 文件夹列表条目悬停提示：`canvas` 维护 `entryTooltipVisible` / `entryTooltipName` / `entryTooltipModifiedMs` / `entryTooltipSizeBytes` / `entryTooltipIsDir` / `entryTooltipPointerX` / `entryTooltipPointerY` 与 `showEntryHover` / `moveEntryHover` / `hideEntryHover`（`FolderWidget` 通过 `entryHoverStarted` / `entryHoverMoved` 传递条目内鼠标指针坐标）；单个单次 `Timer`（`repeat: false`、`interval: Theme.folderTooltipDelay`）仅悬停等待期间运行，到时在画布 `z: 30` 显示非交互提示：显示在鼠标指针右下方（`x = 指针 x + space2`、`y = 指针 y + space2`，随指针移动实时更新；右侧超出画布时夹取，底部空间不足时翻到指针上方并在画布内夹取）；离开/拖拽/滚动/折叠/切页/隐藏/销毁立即隐藏并 `stop()`；提示本身无动画。
- 不含轮询 Timer、滚动容器或布局动画；除上述鼠标拖动跟手平移、松手后的单次切页/回弹平移动画与 `FolderWidget` 悬停覆盖层淡入淡出外无其它动画；空态切换/组件增删/圆点更新即时完成；切页与回弹动画仅作用于 `pageOffset`（不改变几何布局）。

### 5.13 `PluginTitleBar.qml`、`DesktopItem.qml` 与 `PluginPlaceholder.qml`、`DesktopResizeHandle.qml`、`DesktopContainer.qml`

- `PluginTitleBar.qml`：显示标题栏的插件（`DesktopItem` 顶层/容器子项、`DesktopContainer`）共用的 24px 小标题栏。属性 `title`、`collapsed`，信号 `settingsClicked()`、`deleteClicked()` 与 `collapseClicked()`；标题 `Text` 水平居中于标题栏（宽度扣除两侧按钮占用后省略）、`fontCaption`、`fontWeightMedium`、`textSecondary`；右侧 `Row` 放置两个 16×16 紧凑 `IconButton`（间距 `space1`，距右边 `space1`，均设置 `focusable: false` 不参与键盘焦点、无焦点描边）：设置按钮（点击弹出设置菜单）与折叠按钮（QML 图元绘制上下箭头，展开时朝上、折叠时朝下，颜色绑定 `IconButton.glyphColor`）。设置菜单为纯 QtQuick 自绘浮层，打开时动态挂到 `Window.contentItem` 顶层（不使用 `QtQuick.Controls`），在设置按钮下方右对齐并夹取在窗口内；面板 `bgSurface`、`radiusMd`、1px `borderSubtle`、内边距 `space1`，两行高 `space6`、圆角 `radiusSm` 的菜单项：`Settings`（"设置 / Settings"，点击关闭并发射 `settingsClicked()`，颜色 `textPrimary`）与 `Delete`（"删除 / Delete"，点击关闭并发射 `deleteClicked()`，文字 `danger`，悬停时 `danger` 底色 + `textOnDanger` 文字）；点击菜单外部或按 Esc 关闭，标题栏隐藏/销毁时同步销毁浮层；文件夹宿主响应 `settingsClicked()` 打开文件夹设置对话框，时钟宿主响应 `settingsClicked()` 打开时钟设置对话框，其它插件仅占位无动作。标题栏自身不处理拖动，由宿主在空白区域下方保留原有拖动层；按钮 `MouseArea` 位于上层优先消费点击。
- 标题栏显隐：由模型角色 `titleBarVisible`（C++ 按插件元数据/模板清单 `titleBarVisible` 规则与当前宽高判定）控制；`DesktopItem` 用按需 `Loader` 仅在为真时创建 `PluginTitleBar`，内容加载器 `anchors.topMargin` 相应为 `Theme.pluginHeader` 或 `0`，为假时插件本体占满整个组件。文件插件不显示标题栏；文件夹默认 96×96 图标态不显示，拉大进入列表态时显示；天气/时钟/容器始终显示。不显示标题栏的插件不可折叠，不创建标题栏与折叠按钮。
- 可拖拽/可缩放占位组件（顶层普通组件与容器子项共用）：属性 `itemIndex`、`containerRow`（-1 表示顶层）、`childIndex`、`pluginId`、`pluginName`、`itemX`、`itemY`、`itemWidth`、`itemHeight`、`resizable`、`collapsed`、`titleBarVisible`、`backgroundVisible`、`iconSource`、`widgetSource`、`folderEntries`、`folderDisplay`、`surface`（画布 `Item`）；`x: itemX`、`y: itemY`、`width: itemWidth`、`height: itemHeight`（折叠时模型下发的高度即 24px 标题栏高度）。根节点普通属性用于解决 Repeater delegate 上下文问题，显式绑定模型角色。`backgroundVisible` 为假时不绘制通用卡片底色（文件夹插件例外：由 `DesktopItem` 按 `pluginId === "folder"` 绘制半透明底色 `bgFolderSurface`）；无背景插件在紧凑态（不显示标题栏）静止无边框，仅在按下/拖动/缩放中显示 1px `borderSelected` 边框；文件夹列表态（无背景且显示标题栏）静止显示与容器一致的 1px `borderStrong` 边框。标题栏"设置"菜单项：`pluginId === "folder"` 时调用 `WindowManager.openFolderSettings(row, childIndex)`（顶层 `row = itemIndex`、`childIndex = -1`；容器子项 `row = containerRow`、`childIndex = childIndex`），其它插件无动作；标题栏"删除"菜单项调用 `removeItem(itemIndex)`（顶层）或 `removeChild(containerRow, childIndex)`（容器子项）。
- 标题栏与折叠：`PluginTitleBar` 固定在组件顶部（`height: Theme.pluginHeader`，位于拖拽/缩放手柄之上），标题为 `pluginName`；点击折叠按钮调用 `DesktopLayout.setCollapsed(itemIndex, !collapsed)`（容器子项调用 `setChildCollapsed(containerRow, childIndex, !collapsed)`），由 C++ 更新模型并写盘；点击设置菜单"删除"调用 `DesktopLayout.removeItem(itemIndex)`（容器子项调用 `removeChild(containerRow, childIndex)`），由 C++ 移除并写盘；折叠时内容加载器隐藏、缩放手柄 `Loader` 不激活（不显示、不响应缩放），组件仍可整体拖动；展开后原尺寸与内容恢复。
- 内容加载：`Loader`（左右贴边、顶部 `anchors.topMargin: titleBarVisible ? Theme.pluginHeader : 0`、底部贴边、`visible: !titleBarVisible || !collapsed`、`source: widgetSource`，模板插件为实例入口脚本的本地文件 URL，内置 `file`/`folder` 为 qrc URL `qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml` / `FolderWidget.qml`）加载插件 QML，`onLoaded` 将加载项的 `width`/`height` 绑定到 Loader 尺寸、把 `pluginName` 绑定到 `root.pluginName`、把 `titleBarVisible` 绑定到 `root.titleBarVisible`、把 `iconSource` 绑定到 `root.iconSource`，并在加载项存在 `entries` 属性时将其绑定到 `root.folderEntries`（同时加载项存在 `displayMode` 属性时绑定到 `root.folderDisplay`）；若加载项存在 `hostVisible` 属性则将其绑定到 `DesktopItem.hostContentVisible`（`root.visible && widgetLoader.visible && 宿主窗口存在且 visible、visibility 非 Minimized/Hidden`，覆盖窗口隐藏、最小化、顶层折叠与容器折叠），供时钟等持续更新插件判断内容是否实际可见；若加载项存在 `clockStyle` / `clockTimeZones` / `clockTimeZoneNames` 属性则分别绑定 `AppSettings.clockStyle` / `AppSettings.clockTimeZones` / `AppSettings.clockTimeZoneNames`（全局时钟样式、所选时区列表与自定义名称映射，设置变更即时刷新所有时钟实例）；宿主不硬编码插件视觉，`PluginPlaceholder.qml` 提供占位卡片内的图元/系统图标与名称布局（供插件 QML `import TeakDesk` 复用，并声明 `pluginName`/`titleBarVisible`/`iconSource` 属性）：`iconSource` 非空时以 `Theme.fileIconSize`（64px）显示系统图标（图标与名称间距 `space1`）并用真实名称省略换行（最多两行），为空时显示 `space6` 占位图元与插件名。内容组整体垂直居中，模型下发的有效高度已包含 C++ 计算的名称换行额外行高（与 QML 字号/字重/宽度内边距及最多两行规则一致），因此名称换行时组件向下增高、图标顶部位置不变（不被文字向上顶），持久化尺寸不含该额外高度。内置文件插件 `src/ui/components/FileWidget.qml` 仅复用 `PluginPlaceholder`；内置文件夹插件 `src/ui/components/FolderWidget.qml` 紧凑态复用 `PluginPlaceholder`，列表态（`titleBarVisible: true`）按显示方式属性 `displayMode`（`"grid"` 默认网格 / `"list"` 列表）显示纯 QML 图元绘制的真实文件与子文件夹条目（属性 `entries`：`[{ name, iconSource, path, isDir, modifiedMs, sizeBytes }]`）：网格模式条目为固定纵向卡片 72×84（宽 `Theme.space6 * 2 + Theme.space2`、高 `Theme.space6 * 2 + Theme.space3 + Theme.space2`）、`Flow` 间距 `Theme.space2`，`Theme.space6 + Theme.space1`（36px）系统图标 + 最多两行 `fontCaption` 名称（`wrapMode: Text.Wrap`、`maximumLineCount: 2`、超出省略）；列表模式每个条目占满整行宽、行高 `Theme.space6 + Theme.space1`（36）、行间距 `Theme.space1`，左侧 `space5` 24px 系统图标 + `space2` 间距 + `fontBody` 单行省略左对齐文本（复用同一 `Flow` 与条目 delegate，仅按 `displayMode` 切换尺寸/图标位置/文字样式/间距）；两种模式条目均无静止底色/边框，选中时显示 `bgSurfaceActive` 底色 + 1px `borderSelected` 描边，尺寸由 `Theme` 令牌推导，使用 `Theme` 令牌、无动画/定时器/网络与文件内容读取；`entries` 为空时居中显示本地化空提示"没有匹配的项目"），外层由 `DesktopItem` 绘制半透明底色 `bgFolderSurface` 与容器式 `borderStrong` 边框；列表态使用 `Flickable`（`interactive: false` 避免与宿主拖动冲突）+ `Flow`（网格自动换行；列表模式条目等宽占满行自动单列排列）+ 共享 `ScrollBar`，内容超出时可通过鼠标滚轮或拖动滚动条滚动（`FolderWidget` 暴露 `scrollBy(delta)` 供宿主 `DesktopItem.dragArea.onWheel` 与条目 `MouseArea` / `acceptedButtons: Qt.NoButton` 滚轮热区转发；列表内容上覆盖 `acceptedButtons: Qt.NoButton` 的 `MouseArea` 滚轮热区，不抢按下/拖动，鼠标位于条目上时也能滚动且只滚动一次），不引入动画；文件条目带 `entryMouse`（仅文件可拖出，超过 `Theme.space2` 启动并发出 `entryDragStarted` / `entryDragMoved` / `entryDragEnded`，松手落在自身范围内时 `canceled=true`；子文件夹条目不可拖），拖拽预览由 `DesktopSurface` 静态图元显示；列表内容由 C++ 按绑定目录集合、扩展名过滤、递归标志与排序方式（按文件名忽略大小写升序 a-z / 按修改日期降序近到远，排序后最多 100 项）全局排序生成，显示方式切换仅更新 `displayMode`（命中条目缓存不重读目录），并在文件成功移入文件夹或列表文件成功拖出后清空缓存即时刷新。
- 时钟模板插件（`plugin-templates/clock/ClockWidget.qml`）：自绘 `Item` 根组件，声明 `pluginName`/`titleBarVisible`/`iconSource`/`hostVisible`/`clockStyle`（`"digital"` 默认 / `"analog"`）/`clockTimeZones`（UTC/UTC 偏移规范 ID 数组，如 `["UTC+08:00","UTC"]`，默认 `[""]` 表示系统当前本地固定偏移时区）/`clockTimeZoneNames`（时区自定义名称映射，默认 `{}`）；内容区按 `clockStyle` 经 `Loader` 切换数字或表盘组件，所有颜色/字号/间距/表盘与翻页尺寸均取 `Theme` 令牌，无 `Timer`/网络；仅数字翻页在数字值变化时播放单次短时翻页动画（见 5.13 与第 6 节），整体无额外背景/边框（沿用宿主卡片）。
- 随卡片尺寸缩放：根组件按内容区宽高与 `Theme.clockBaseWidth` / `Theme.clockBaseHeight`（单时区翻页时钟实际内容基准 170×88）的较小比例计算 `contentScale`（宽高任一为 0 时取 1，夹取 `Theme.clockMinScale` ~ `Theme.clockMaxScale`），数字样式的翻页卡尺寸/字号/间距/冒号与表盘样式的刻度/指针/中心点/标签字号均由该系数从对应 `Theme` 令牌派生（新增 `scaledSpace2 = space2 * contentScale`、`scaledLineSpacing = max(1, round(space1 * contentScale / 2))` 与标签缩放 `labelScale = min(contentScale, Theme.clockLabelMaxScale)`（文字与表盘标签基准块宽达到上限后不再随卡片继续放大，避免日期行过宽挤压表盘；数字样式标签取 `min(clockScale, Theme.clockLabelMaxScale)`，保持小卡片下随单元格正常缩小）与表盘标签最小块宽 `analogCellWidth = Theme.clockAnalogCellWidth * labelScale`（保证表盘下方名称与日期/星期有足够标签宽度，多时区按该基准宽紧凑排列并整体居中，不随高度放大而把多时区挤成单列）；数字与表盘样式均保留左右外间距 `scaledSpace2`，多时区数字样式按内容区缩放后的理想单元格宽决定列数，表盘实际边长按单元格可用宽高动态放大填充，见下方各样式；字号取整且不小于 1）；缩放只响应插件尺寸变化并重算绑定，无动画/Timer，内容超出仍由各自 `Flickable` 滚动兜底。
- 数据：`currentTime` 绑定 `deskSDK.sys.currentDateTime`；`zoneEntries` 为依赖 `currentTime` 的数组，对每个所选时区调用 `deskSDK.sys.timeZoneNow(id)` 收集有效结果（全部无效时回退 `timeZoneNow("")`），每项包含 `timeZoneId`/`year`/`month`/`day`/`hour`/`minute`/`second`/`weekday`/`offsetSeconds`/`isSystem`；`zoneDisplayName(entry)` 优先取 `clockTimeZoneNames[entry.timeZoneId]` 去空白后的非空名称，否则回退 `entry.timeZoneId`；QML 仅补零与渲染星期（`qsTr()` 中文星期日~星期六 / 英文 Sunday~Saturday）。`shouldTick = hostVisible && 宿主窗口可见且非最小化/隐藏`，在 `onShouldTickChanged`、`Component.onCompleted` 调 `watchTime()` 订阅、在变为不可见与 `Component.onDestruction` 调 `unwatchTime(id)` 退订，多个实例各自独立订阅。
- 数字样式（`clockStyle === "digital"`）：翻页时钟，无 `Timer`、不循环，仅数字值变化时播放单次短时翻页动画（初始加载、样式切换、尺寸变化不播放）。内联 `FlipHalf` 为可复用半卡 `Rectangle`（底色 `clockFlipCardTop` / `clockFlipCardBottom`，`topLeftRadius`/`topRightRadius`/`bottomLeftRadius`/`bottomRightRadius` 取按缩放派生的圆角（基准 `Theme.radiusSm`），`clip: true`；同一个完整数字 `Text`（`fontDisplay` 基准 32px 缩放、`fontWeightSemiBold`、颜色可传 `clockFlipDigit` 或 `clockFlipAccent`，高度等于整卡高并垂直居中）放入半区，下半区 `Text` 上移半卡高度形成被中缝切开的造型）；`FlipDigit` 复用 4 个 `FlipHalf`：静态上层显示目标数字上半、静态下层保留旧数字下半，另有两个 `z` 更高的翻页薄片（上层薄片显示旧数字上半，绕中缝以 `Rotation` x 轴由 0° 转到 -90°；随后下层薄片显示新数字下半，由 90° 转到 0°），单程时长 `Theme.clockFlipHalfDuration`（100 ms，缓动 `InQuad` / `OutQuad`），动画结束将旧值更新为目标值并隐藏薄片；外层保留 1px `clockFlipCardBorder` 圆角描边与 1px `clockFlipCardSeam` 中缝（覆盖在薄片之上）；`onValueChanged` 仅在 `ready` 后值确实变化时调用 `SequentialAnimation.restart()`，动画只改 `Rotation.angle`（不涉及 `width`/`height`/`Layout`），无 `Timer`、不循环；上层薄片翻转期间露出静态上层新数字，下层薄片翻转期间覆盖静态下层旧数字。内联 `FlipClock` 顶部 `Row` 左侧为 `HH:mm` 四张大翻页卡（两两成组，组内间距 `space1 / 2` 缩放，卡尺寸 `clockFlipBigWidth` / `clockFlipBigHeight` × 缩放），两组之间为 accent 冒号（宽 `space1 * 2` 缩放，上下两个 `space1` 缩放圆点，`radiusFull`、`clockFlipAccent`），右侧为 `ss` 两张小翻页卡（组内同间距，卡尺寸 `clockFlipSecondsWidth` / `clockFlipSecondsHeight` × 缩放，数字 `clockFlipAccent`，底部对齐大卡，与大卡组间距 `space1` 缩放）；`FlipClock` 整体列宽取单元格文本宽（下方 `ZoneCaption` 撑满该宽度），时间行居于该列宽水平中线，保证翻页数字在卡片内居中而非贴左；时间行下方复用内联 `ZoneCaption` 依次居中显示名称（`zoneDisplayName(entry)`，`fontBody` 缩放、`fontWeightMedium`、`textPrimary`）与日期/星期（`yyyy-MM-dd · 本地化星期`，`fontCaption` 缩放、`textSecondary`），宽度取单元格宽、单行省略，行间距 `space1 / 2` 缩放。数字样式统一使用 `Flickable`（`interactive: false`、`clip: true`、`StopAtBounds`，内容短于视口时垂直居中，内容超出可经 `scrollBy(delta)` 滚轮滚动）内 `Grid` 水平居中：可用宽度 `gridWidth = max(0, flick.width - 2 * scaledSpace2)`（保留左右外间距，避免时钟贴边），间距 `gridGap = scaledSpace2`，列数 `gridColumns = max(1, min(zoneEntries.length, floor((gridWidth + gridGap) / (flipBaseWidth * contentScale + gridGap))))`（按内容区缩放后的理想单元格宽换行，避免大卡片上多时区被压成很小的翻页钟），单元格宽 `cellWidth = gridColumns > 1 ? (gridWidth - (gridColumns - 1) * gridGap) / gridColumns : gridWidth`，单元格缩放 `cellScale = gridWidth > 0 ? clamp(min(contentScale, cellWidth / flipBaseWidth), Theme.clockMinScale, contentScale) : contentScale`；`flipBaseWidth = 4 * clockFlipBigWidth + 2 * clockFlipSecondsWidth + 3 * (space1 / 2) + 3 * space1 + 2 * space1`（基准 170px，含大/小卡组内间距与冒号/组间距）；单时区时 `gridColumns = 1` 占满 `gridWidth` 并水平居中（左右各保留 `scaledSpace2` 外间距）；`Repeater` 使用固定数量模型（`model: zoneEntries.length`，delegate 按 `index` 绑定，避免每秒重建），每个时区一个 `FlipClock`（名称与日期显示在各自时钟下方），单元格高度取 `FlipClock.implicitHeight`。
- 表盘样式（`clockStyle === "analog"`）：`Flickable`（同上）内 `Grid` 水平居中：可用宽度 `gridWidth = max(0, flick.width - 2 * scaledSpace2)`（与数字样式一致，保留左右外间距），列数 `max(1, min(zoneEntries.length, floor((gridWidth + scaledSpace2) / (analogCellWidth + scaledSpace2))))`（`analogCellWidth = Theme.clockAnalogCellWidth * labelScale`，按宽度与标签缩放上限计算，保证多时区不会因卡片拉高而退化为单列），垂直居中；每个时区一个块（单时区时块宽取 `max(analogCellWidth, gridWidth)` 铺满可用网格宽；多时区时块宽取 `max(analogCellWidth, dialSize)`，表盘较小时按基准宽紧凑排列、表盘随内容区高度放大时块跟随表盘增大且网格整体水平居中、块间距为 `scaledSpace2`，不按列均分拉宽；表盘在块内水平居中，名称与日期/星期始终在表盘下方垂直排列，不因宽卡片改为左右并排）：实际表盘边长按可用宽高动态放大，`dialSize = max(0, min(maxCellWidth, 内容区高 - dialVerticalInset * 2 - scaledSpace1 - dialLabels.implicitHeight, Theme.clockDial * Theme.clockMaxScale))`（`maxCellWidth = (gridWidth - (列数 - 1) * scaledSpace2) / 列数` 防止表盘横向越界；`dialVerticalInset = scaledSpace1 / 2` 为上下内边距，`scaledSpace1` 为表盘到标签间距；块高 = `dialSize + scaledSpace1 + dialLabels.implicitHeight`，内容短于视口时垂直居中）；下方标签复用内联 `ZoneCaption`（顺序与数字样式一致：名称 `zoneDisplayName(entry)`，`fontBody` 缩放/`fontWeightMedium`/`textPrimary`，日期/星期 `yyyy-MM-dd · 本地化星期`，`fontCaption` 缩放/`textSecondary`，均单行省略、水平居中，行间距 `scaledLineSpacing`，缩放取 `labelScale` 上限避免文字过大）：圆形表盘 `Rectangle`（`radius: Theme.radiusFull`、底色 `bgSurface`、1px `borderStrong`）内 12 个刻度（`Repeater`，整点宽/高 `space1` 缩放、`textSecondary`，其余宽/高 `space1 / 2` 缩放、`textDisabled`，距边 `space1` 缩放）与三根指针（整尺寸 `Item` 以 `Rotation` 绑定角度：时针 `(hour % 12) * 30 + minute * 0.5 + second / 120`、分针 `minute * 6 + second * 0.1`、秒针 `second * 6`；时针/分针宽 `space1` 缩放/`textPrimary`，长度分别为 `dialSize * 0.22 / 0.30`；秒针宽 `max(1, space1 缩放 / 4)`/`accent`，长度 `dialSize * 0.36`）及中心圆点（`accent`、`space2` 缩放），网格间距 `space2` 缩放；表盘静态图元 + 属性绑定，无 `Canvas`/动画。
- 滚动：根组件暴露 `scrollBy(delta)` 转发给当前样式 `Flickable` 并夹取 `contentY`，由宿主 `DesktopItem.dragArea.onWheel` 调用；内容高度变化/尺寸变化时同步夹取 `contentY`。
- 拖拽：`dragArea` 位于组件左上角，宽度占满组件，高度在显示标题栏时为 `Theme.pluginHeader`（仅标题栏空白区可拖动，内容区不触发拖动），不显示标题栏的文件插件与紧凑态文件夹时为整卡高度 `parent.height`；不设置手形光标（悬停/拖动均保持系统默认箭头，插件可点击但不一定用于拖拽）；按下记录鼠标在组件内的偏移并调用 `DesktopLayout.beginItemDrag(index)` 记录拖动前左上角；顶层移动时映射到 `surface` 坐标，减去按下偏移得到原始左上角 → `DesktopLayout.snapPosition(index, rawX, rawY, surface.width, surface.height)`（C++ 磁吸 + 边界夹取，高度使用有效高度）→ `DesktopLayout.moveItem(index, snapped.x, snapped.y, false)`；松手调用 `DesktopLayout.finishItemDrop(index, surface.width, surface.height)` 处理重叠（先判断文件插件是否落到已绑定主目录且深度重叠 >24px 的文件夹：命中则按同名自动重命名规则移入真实文件并移除文件插件，不创建容器、失败恢复拖动前位置；否则按深度 >8px 且 ≤24px 的水平/垂直穿越：被拖项占据对方原左上角位置，非拖动项紧邻排在被拖项来向一侧 8px 并对齐左/上边，容器可参与；其余轻微重叠弹开，严重重叠建容器/吸收）并落盘，取消调用 `commitItemPosition`。拖动、缩放中组件边框为 `borderSelected`；顶层普通组件 `raiseTarget` 为自身，容器子项 `raiseTarget` 为所在 `DesktopContainer`，状态变为 active 时通过 `surface.raiseItem(...)` 提升对应顶层 Loader 至 `z: 2`，结束/取消时在调用模型前 `surface.releaseItem(...)` 恢复 `z: 0`。子项拖动时本地 `liveX/liveY` 跟随指针（父坐标），松手调用 `DesktopLayout.finishChildDrag(containerRow, childIndex, absX, absY, surface.width, surface.height)`：文件子项落点深度重叠 >24px 的已绑定文件夹时由 C++ 先按同名自动重命名规则将真实文件移入文件夹主目录并移除该子项（容器不足两个子项时归一化，失败保持原槽位，不参与重排/建容器）；否则中心在容器内则按最近槽位重排子项顺序并回到自动布局（顺序变化才落盘）；中心拖出容器则脱离为顶层组件并参与防重叠，若容器因此只剩一个子项则删除容器并把剩余子项恢复为顶层并移到容器原左上角位置（为空则直接移除）。`FolderWidget` 列表态的文件条目拖动由 `entryMouse` 单独处理（左键按下先按选择规则更新选中；`acceptedButtons: Qt.LeftButton | Qt.RightButton` 并用独立左键按下标记保证右键不启动拖动，移动超过 `Theme.space2` 8px 且 `isDir=false && path !== ""` 时经 `entryDragStarted` / `entryDragMoved` / `entryDragEnded` 通知 `DesktopItem`，由宿主映射画布坐标、显示静态预览并在文件夹范围外松手调用 `DesktopLayout.dropFolderEntry`：落点在另一个已绑定主目录文件夹插件矩形内则移动文件到该主目录并刷新列表，否则移动到 `<数据目录>/desktop` 并创建顶层 `file` 插件；子文件夹条目与拖回自身范围不触发移动）。
- 文件夹列表条目选择与双击打开：`FolderWidget` 维护本地临时 `selectedPaths`（条目路径数组）与 `selectionAnchorPath`（不写 `desktop.json`，随 `entries` 变化剔除已失效路径，组件重建重置）；文件与子文件夹条目均通过 `entryMouse` 在左键按下时按 `mouse.modifiers` 更新选择：无修饰单击仅选中当前条目并设为锚点，Ctrl+单击切换当前条目选中状态并更新锚点，Shift+单击从锚点到当前项按当前列表顺序连续选中区间内全部条目并替换现有选择（Ctrl+Shift 在原选择上叠加），点击列表空白区的背景 `MouseArea` 清除选择；选中条目的 `entryItem` 内显示 `Theme.bgSurfaceActive` 底色与 1px `Theme.borderSelected` 描边（`Theme.radiusSm`，无动画），未选中保持无底色无边框；双击条目时 `onDoubleClicked` 仅对 `path !== ""` 的条目发出 `entryOpenRequested(path)`（不启动拖出、不切页），`DesktopItem` 连接后调用 `DesktopLayout.openFolderEntry(row, childIndex, path)`，C++ 重新校验目标文件夹、条目仍在当前列表且 `QFileInfo` 存在（文件或子文件夹）后发 `folderEntryOpenRequested(path)`，`AppController` 用 `QDesktopServices::openUrl(QUrl::fromLocalFile(path))` 调起系统默认程序打开（文件→默认应用、子文件夹→系统文件管理器），校验失败静默不动作；拖出仍仅允许 `isDir=false` 的文件条目，子文件夹不可拖出；选择与打开本身无动画、无 `Timer`。右键条目时：未选中条目在右键按下先改为单选并更新锚点，已选中条目保持当前选中集合；右键释放经 `entryContextMenuRequested(selectedPaths)` 交给宿主弹出作用于整个选中集合的系统菜单（`QtQuick.Controls` 禁止用于此处，菜单由平台层弹出），列表空白/标题栏/紧凑态/文件插件整卡右键经 `backgroundContextMenuRequested()` 或 `DesktopLayout.showPluginContextMenu` 作用于插件绑定路径；右键不触发双击打开、拖动或切页。
- 文件夹列表条目悬停与延迟提示（网格与列表显示模式通用）：`entryMouse` 开启 `hoverEnabled`；未选中条目在 `containsMouse && !dragging` 时显示悬停覆盖层（`Theme.bgSurfaceHover` 底色 + 1px `Theme.borderSubtle` 描边，`Theme.radiusSm`），覆盖层 `opacity` 在进入/离开时以 `Behavior`/`NumberAnimation` 做单次 `Theme.folderEntryHoverDuration`（120 ms）`Easing.OutCubic` 淡入淡出（仅 `FolderWidget.qml` 白名单例外；选中态保持 `bgSurfaceActive` + `borderSelected` 静态优先，不做位移/缩放/布局动画、不循环、不使用 `Timer`）；条目悬停进入/离开时由 `FolderWidget` 发 `entryHoverStarted(...)` / `entryHoverEnded()`，`DesktopItem` 将条目锚点映射到画布并调用 `DesktopSurface.showEntryHover` / `hideEntryHover`。`DesktopSurface` 使用**单个**单次 `Timer`（`repeat: false`、`interval: Theme.folderTooltipDelay`=500 ms、仅悬停等待期间运行）到时在画布 `z: 30` 显示非交互提示（`enabled: false` 不拦截指针，`bgSurface`、`radiusMd`、1px `borderStrong`，内边距 `space3`/`space2`，列间距 `space1`）：文件名（`fontBody`、`fontWeightMedium`、`textPrimary`、单行省略，最大内容宽 `Theme.folderTooltipMaxWidth`）、修改时间 `qsTr("Modified: %1")`（`yyyy-MM-dd HH:mm` 本地时区）与大小 `qsTr("Size: %1")`（文件自动 B/KB/MB/GB，子文件夹显示 `—`），均 `fontCaption`、`textSecondary`；提示显示在鼠标指针右下方（偏移 `space2`，随指针在条目内移动实时更新），右侧超出画布时夹取、底部空间不足时翻到指针上方并在画布内夹取；鼠标离开条目、开始拖拽、列表滚动、文件夹折叠、切页、窗口隐藏或组件销毁时立即隐藏提示并 `stop()` 该单次计时器。
- 缩放：只有 `resizable` 为真且当前可显示时（未折叠或插件不显示标题栏）才通过 `Loader` 实例化 8 个 `DesktopResizeHandle`（固定尺寸插件不创建热区对象），位于拖拽层之上：四边 `Theme.resizeEdge`（6px）、四角 `Theme.resizeCorner`（12×12），分别使用对应缩放光标；按下时 `DesktopItem` 记录起始矩形与 surface 坐标按下点，顶层移动调用 `DesktopLayout.resizeItem(...)`，子项调用 `DesktopLayout.resizeChild(containerRow, childIndex, ...)`，松手/取消落盘。固定尺寸插件不显示热区、不响应缩放；折叠中的插件不显示热区且 C++ 拒绝缩放；所有尺寸约束在 C++ `DesktopResize` 与容器/视口约束；`DesktopResizeHandle` 接受左右键并用 `leftPressed` 隔离左键缩放，右键仅消费避免穿透到主窗口空白区右键菜单。
- `DesktopContainer.qml`：顶层容器卡片，属性 `itemIndex`、`pluginName`、`itemX/Y/Width/Height`、`collapsed`、`widgetSource`、`childItems`、`surface`；顶部为 `PluginTitleBar`（标题为容器插件名，折叠按钮调用 `DesktopLayout.setCollapsed(itemIndex, !collapsed)`，删除菜单项调用 `DesktopLayout.removeItem(itemIndex)` 连同子项整体移除），其下方保留 `headerDrag`（高 24px，`z` 低于标题栏）作为拖动条：标题栏空白区域点击穿透到 `headerDrag`，按钮优先消费点击；拖动开始调用 `DesktopLayout.beginItemDrag(root.itemIndex)`，沿用与普通组件相同的 `snapPosition`/`moveItem`/`finishItemDrop` 链路，头部按下时通过 `surface.raiseItem(root)` 使容器整体置顶，松手/取消在模型变更前 `surface.releaseItem(root)`；折叠时隐藏 `Repeater` 子项与空占位，仅保留标题栏；内部 `ListModel` 从 `childItems` 同步子项（数量不变时用 `set` 原地更新，含 `pluginId`、`pluginName`、`iconSource`、`backgroundVisible`、`titleBarVisible`、`collapsed` 等基础角色，避免子项缩放/重排时重建 delegate）；文件夹条目 `folderEntries` 为嵌套对象数组，不写入 `ListModel` 角色（会被转换丢失为 `undefined`），改由 `DesktopContainer` 的并行 JS 数组 `childFolderEntries` 保存并在每次 `syncChildren()` 整体赋值，`Repeater` 子项 `DesktopItem` 按 `index` 绑定 `folderEntries: root.childFolderEntries[index]`（子项 `folderDisplay` 作为普通字符串角色写入 `ListModel` 并绑定 `folderDisplay: model.folderDisplay`），确保容器内文件夹设置变更后条目与显示方式刷新；`Repeater` 生成子项 `DesktopItem`（`containerRow: root.itemIndex`、`pluginId: model.pluginId`、`raiseTarget: root`，`collapsed: model.collapsed`，子项拖动/缩放时容器一并置顶，文件夹子项标题栏"设置"打开对应容器子项设置）；子项少于两个的容器在 C++ 模型中即被删除，空占位 `Loader` 仅作防御性兜底；无缩放手柄；`bodyBlocker` 与 `headerDrag` 接受左右键并用 `leftPressed` 隔离左键拖动/置顶，右键只消费不穿透到主窗口空白区右键菜单。
- 不包含动画、`Timer`、吸附辅助线；拖动/缩放性能仅更新当前组件模型坐标/尺寸。`DesktopResizeHandle.qml` 只做热区与坐标映射，通过 `ownerItem` 调用 `DesktopItem` 的 `beginResize`/`updateResize`/`endResize`，不直接访问模型；其 `MouseArea` 接受左右键，右键仅消费不触发缩放。

### 5.14 `TextInputField.qml`

- 单行文本输入组件（纯 `QtQuick` `TextInput`，不使用 `QtQuick.Controls`）：属性 `text`（可读写别名，绑定 `TextInput.text`）、`placeholder`，信号 `accepted()`、`textEdited(string text)`（用户编辑时发出，程序设置 `text` 不触发，供草稿名称输入、搜索过滤及文件夹过滤输入等场景使用）。
- 尺寸：默认宽 180px（可由调用方通过 Layout/width 覆盖）、高 32px；底色 `bgSurfaceActive`、`radiusMd`、1px `borderSubtle`；焦点时 2px `focusRing` 描边。
- 文字：左右内边距 `space3`、垂直居中、`fontBody`、`fontFamily`、`textPrimary`；空文本时显示占位文字（`textDisabled`）；选区 `accent` / `textOnAccent`；`selectByMouse` 与 Tab 聚焦；回车发出 `accepted()`，支持文本裁剪不溢出。

### 5.15 `Checkbox.qml`

- 自绘复选框（纯 `QtQuick`，不使用 `QtQuick.Controls`）：属性 `checked`（默认 `false`）、`text`，信号 `toggled(bool checked)`；点击或 Space/Return 切换并发射 `toggled`。
- 规格：方框尺寸 `Theme.space4 + Theme.space1`（20px）、`radiusSm`；未选中 `bgSurfaceActive` + `borderSubtle`，选中 `accent` + `textOnAccent` 对勾图元（纯 `Rectangle` 绘制）；文本 `fontBody`、`textPrimary`，与方框间距 `space2`；支持 Tab 聚焦，焦点时 2px `focusRing` 描边；无动画。

### 5.16 `ScrollBar.qml`

- 共享竖向滚动条组件（纯 `QtQuick`，不使用 `QtQuick.Controls`）：属性 `flickable`（关联的 `Flickable`）；内容未超出（`contentHeight <= height`）时不可见。
- 规格：轨道宽 `Theme.space1`（居中于 `Theme.space2` 宽的交互区）、`radiusFull`、`borderSubtle`；滑块宽 `Theme.space1`、最小高度 `Theme.space4`、最大为轨道高、`borderStrong`（悬停/按下 `textSecondary`）；滑块位置按 `flickable.contentY / maxContentY` 映射；`MouseArea` 覆盖交互区，按下记录起点，拖动时换算并夹取 `contentY`；无动画；供 `FolderWidget` 与共享 `DialogListBox`（`FolderSettingsWindow` / `ClockSettingsWindow` 列表）复用。

### 5.17 `ClockSettingsWindow.qml`

- 时钟设置对话框：由时钟插件标题栏（右上角设置按钮菜单"设置"）经 `WindowManager.openClockSettings()` 打开；派生共享 `DialogWindow`（固定 560×560、不可缩放、单实例、非模态、Esc/标题栏关闭由共享壳统一处理），标题"时钟设置"，关闭后调用 `WindowManager.clockSettingsClosed(window)` 销毁窗口（关闭即销毁）；内容区复用共享 `DialogWindow` 内容列（间距 `Theme.space3`）、共享 `DialogCard` / `DialogListBox` 与共享底栏 `DialogActionBar`，与文件夹设置对话框视觉与交互一致；采用本地草稿（`draftStyle` / `draftZones` / `draftZoneNames`，`Component.onCompleted` 调用 `loadDraft()` 从 `AppSettings` 回填并浅克隆名称映射），修改不直接写入 `AppSettings`，确认时统一应用后关闭，取消/关闭丢弃草稿，无动画。
- 样式卡片：使用共享 `DialogCard`（`bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`、内容间距 `space3`）；`SettingRow`"时钟样式" + 右侧 `SegmentedControl`（选项"数字" / "表盘"，`currentValue: window.draftStyle`，`onActivated` 仅更新 `draftStyle`）。
- 时区卡片（`Layout.fillHeight: true`）：使用共享 `DialogCard`；小节标题"时区"（`fontBody`、`fontWeightMedium`、`textPrimary`）+ 说明"选择时钟上显示的时区。至少保留一个时区。"（`fontCaption`、`textSecondary`，换行）；下方搜索框 `TextInputField`（占位"搜索时区"，输入变化实时过滤）；列表使用共享 `DialogListBox`（`bgSurface`、`radiusMd`、1px `borderSubtle`、内置右侧 `ScrollBar`，`Layout.fillHeight: true`），内部 `ListView`（`clip: true`、`boundsBehavior: Flickable.StopAtBounds`）填满内容区并关联共享 `ScrollBar`（`flickable: zoneList`）。列表数据在对话框创建时调用一次 `deskSDK.sys.availableTimeZones()`（仅 `{id, isSystem}`），为 `UTC` 与固定 `UTC±HH:MM`（`-12:00` 到 `+14:00` 每 15 分钟一档共 105 项，不含城市与 `Etc/*`），按 UTC 偏移升序，仅按搜索词对 `id` 忽略大小写包含过滤；无匹配时列表区域居中显示"未找到匹配的时区"（`fontCaption`、`textDisabled`）。
- 列表行：`required property var modelData` delegate，固定单行行高 `Theme.space6`（32px，选中行不再展开第二行）；内部 `RowLayout` 填满宽度，左侧 `Checkbox`（`checked: window.draftZones.indexOf(id) >= 0`，`onToggled` 更新草稿：仅剩最后一个时区时拒绝取消保持勾选，取消勾选仅从 `draftZones` 移除，草稿名称暂保留以支持同对话框内重新勾选恢复；主文案为时区 ID，本地时区显示 `qsTr("%1 (Local)").arg(id)`，其余为 `id`）；已选时区在同一行右侧显示 `TextInputField`（`Layout.fillWidth: true`，高 `Theme.space6`，`placeholder: qsTr("Custom name (optional)")`，`text: window.draftZoneNames[id] || ""`，`onTextEdited` 仅更新 `draftZoneNames[id]`），未选中时隐藏输入框并让复选框占满行；复选框为受控组件，绑定草稿状态。使用 `ListView` 延迟创建 delegate 控制内存。
- 底部与提交：复用共享 `DialogActionBar`（"取消"次按钮 + "确定"主按钮，右对齐）；`onCancelRequested` 调用 `window.close()` 丢弃草稿；`onAccepted` 调用 `window.submit()`：先写 `AppSettings.clockStyle = window.draftStyle`，再对 `draftZones` 每项调用 `AppSettings.setClockTimeZoneSelected(id, true)`（新增项），随后遍历应用前 `AppSettings.clockTimeZones` 中不在草稿的项调用 `setClockTimeZoneSelected(id, false)`（先增后减保证始终至少一个，取消项由 C++ 清理旧名称），最后遍历 `draftZones` 将 trim 后的草稿名称与 `AppSettings.clockTimeZoneNames[id]` diff，不同则调用 `AppSettings.setClockTimeZoneName(id, nextName)`（空名称删除映射），完成后 `window.close()`。
- 交互：搜索、勾选与别名输入仅改草稿；点击“确定”后一次性应用并作用于所有时钟组件（名称全局映射，同一时区在所有时钟显示同一名称，留空恢复显示时区 ID），取消/关闭不改动任何设置；无动画、无网络请求；时区 ID 来自 UTC/UTC 偏移规范 ID（`UTC` / `UTC±HH:MM`，英文与数字，不作翻译），别名为用户输入不作翻译；界面文案与星期走 `qsTr()`。

### 5.18 `DialogWindow.qml`、`DialogCard.qml`、`DialogListBox.qml` 与 `DialogActionBar.qml`

- `DialogWindow.qml`：设置类对话框共享窗口壳，派生 `BaseWindow`；固定 560×560（min/max 同）、`resizable: false`，`onTitleBarCloseRequested` 调用 `close()`，内置 `Shortcut { sequences: [StandardKey.Cancel] }` 处理 Esc；内容默认属性（`default property alias content`）落入统一 `ColumnLayout`（左右 `space5`、上 `titleBarHeight + space3`、下 `space4`，默认间距 `space3`，可经 `spacing` 覆盖）；关闭后的销毁与资源释放仍由具体对话框在 `onWindowClosing` 中调用各自的 `WindowManager.*Closed(window)`。`FolderSettingsWindow` 与 `ClockSettingsWindow` 均派生自本组件。
- `DialogCard.qml`：设置卡片共享容器（`Rectangle`），`bgSurface`、`radiusLg`、1px `borderSubtle`；内部统一 `ColumnLayout`（`anchors.margins: space4`，默认间距 `space3`，`default property alias content`），`implicitHeight = 内容列 implicitHeight + space4 * 2`，避免仅用 `anchors.fill` 导致高度塌陷；默认 `Layout.fillWidth: true`，使用方可设置 `Layout.fillHeight`、`spacing` 与子项。文件夹设置表单卡片与时钟设置两张卡片均复用之。
- `DialogListBox.qml`：设置列表共享外框（`Rectangle`），`bgSurface`、`radiusMd`、1px `borderSubtle`、`clip: true`；默认内容进入内部内容区（右边界止于内置 `ScrollBar` 左侧，滚动条宽 `space2`，跟随 `flickable` 属性显隐），`default property alias content` 可放置 `Flickable`（文件夹目录列表）或 `ListView`（时钟时区列表）；默认 `Layout.fillWidth: true`，高度由使用方通过 `implicitHeight` 或 `Layout.fillHeight` 指定。两个设置对话框的列表统一因此外框与滚动条样式。
- `DialogActionBar.qml`：设置对话框共享底部操作栏（纯 `QtQuick`），右对齐 `RowLayout`（`Layout.alignment: Qt.AlignRight`，间距 `Theme.space2`），依次为"取消" `TextButton`（次按钮）与"确定" `TextButton`（`primary: true` 主按钮）；信号 `cancelRequested()`、`accepted()`，不自行关闭窗口，由使用方决定取消丢弃与确认提交逻辑；`FolderSettingsWindow` 与 `ClockSettingsWindow` 均复用之，保证两个对话框底部按钮位置、尺寸、样式与交互一致。

## 6. 动效规范（白名单）

- **默认零动效与 Timer 原则**：除本节白名单外，悬停、按下、选中、开关、窗口显示、侧边栏切页、材质/主题切换全部即时生效，无补间/过渡动画；禁止对 `width/height/Layout` 做动画，禁止窗口级转场动画，禁止循环动画。QML `Timer` 尽量少用而非绝对禁止：仅允许事件驱动的单次延时（`repeat: false`，仅交互等待期间运行，离开/结束/隐藏立即 `stop()`，不常驻、不轮询）并在 `docs/PERFORMANCE.md` 登记；当前允许 `EffectLayer.qml` 拖动去抖 250 ms 与 `DesktopSurface.qml` 文件夹条目悬停提示延时 500 ms。
- **例外一（可选特效）**：`src/ui/components/EffectLayer.qml` 内部允许对纯视觉属性 `x` / `opacity` / `rotation`（不含 `width` / `height` / `Layout.*`）使用 `NumberAnimation` / `SequentialAnimation` / `PauseAnimation`，且必须受 `running: root.animating`（窗口可见且活动、特效非 `none`）门控，并以 `paused: root.pauseRequested && running`（`pauseRequested = moving || hostMoving`）在拖动期间保留进度（未运行动画时不得 `setPaused(true)`）；并在同一文件内允许一个仅用于拖动结束后恢复动画的单次 `Timer`（非轮询）；不得在其它 QML 文件中引入白名单外的动画或 `Timer`（例外二、三、四及已登记的悬停提示单次 `Timer` 除外）。
- **例外二（时钟数字翻页）**：仅 `plugin-templates/clock/ClockWidget.qml` 的 `FlipDigit` 允许对翻页薄片的 `Rotation.angle` 使用 `SequentialAnimation` / `NumberAnimation`：仅在 `ready` 后数字值真正变化时触发一次，两次半程各取 `Theme.clockFlipHalfDuration`（100 ms，总计约 200 ms），初始加载/样式切换/尺寸变化不播放，不循环、不使用 `Timer`；不得对 `width` / `height` / `Layout.*` 做动画；窗口隐藏或退订期间无时间更新，不触发新动画；表盘与其它插件仍禁止动画。
- **例外三（桌面拖动切页/回弹）**：仅 `src/ui/components/DesktopSurface.qml` 允许使用单个 `NumberAnimation`（作用于 `pageOffset` 平移量，按 `pageMotionPhase` 复用滑出/滑入/回弹）配合空白区鼠标拖动跟手平移：拖动期间不运行动画、仅直接更新 `pageOffset`；松手超过阈值时做切页滑出/滑入两段（每段 `Theme.pageSlideHalfDuration` 160 ms，总计约 320 ms），未超过阈值时做单段回弹（`Theme.pageSlideHalfDuration`）；`Easing.OutCubic`；仅由空白区水平滑动触发，初始加载/添加删除/折叠缩放不播放，不循环、不使用 `Timer`；不得对 `width`/`height`/`Layout.*` 做动画，不改变模型几何；释放后动画期间禁用切页与插件交互；分页圆点自身仍无动画。
- **例外四（文件夹条目悬停淡入淡出）**：仅 `src/ui/components/FolderWidget.qml` 条目未选中悬停覆盖层允许在鼠标进入/离开时对 `opacity` 使用 `Behavior` / 单个 `NumberAnimation` 做单次 `Theme.folderEntryHoverDuration`（120 ms）`Easing.OutCubic` 淡入淡出；选中态保持 `bgSurfaceActive` + `borderSelected` 静态优先；仅动 `opacity`，不对 `width`/`height`/`Layout.*` 做动画，不循环、不使用 `Timer`，鼠标离开、列表折叠或组件销毁时立即停止；静止时无持续重绘。
- 窗口隐藏/失焦/最小化不触发任何持续绘制；特效关闭时不创建任何特效动画对象；时钟数字翻页动画仅在数字变化后的约 200 ms 内短暂运行，切页/回弹平移动画仅在松手后的约 160–320 ms 内短暂运行，文件夹条目悬停淡入淡出仅在鼠标进入/离开后的约 120 ms 内短暂运行；文件夹条目拖出预览为静态图元（无动画/无 Timer）；悬停提示延时仅使用单个事件驱动单次 Timer（500 ms，离开/隐藏立即停，非轮询）；静止期间无动画或持续重绘。

## 7. 图标与资源规范

MVP 图标以 PNG/ICO 提供，**不引入 `Qt6::Svg`**（不使用 `QtQuick.Controls` 的 `IconImage`，单色 SVG 无法按令牌着色；标题栏控制图标改用 QML 图元绘制）。

| 资源 | 规格 |
|---|---|
| 应用图标 | `assets/icons/app_16.png`、`app_32.png`、`app_64.png`、`app_256.png`；多尺寸 `app.ico`（16/32/48/64/128/256，PNG 压缩条目）；造型：柚木色圆角方块 + 白色 "T" |
| 标题栏图标 | `app_32.png`（显示 16px，`sourceSize 32` 保证高分屏清晰） |
| 窗口控制按钮图形 | QML 图元绘制：最小化 = 10×1.5 横线；关闭 = 12×1.5 双线交叉 ±45°；颜色绑定 `IconButton.glyphColor`，不依赖位图 |
| 插件标题栏按钮图形 | QML 图元绘制：设置（占位）= 3 条 12×1.5 横线 + 3 个圆点滑块；折叠 = 10×10 双线 ±45° 箭头（展开朝上、折叠朝下，`rotation` 180°/0°）；颜色绑定 `IconButton.glyphColor`，不依赖位图 |
| 托盘图标（Windows/Linux） | `assets/tray/tray_16.png`、`tray_32.png`、`tray_48.png` |
| 托盘图标（macOS 菜单栏） | 模板图 `assets/tray/trayTemplate.png`（18px）+ `trayTemplate@2x.png`（36px），黑色 + 透明背景，`icon.setIsMask(true)` |
| 打包方式 | `qt_add_resources(... PREFIX "/assets" BASE "assets")`，运行时路径 `:/assets/...` / `qrc:/assets/...` |
| 禁止 | 打包字体、大尺寸位图、装饰性插图 |

## 8. 文案规范

- 所有用户可见文案（标题、按钮、设置项、提示、托盘菜单、插件市场、文件夹设置对话框、时钟设置对话框、星期名称与桌面占位名称/引导文案/空提示，tooltip 除外应用名）都通过 `qsTr()` / `tr()`，源语言英文；时区 ID 来自 UTC/UTC 偏移规范 ID（`UTC` / `UTC±HH:MM`，英文与数字）不作翻译，时区自定义名称为用户输入不作翻译。
- 应用名 "TeakDesk" 不翻译。
- 英文文案：标题式大小写（"Theme mode"、"Frosted"）；中文文案：简洁名词或动宾短语（"主题模式"、"毛玻璃"）。
- 新增文案必须同步维护 `i18n/teakdesk_zh_CN.ts`，不允许遗留未翻译（unfinished）条目。
