# UI_DESIGN — 界面与主题设计规范

## 1. 设计原则

- **克制**：效率工具，界面只服务于内容与设置，默认不做装饰性元素；"外观 → 特效"是默认关闭的可选装饰层，供需要氛围感的用户主动开启。
- **令牌驱动**：所有颜色、间距、圆角、字号、时长只通过 `Theme` 单例引用，组件内不出现魔法值。
- **明暗同源**：同一套语义令牌映射浅色/深色两套色值，组件不感知主题。
- **材质是叠加层**：窗口 = 材质底（原生毛玻璃/纯色）+ 半透明着色层 +（主窗口可选）背景图片/特效 + 1px 边框；内容控件不随材质变化。
- **默认零动效**：默认不使用任何动画，所有交互状态切换即时生效；唯一例外是默认关闭的可选特效层（见第 6 节）。

## 2. 设计令牌（`src/ui/Theme.qml` 单例）

### 2.1 颜色令牌

| 令牌（属性名） | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `bgWindow` | `#F5F6F8` | `#1B1D21` | 窗口底色（纯色材质填充 / 毛玻璃材质的着色基底） |
| `bgSurface` | `#FFFFFF` | `#23262B` | 卡片、控件表面 |
| `bgSurfaceHover` | `#F0F1F3` | `#2C3036` | 悬停底色 |
| `bgSurfaceActive` | `#E6E8EB` | `#353A41` | 按下 / 分段控件轨道底色 |
| `borderSubtle` | `#E1E4E8` | `#2E3238` | 卡片描边、分隔线 |
| `borderStrong` | `#C9CED4` | `#3D424A` | 窗口 1px 外框 |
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

### 2.2 间距 / 圆角 / 字号 / 字重

| 类别 | 令牌 | 值 |
|---|---|---|
| 间距 | `space1` ~ `space6` | 4 / 8 / 12 / 16 / 24 / 32 px |
| 缩放热区 | `resizeEdge` / `resizeCorner` | 6 / 12 px（`BaseWindow` 与 `DesktopItem` 共用） |
| 插件标题栏/容器令牌 | `pluginHeader` / `containerHeader`（别名）/ `containerPadding` / `containerGap` | 24 / 24 / 8 / 8 px（所有插件标题栏高度、容器内边距与子项间距，与 C++ `DesktopLayout` 容器布局常量一致） |
| 圆角 | `radiusSm` / `radiusMd` / `radiusLg` / `radiusFull` | 6 / 10 / 14 / 999 px |
| 字号 | `fontCaption` / `fontBody` / `fontSubtitle` / `fontTitle` / `fontHeading` | 12 / 13 / 15 / 18 / 22 px |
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
- `Theme` 不提供通用交互时长/缓动令牌（交互无动画）；仅提供第 2.4 节的特效专用令牌。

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
| 纯色 `solid` | 不透明 `bgWindow` + 1px `borderStrong` 外框 | 无平台调用（成本最低） |
| 毛玻璃 `frosted` | 原生背景模糊 + 半透明着色层 + 外框 | Windows：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_BLURBEHIND`）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`）。macOS：`NSVisualEffectView`（`blendingMode = BehindWindow`，`material = UnderWindowBackground`，`state = Active`，appearance 随有效明暗）。Linux：降级 `frostedDegraded`（α 0.88，无模糊） |

> 透明、液态玻璃（`transparent` / `liquidGlass`）已移除，不保留 UI 入口与实现代码；历史配置值回退 `solid`。历史材质值 `acrylic` 映射为 `frosted`。
>
> 原生层（`MaterialBackend`）只负责启用/关闭系统背景模糊（及 Win11/macOS 的明暗外观）；窗口着色与背景图片均由 QML `GlassSurface` 提供。

### 3.2 降级矩阵

- Windows 10：无 Mica；毛玻璃用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_BLURBEHIND`（GradientColor `0x01000000` 仅用于启用背景模糊，着色由 QML 层负责）。不使用 `ACCENT_ENABLE_ACRYLICBLURBEHIND`：它在拖动窗口时逐帧重算模糊，实测明显发滞，已废弃。
- Windows 11 22H2+：优先 DWM backdrop（`DWMWA_SYSTEMBACKDROP_TYPE`，毛玻璃用 `TransientWindow`）。
- macOS 12+：`NSVisualEffectView`。
- Linux：有合成器 → `frostedDegraded`；无合成器 → 全部退化为 `solid`。

### 3.3 材质切换过渡（防闪）

切换材质时不同时修改 QML 着色层 alpha 与原生毛玻璃开关，采用两阶段过渡（C++ `WindowManager` 编排，不使用 QML 动画）：

- 纯色 → 毛玻璃：先以旧的不透明 QML 着色层覆盖窗口并开启原生模糊；延迟 60 ms（`kMaterialSettleMs`）待合成器稳定后再切换 `MaterialBackend.effectiveMaterial`，让 QML 着色层降到毛玻璃 alpha。
- 毛玻璃 → 纯色：先立即切换 `effectiveMaterial` 让 QML 着色层变为不透明（覆盖原生模糊），延迟 60 ms 后再关闭原生模糊。
- Linux 等无原生模糊切换的平台直接即时切换，无延迟。
- 快速连续切换时后一次请求会取消前一次未完成的定时过渡，保证最终状态与设置一致。

### 3.4 降级提示

当 `EffectiveMaterial != AppSettings.material` 时，设置窗口"材质"行下方显示一行 caption（`textSecondary`、`fontCaption`）：

- zh_CN：`当前环境不支持毛玻璃效果，已降级显示。`
- en：`Frosted glass is unavailable on this system; a fallback appearance is used.`

## 4. 窗口规范

通用：

- 公共窗口壳：`src/ui/components/BaseWindow.qml`（根类型 `Window`）统一提供无边框/透明窗口、`GlassSurface`、`EffectLayer`、`AppTitleBar` 与可缩放热区；`MainWindow.qml`、`SettingsWindow.qml` 与 `PluginMarketWindow.qml` 均从 `BaseWindow` 派生，只声明各自尺寸、标题、关闭行为与内容区。修改材质、背景图片挂载、标题栏或特效只需改 `BaseWindow.qml`。
- 无边框窗口：`flags: Qt.Window | Qt.FramelessWindowHint`，窗口 `color` 透明；窗口为直角（依赖系统合成与 1px 外框界定边界，不做遮罩圆角）。
- 外框：1px `borderStrong`。
- 标题栏高度 40px；可拖拽区域 = 标题栏除按钮外区域；拖动用 `startSystemMove()`，失败才走手动兜底。
- 缩放：四边 6px、四角 12×12 不可见热区，调用 `startSystemResize(Qt.Edges)`。
- 焦点：键盘 Tab 可达所有交互控件，焦点控件显示 2px `focusRing` 描边。

### 4.1 主窗口（`MainWindow.qml`）

| 项 | 规格 |
|---|---|
| 默认尺寸 | 960×640，首次显示居中 |
| 最小尺寸 | 720×480 |
| 标题栏 | 左：应用图标 16px + "TeakDesk"（`fontBody`、`fontWeightMedium`、`textPrimary`）；右：最小化、隐藏到托盘（×）两个 `IconButton`；右内边距 `space2` |
| 内容区 | 外边距 `space5`；顶部品牌区：应用名（`fontHeading`、`fontWeightSemiBold`）+ 一行副标题"你的效率工作台。"（`fontBody`、`textSecondary`，走翻译）；下方为 `DesktopSurface` 桌面布局区（卡片 `bgSurface`、`radiusLg`、1px `borderSubtle`，垂直撑满剩余空间） |
| 桌面区 | 卡片内边距 `space2` 作为画布；无组件时居中显示引导文案（`fontBody`、`textDisabled`，走翻译："从托盘打开插件市场，添加图标或小组件。"）；组件以绝对坐标排布在画布内，可拖拽、可磁吸，不滚动、不分页 |
| 桌面组件 | 空占位卡片：底色 `bgSurfaceActive`、`radiusMd`、1px `borderSubtle`（拖动、缩放中边框变 `accent`，其所在顶层项提升至其它组件之上）；顶部为 24px 通用标题栏 `PluginTitleBar`（插件名 `fontCaption`、`fontWeightMedium`、`textSecondary` 水平居中省略；右侧依次为设置按钮占位与折叠按钮，紧凑 `IconButton` 16×16 + QML 图元图标），标题栏下方内容区由插件占位组件 `PluginPlaceholder` 提供（垂直居中 `space6` 方形占位图元 `bgSurface`、`radiusSm`、1px `borderStrong` + 插件名称 `fontCaption`、`fontWeightMedium`、`textPrimary`，居中省略）；折叠时仅保留标题栏高度并隐藏内容区，再次点击恢复；默认尺寸为天气 220×144、时钟 188×120、文件 96×96、文件夹 96×96；时钟/天气可缩放（最小 160×100 / 180×120，最大由视口约束），文件/文件夹固定尺寸；容器卡片尺寸由子项自动推导，不可从插件市场添加 |
| 容器组件 | 外层卡片 `bgSurface`、`radiusMd`、1px `borderStrong`（拖动中边框 `accent`，其所在顶层 Loader 置顶；容器内子项拖动或缩放时容器整体置顶）；顶部 24px 复用同一个 `PluginTitleBar`（标题居中 + 设置/折叠按钮），标题栏空白区域即拖动条（`OpenHandCursor` / `ClosedHandCursor`）；折叠时隐藏全部子项，仅保留标题栏；内容区左右/底部内边距 8px，子项按自动换行网格排列、间距 8px，子项复用桌面组件外观、标题栏与缩放手柄；容器正常至少含两个子项；子项少于两个时由 C++ 立即删除容器（仅剩一个子项时恢复为顶层普通组件并移动到容器原左上角位置，为空则直接移除；QML 空占位仅作防御性兜底）；容器无缩放手柄、不可嵌套 |
| 交互 | 按住组件主体任意位置拖动，拖动时每帧调用 C++ `snapPosition` 计算 8px 磁吸与边界夹取（相邻组件边对边与桌面边界均留 8px，同边/中线精确）；可缩放插件四边/四角为缩放热区（`Theme.resizeEdge` 6px、`Theme.resizeCorner` 12px），悬停显示 `SizeHorCursor` / `SizeVerCursor` / `SizeFDiagCursor` / `SizeBDiagCursor`，拖拽时由 C++ `resizeItem` 计算新矩形；松手调用 `finishItemDrop`（普通组件）/ `commitItemPosition`（缩放）保存位置与尺寸，轻微重叠弹开、严重重叠自动收纳为容器（新建容器占用其它顶层项位置时将其它项弹开留 8px 间距而非移动新容器）；容器头部拖动整体移动，子项可在容器内拖动松手按最近槽位更换排列位置，拖出容器恢复独立；容器仅剩一个子项时自动删除容器并恢复剩余子项为顶层（为空则直接移除）；拖动或缩放中的顶层组件、容器以及含正在拖动/缩放子项的容器始终渲染在其它顶层项之上，无动画、无阴影、无吸附辅助线 |

### 4.2 设置窗口（`SettingsWindow.qml`）

| 项 | 规格 |
|---|---|
| 尺寸 | 固定 640×460，不可缩放 |
| 标题栏 | 左：标题"设置 / Settings"（`fontBody`、`fontWeightMedium`）；右：关闭按钮；Esc 触发关闭 |
| 布局 | 标题栏下方左右布局：左侧导航栏（宽 156px，右边 1px `borderSubtle` 分隔线），右侧内容区（内边距 `space4` / 左右 `space5`） |
| 左侧导航 | `SidebarItem` 列表：常规（默认选中）、外观；切换只改选中项与右侧页面，无动画 |
| 右侧页面 | 顶部页面标题（`fontTitle`、`fontWeightSemiBold`、`textPrimary`）→ 设置卡片（`bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`；行间距 `space3`）→ 底部占位提示（`fontCaption`、`textDisabled`："更多选项持续完善中。"） |
| 关闭 | 关闭 = 窗口销毁（内存释放） |

设置项布局（`SettingRow`）：左侧标签列（标题 `fontBody` `fontWeightMedium` `textPrimary` + 可选说明 `fontCaption` `textSecondary`），右侧控件右对齐；行最小高度 44px。

| 分类 | 设置项 | 控件与选项 |
|---|---|---|
| 常规 | 界面语言 | `Dropdown` 下拉列表：跟随系统 / 中文 / English（语言名称用母语写法不翻译） |
| 常规 | 开机启动 | `ToggleSwitch`（默认关） |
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
| 内置条目 | 按 pluginId 排序：时钟（Clock / 时钟小组件占位。）/ 文件（File / 文件快捷方式占位。）/ 文件夹（Folder / 文件夹快捷方式占位。）/ 天气（Weather / 天气小组件占位。）四个可手动添加条目；容器插件 `"container": true` 不在市场展示（仅由拖动严重重叠自动创建），来自 `plugins/<id>/plugin.json` 清单，仅展示占位，无在线下载 |
| 交互 | 点击"添加"：调用 `DesktopLayout.addPlugin(pluginId)` 追加占位组件到桌面 → `WindowManager.showMain()` 显示并置前主窗口 → 关闭本弹窗（触发销毁） |

## 5. 组件规范（`src/ui/components/`）

### 5.1 `GlassSurface.qml`

窗口最底层：背景图片（可选）+ 材质填充 + 1px 外框。

- 属性：`backgroundImage`（`url`，默认空）；内部读取 `MaterialBackend.effectiveMaterial` 与 `Theme` 令牌。
- 层级：背景 `Image`（`fillMode: PreserveAspectCrop`、`asynchronous: true`、`sourceSize` 绑定窗口尺寸以限制解码内存，仅 `backgroundImage` 非空时可见）→ 着色矩形（`bgWindow` × `tintAlpha`，其中 `tintAlpha = 有图片 ? fillAlpha × Theme.alphaImageTint : fillAlpha`）→ 1px 外框（`borderStrong`）。
- 主窗口传入 `AppSettings.backgroundImageUrl`；设置窗口使用默认值（无图片）。
- 不使用 `ShaderEffect`/`MultiEffect`/`ShaderEffectSource`，不做实时模糊，不含任何动画；可选特效由独立的 `EffectLayer` 叠加在内容之上，见 5.11。

### 5.2 `AppTitleBar.qml`

- 属性：`title`、`iconSource`、`showMinimizeButton`、`windowRef`（宿主 Window，用于 `startSystemMove()`）。
- 40px 高；整条标题栏为拖拽区（`onPressed` 调 `windowRef.startSystemMove()`），按钮覆盖其上不参与拖拽。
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
- 背景图片选择通过 `WindowManager.chooseBackgroundImage()`（C++ `QFileDialog`，标题与过滤器走 `tr()` 翻译），不在 QML 中引入 `QtQuick.Dialogs`（避免多部署整套 dialogs/样式插件与额外内存）。

### 5.11 `EffectLayer.qml`

可选装饰特效层（纯 QML 图元，不用 `ShaderEffect`/`MultiEffect`/Canvas，不拦截鼠标）：

- 属性：`effect`（`none` / `aurora` / `starlight`）。当 `effect === "none"` 时 `Loader.active = false`，不实例化任何图元与动画对象（零成本）。
- 挂载：由 `BaseWindow.qml` 统一在内容之上、标题栏（`z: 5`）与缩放热区（`z: 10`）之下以 `z: 4` 放置 `EffectLayer { anchors.fill: parent; effect: AppSettings.effect }`，主窗口、设置窗口与插件市场弹窗自动继承；主窗口缩放热区与 `Dropdown` 浮层不受影响。
- 播放条件：`running` 仅在 `effect !== "none" && Window.window.visible && visibility 非 Minimized/Hidden && Window.window.active` 时为真；窗口隐藏、最小化或失焦（如主窗口被设置窗口覆盖变为非活动）后动画立即暂停并保留静态帧，不产生持续绘制；重新激活后继续。窗口被拖动时 `x`/`y` 变化会将各动画的 `paused` 置为 `true`（暂停在当前进度）并用单个 250 ms 单次 `Timer` 去抖，拖动期间不重绘，结束后从暂停处继续而非重头开始，避免拖动重绘叠加特效造成卡顿。
- `aurora`（极光）：3 条贯穿窗口高度的斜向软边渐变色带（透明→颜色→透明，宽度约 0.36–0.42 倍窗口宽、高度 2.2 倍窗口高，旋转 -18°/-8°/7°，避免出现硬边），以 `SequentialAnimation`（`InOutSine`）沿 X 轴缓慢往复漂移，颜色与时长取第 2.4 节令牌。
- `starlight`（星空）：28 个 3–5px 圆点，位置/尺寸/闪烁相位在组件创建时由 `Math.random()` 随机生成（每次启动或开启特效布局不同，运行期间保持稳定避免闪烁；窗口缩放时按比例重排），每个点以随机周期在 `effectStarOpacityMin` 与 `effectStarOpacityMax` 间 `InOutSine` 呼吸闪烁；5px 大星点带 4 向星芒——横竖两条渐变细线（透明 → `effectStar` → 透明，长为星径 3 倍即 15px、宽 1px，自身不透明度 0.85）叠在星点上，作为子项随宿主星点透明度同步呼吸，无需额外动画对象。另有偶发流星：单颗串行（不并现），每颗划过前随机决定大小与路径——大流星（约 50% 概率）尾迹 130–160px、高 2.5px、峰值不透明度取 `effectMeteorOpacity`、单次约 1.9–2.4 s；小流星尾迹 70–100px、高 2px、峰值不透明度 0.65 × `effectMeteorOpacity`、单次约 1.4–1.8 s；尾迹渐变（`effectMeteor` → 透明）、旋转 -16°~-30°、起点位置（右侧 0.55–1.1 倍宽、上部 6–28% 高）与间隔（6–15 s）均用 `Math.random()` 逐颗随机；用 `loops: 1` 的单次 `SequentialAnimation` + `onFinished` 重掷参数并重新开始（参数只在动画停止时改写，避免运行期改参引发动画重启循环与绑定循环；等待用 `PauseAnimation`，非定时器轮询），门控与 `root.animating` 联动（活动窗口播放、隐藏/最小化/失焦停止、拖动 `paused` 暂停在当前位置）。

### 5.12 `DesktopSurface.qml`

- 主窗口桌面布局区容器：外层 `Rectangle`（`Layout.fillWidth` / `Layout.fillHeight`），`bgSurface`、`radiusLg`、1px `borderSubtle`、裁剪超出内容。
- 内部 `canvas` 画布（四边内边距 `space2`）；无组件时在画布中央显示一行引导文案（`fontBody`、`textDisabled`）；有组件时隐藏引导。
- `Repeater { model: DesktopLayout }` 的 delegate 为 `Loader`，按模型角色 `isContainer` 选择 `DesktopContainer` 或 `DesktopItem`，传入 `surface: canvas`、`itemIndex: index` 以及模型角色 `pluginName` / `posX` / `posY` / `itemWidth` / `itemHeight` / `resizable` / `widgetSource` / `children`。
- 置顶：画布维护 `raisedItem`（当前拖动/缩放中的顶层组件或其所在容器）与 `raiseItem` / `releaseItem`；对应 `Loader` 的 `z` 绑定为 `canvas.raisedItem === itemLoader.item ? 2 : 0`，其余顶层 Loader 为 `0`，保证拖动对象及其容器内子项不被其它顶层项遮挡；松手/取消在模型变更前释放。
- 不含动画、`Timer`、滚动容器或布局动画；空态切换/组件增删即时完成。

### 5.13 `PluginTitleBar.qml`、`DesktopItem.qml` 与 `PluginPlaceholder.qml`、`DesktopResizeHandle.qml`、`DesktopContainer.qml`

- `PluginTitleBar.qml`：所有插件（`DesktopItem` 顶层/容器子项、`DesktopContainer`）共用的 24px 小标题栏。属性 `title`、`collapsed`，信号 `settingsClicked()` 与 `collapseClicked()`；标题 `Text` 水平居中于标题栏（宽度扣除两侧按钮占用后省略）、`fontCaption`、`fontWeightMedium`、`textSecondary`；右侧 `Row` 放置两个 16×16 紧凑 `IconButton`（间距 `space1`，距右边 `space1`，均设置 `focusable: false` 不参与键盘焦点、无焦点描边）：设置按钮（占位，点击暂无动作）与折叠按钮（QML 图元绘制上下箭头，展开时朝上、折叠时朝下，颜色绑定 `IconButton.glyphColor`）。标题栏自身不处理拖动，由宿主在空白区域下方保留原有拖动层；按钮 `MouseArea` 位于上层优先消费点击。
- 可拖拽/可缩放占位组件（顶层普通组件与容器子项共用）：属性 `itemIndex`、`containerRow`（-1 表示顶层）、`childIndex`、`pluginName`、`itemX`、`itemY`、`itemWidth`、`itemHeight`、`resizable`、`collapsed`、`widgetSource`、`surface`（画布 `Item`）；`x: itemX`、`y: itemY`、`width: itemWidth`、`height: itemHeight`（折叠时模型下发的高度即 24px 标题栏高度）。根节点普通属性用于解决 Repeater delegate 上下文问题，显式绑定模型角色。
- 标题栏与折叠：`PluginTitleBar` 固定在组件顶部（`height: Theme.pluginHeader`，位于拖拽/缩放手柄之上），标题为 `pluginName`；点击折叠按钮调用 `DesktopLayout.setCollapsed(itemIndex, !collapsed)`（容器子项调用 `setChildCollapsed(containerRow, childIndex, !collapsed)`），由 C++ 更新模型并写盘；折叠时内容加载器隐藏、已创建的 `DesktopResizeHandle` 全部隐藏（不显示、不响应缩放），组件仍可整体拖动；展开后原尺寸与内容恢复。
- 内容加载：`Loader`（左右贴边、顶部 `anchors.topMargin: Theme.pluginHeader`、底部贴边、`visible: !collapsed`、`source: widgetSource`）加载插件占位 QML，`onLoaded` 将加载项的 `width`/`height` 绑定到 Loader 尺寸、把 `pluginName` 绑定到 `root.pluginName`；宿主不硬编码插件视觉，`PluginPlaceholder.qml` 提供占位卡片内的图元与名称布局（供插件 QML `import TeakDesk` 复用）。
- 拖拽：`dragArea` 填满组件，悬停 `OpenHandCursor`、按下 `ClosedHandCursor`；按下记录鼠标在组件内的偏移并调用 `DesktopLayout.beginItemDrag(index)` 记录拖动前左上角；顶层移动时映射到 `surface` 坐标，减去按下偏移得到原始左上角 → `DesktopLayout.snapPosition(index, rawX, rawY, surface.width, surface.height)`（C++ 磁吸 + 边界夹取，高度使用有效高度）→ `DesktopLayout.moveItem(index, snapped.x, snapped.y, false)`；松手调用 `DesktopLayout.finishItemDrop(index, surface.width, surface.height)` 处理重叠（深度 >8px 且 ≤24px 的水平/垂直穿越：被拖项占据对方原左上角位置，非拖动项紧邻排在被拖项来向一侧 8px 并对齐左/上边，容器可参与；其余轻微重叠弹开，严重重叠建容器/吸收）并落盘，取消调用 `commitItemPosition`。拖动、缩放中组件边框为 `accent`；顶层普通组件 `raiseTarget` 为自身，容器子项 `raiseTarget` 为所在 `DesktopContainer`，状态变为 active 时通过 `surface.raiseItem(...)` 提升对应顶层 Loader 至 `z: 2`，结束/取消时在调用模型前 `surface.releaseItem(...)` 恢复 `z: 0`。子项拖动时本地 `liveX/liveY` 跟随指针（父坐标），松手调用 `DesktopLayout.finishChildDrag(containerRow, childIndex, absX, absY, surface.width, surface.height)`：中心在容器内则按最近槽位重排子项顺序并回到自动布局（顺序变化才落盘）；中心拖出容器则脱离为顶层组件并参与防重叠，若容器因此只剩一个子项则删除容器并把剩余子项恢复为顶层并移到容器原左上角位置（为空则直接移除）。
- 缩放：只有 `resizable` 为真时才通过 `Loader` 实例化 8 个 `DesktopResizeHandle`（固定尺寸插件不创建热区对象），未折叠时显示（位于拖拽层之上）：四边 `Theme.resizeEdge`（6px）、四角 `Theme.resizeCorner`（12×12），分别使用对应缩放光标；按下时 `DesktopItem` 记录起始矩形与 surface 坐标按下点，顶层移动调用 `DesktopLayout.resizeItem(...)`，子项调用 `DesktopLayout.resizeChild(containerRow, childIndex, ...)`，松手/取消落盘。固定尺寸插件不显示热区、不响应缩放；折叠中的插件不显示热区且 C++ 拒绝缩放；所有尺寸约束在 C++ `DesktopResize` 与容器/视口约束。
- `DesktopContainer.qml`：顶层容器卡片，属性 `itemIndex`、`pluginName`、`itemX/Y/Width/Height`、`collapsed`、`widgetSource`、`childItems`、`surface`；顶部为 `PluginTitleBar`（标题为容器插件名，折叠按钮调用 `DesktopLayout.setCollapsed(itemIndex, !collapsed)`），其下方保留 `headerDrag`（高 24px，`z` 低于标题栏）作为拖动条：标题栏空白区域点击穿透到 `headerDrag`，按钮优先消费点击；拖动开始调用 `DesktopLayout.beginItemDrag(root.itemIndex)`，沿用与普通组件相同的 `snapPosition`/`moveItem`/`finishItemDrop` 链路，头部按下时通过 `surface.raiseItem(root)` 使容器整体置顶，松手/取消在模型变更前 `surface.releaseItem(root)`；折叠时隐藏 `Repeater` 子项与空占位，仅保留标题栏；内部 `ListModel` 从 `childItems` 同步子项（数量不变时用 `set` 原地更新，含 `collapsed` 字段，避免子项缩放/重排时重建 delegate），`Repeater` 生成子项 `DesktopItem`（`containerRow: root.itemIndex`、`raiseTarget: root`，`collapsed: model.collapsed`，子项拖动/缩放时容器一并置顶）；子项少于两个的容器在 C++ 模型中即被删除，空占位 `Loader` 仅作防御性兜底；无缩放手柄。
- 不包含动画、`Timer`、吸附辅助线；拖动/缩放性能仅更新当前组件模型坐标/尺寸。`DesktopResizeHandle.qml` 只做热区与坐标映射，通过 `ownerItem` 调用 `DesktopItem` 的 `beginResize`/`updateResize`/`endResize`，不直接访问模型。

## 6. 动效规范（白名单）

- **默认白名单为空**：悬停、按下、选中、开关、窗口显示、侧边栏切页、材质/主题切换全部即时生效，无补间/过渡动画；禁止对 `width/height/Layout` 做动画，禁止窗口级转场动画，禁止白名单之外的循环动画。
- **唯一例外**：`src/ui/components/EffectLayer.qml` 内部允许对纯视觉属性 `x` / `opacity` / `rotation`（不含 `width` / `height` / `Layout.*`）使用 `NumberAnimation` / `SequentialAnimation` / `PauseAnimation`，且必须受 `running: root.animating`（窗口可见且活动、特效非 `none`）门控，并以 `paused: root.moving && running` 在拖动期间保留进度（未运行动画时不得 `setPaused(true)`）；并在同一文件内允许一个仅用于拖动结束后恢复动画的单次 `Timer`（非轮询）；不得在其它 QML 文件中引入动画或 `Timer`。
- 窗口隐藏/失焦/最小化不触发任何持续绘制；特效关闭时不创建任何动画对象。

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

- 所有用户可见文案（标题、按钮、设置项、提示、托盘菜单、插件市场与桌面占位名称/引导文案，tooltip 除外应用名）都通过 `qsTr()` / `tr()`，源语言英文。
- 应用名 "TeakDesk" 不翻译。
- 英文文案：标题式大小写（"Theme mode"、"Frosted"）；中文文案：简洁名词或动宾短语（"主题模式"、"毛玻璃"）。
- 新增文案必须同步维护 `i18n/teakdesk_zh_CN.ts`，不允许遗留未翻译（unfinished）条目。
