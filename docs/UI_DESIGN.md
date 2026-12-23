# UI_DESIGN — 界面与主题设计规范

## 1. 设计原则

- **克制**：效率工具，界面只服务于内容与设置，不做装饰性元素。
- **令牌驱动**：所有颜色、间距、圆角、字号、时长只通过 `Theme` 单例引用，组件内不出现魔法值。
- **明暗同源**：同一套语义令牌映射浅色/深色两套色值，组件不感知主题。
- **材质是叠加层**：窗口 = 材质底（原生模糊/透明/纯色）+ 半透明着色层 + 1px 高光/边框；内容控件不随材质变化。
- **零成本动效**：只保留两处白名单动效（见第 6 节），其余状态切换即时生效。

## 2. 设计令牌（`src/ui/Theme.qml` 单例）

### 2.1 颜色令牌

| 令牌（属性名） | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `bgWindow` | `#F5F6F8` | `#1B1D21` | 窗口底色（纯色材质填充 / 透明系材质的着色基底） |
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
| 圆角 | `radiusSm` / `radiusMd` / `radiusLg` / `radiusFull` | 6 / 10 / 14 / 999 px |
| 字号 | `fontCaption` / `fontBody` / `fontSubtitle` / `fontTitle` / `fontHeading` | 12 / 13 / 15 / 18 / 22 px |
| 字重 | `fontWeightRegular` / `fontWeightMedium` / `fontWeightSemiBold` | 400 / 500 / 600 |
| 字体 | `fontFamily`（按平台解析，不打包字体） | Windows：`Microsoft YaHei UI`；macOS：`PingFang SC`；Linux：`Noto Sans CJK SC`（缺失时由 Qt 回退系统字体） |
| 时长 | `durationFast` / `durationNormal` / `durationSlow` / `durationSweep` | 120 / 180 / 280 / 1200 ms |
| 缓动 | `easingStandard` | `Easing.OutCubic` |

### 2.3 材质填充透明度

`Theme` 暴露与材质对应的着色层 alpha（按下表映射到 `bgWindow` 的 rgba）：

| 材质（有效值） | 浅色 alpha | 深色 alpha | 说明 |
|---|---|---|---|
| `solid` | 1.00 | 1.00 | 纯色，默认 |
| `transparent` | 0.72 | 0.66 | 半透明，透出桌面 |
| `frosted` | 0.65 | 0.60 | 叠在原生背景模糊之上 |
| `liquidGlass` | 0.58 | 0.54 | 叠在原生背景模糊之上，再加质感层 |
| `frostedDegraded` | 0.88 | 0.88 | 无原生模糊时的近似（Linux） |
| `liquidGlassDegraded` | 0.80 | 0.80 | 无原生模糊，仅着色 + 质感层（Linux） |

## 3. 材质规范

### 3.1 表现定义

| 材质 | 组成 | 平台实现 |
|---|---|---|
| 纯色 `solid` | 不透明 `bgWindow` + 1px `borderStrong` 外框 | 无平台调用（成本最低） |
| 透明 `transparent` | 半透明 `bgWindow` 着色层 + 外框 | 透明窗口（`Qt::FramelessWindowHint` + 窗口 color 透明）；依赖系统合成器 |
| 毛玻璃 `frosted` | 原生背景模糊 + 半透明着色层 + 外框 | Windows：Win10 `SetWindowCompositionAttribute`（blur/acrylic，tint 取窗口底色）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`。macOS：`NSVisualEffectView`（`blendingMode = BehindWindow`，`material = UnderWindowBackground`，`state = Active`，appearance 随有效明暗）。Linux：降级 `frostedDegraded`（α 0.88，无模糊） |
| 液态玻璃 `liquidGlass` | 毛玻璃/透明底 + QML 质感层：① 内高光描边（上/左 1px 白色 35%、下/右 5%，深色主题 18% / 3%）；② 斜向柔和镜面高光带（低 alpha 线性渐变，静态）；③ 窗口激活时单次高光扫过（1200ms，不循环，结束即静态） | 三端统一 QML（`GlassSurface.qml` 的渐变图元 + 单次位移动画，不使用 `MultiEffect`/`ShaderEffect`）；有原生模糊的平台叠加在原生底上；Linux 降级 `liquidGlassDegraded`（着色 + 质感层，无背景模糊） |

> QML 无法采样窗口背后的桌面，因此液态玻璃**必须**建立在原生模糊或半透明底之上；质感层只增强高光/折射观感，不承担背景模糊。
>
> 原生层（`MaterialBackend`）只负责启用/关闭系统背景模糊（及 Win11/macOS 的明暗外观）；窗口着色、透明度与液态玻璃质感层均由 QML `GlassSurface` 提供。

### 3.2 降级矩阵

- Windows 10：无 Mica；当前实现用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_BLURBEHIND`（GradientColor `0x01000000` 仅用于启用模糊，着色由 QML 层负责），实测背景模糊可见、无持续重绘（Sprint 3）。如后续改用 acrylic 需复测拖动发滞。
- Windows 11 22H2+：优先 DWM backdrop（`DWMWA_SYSTEMBACKDROP_TYPE`，毛玻璃/液态玻璃用 `TransientWindow`（Acrylic））。
- macOS 12+：`NSVisualEffectView`。
- Linux：有合成器 → `frostedDegraded` / `liquidGlassDegraded`；无合成器 → 全部退化为 `solid`。

### 3.3 降级提示

当 `EffectiveMaterial != AppSettings.material` 时，设置窗口"材质"行下方显示一行 caption（`textSecondary`、`fontCaption`）：

- zh_CN：`当前环境不支持系统背景模糊，已降级显示。`
- en：`Background blur is unavailable on this system; a fallback appearance is used.`

## 4. 窗口规范

通用：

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
| 内容区 | 外边距 `space5`；顶部品牌区：应用名（`fontHeading`、`fontWeightSemiBold`）+ 一行占位副标题（`fontBody`、`textSecondary`，走翻译）；下方为占位卡片（`bgSurface`、`radiusLg`、1px `borderSubtle`，垂直撑满剩余空间，居中一行 `textDisabled` 占位文案，走翻译） |
| 无业务控件 | 仅占位壳，后续功能模块挂载到占位卡片区域 |

### 4.2 设置窗口（`SettingsWindow.qml`）

| 项 | 规格 |
|---|---|
| 尺寸 | 固定 520×440，不可缩放 |
| 标题栏 | 左：标题"设置 / Settings"（`fontBody`、`fontWeightMedium`）；右：关闭按钮；Esc 触发关闭 |
| 内容外边距 | `space4`（四周），分组间距 `space5` |
| 分组 | ① 外观（主题模式、材质）② 语言（语言） |
| 分组标题 | `fontCaption`、`textSecondary`，距卡片 `space2` |
| 分组卡片 | `bgSurface`、`radiusLg`、1px `borderSubtle`、内边距 `space4`；行间距 `space3` |
| 关闭 | 关闭 = 窗口销毁（内存释放） |

设置项布局（`SettingRow`）：左侧标签列（标题 `fontBody` `fontWeightMedium` `textPrimary` + 可选说明 `fontCaption` `textSecondary`），右侧控件右对齐；行最小高度 44px。

| 设置项 | 控件与选项 |
|---|---|
| 主题模式 | `SegmentedControl`：跟随系统 / 浅色 / 深色 |
| 材质 | `SegmentedControl`：纯色 / 透明 / 毛玻璃 / 液态玻璃；降级时下方显示降级提示 |
| 语言 | `SegmentedControl`：跟随系统 / 中文 / English |

## 5. 组件规范（`src/ui/components/`）

### 5.1 `GlassSurface.qml`

窗口最底层：材质填充 + 外框 + 液态玻璃质感层。

- 属性：`windowActive`、`windowVisible`（由宿主窗口绑定）；内部读取 `MaterialBackend.effectiveMaterial` 与 `Theme` 令牌。
- 层级：纯色/半透明矩形（`bgWindow` × 材质 alpha，`radius: 0`）→ 液态玻璃质感层（仅 `effectiveMaterial` 为 `liquidGlass` / `liquidGlassDegraded`）→ 1px 外框（`borderStrong`）。
- 液态玻璃质感层：静态高光/渐变始终渲染；高光扫过（`shimmer`）仅在 `windowVisible && windowActive && isLiquidGlass` 时单次播放 1200ms，结束后静止在裁剪区外；窗口失活/隐藏立即停止并隐藏。
- 禁止嵌套 `ShaderEffectSource`，禁止使用 `MultiEffect`/`ShaderEffect` 或对窗口做实时模糊。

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
- 键盘焦点：`activeFocusOnTab`，焦点时 2px `focusRing` 描边，Space/Return 触发 `clicked()`。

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

## 6. 动效规范（白名单）

| 动效 | 参数 | 约束 |
|---|---|---|
| 液态玻璃高光扫过 | `x` 位移动画，`durationSweep`（1200ms），`Easing.InOutSine`，单次 | 仅 `windowVisible && windowActive && 有效材质为 liquidGlass*` 时触发一次，结束即停，**不循环**；窗口失活/隐藏立即停止 |

其它一切交互（悬停、按下、选中、窗口显示、切页）**不做动画**；禁止对 `width/height/x/y` 做 Layout 动画。设置窗口显示不另做淡入（窗口出现即完整呈现）。

## 7. 图标与资源规范

MVP 图标以 PNG/ICO 提供，**不引入 `Qt6::Svg`**（`QtQuick.Controls.Basic` 不导出 `IconImage`，单色 SVG 无法按令牌着色；标题栏控制图标改用 QML 图元绘制）。

| 资源 | 规格 |
|---|---|
| 应用图标 | `assets/icons/app_16.png`、`app_32.png`、`app_64.png`、`app_256.png`；多尺寸 `app.ico`（16/32/48/64/128/256，PNG 压缩条目）；造型：柚木色圆角方块 + 白色 "T" |
| 标题栏图标 | `app_32.png`（显示 16px，`sourceSize 32` 保证高分屏清晰） |
| 窗口控制按钮图形 | QML 图元绘制：最小化 = 10×1.5 横线；关闭 = 12×1.5 双线交叉 ±45°；颜色绑定 `IconButton.glyphColor`，不依赖位图 |
| 托盘图标（Windows/Linux） | `assets/tray/tray_16.png`、`tray_32.png`、`tray_48.png` |
| 托盘图标（macOS 菜单栏） | 模板图 `assets/tray/trayTemplate.png`（18px）+ `trayTemplate@2x.png`（36px），黑色 + 透明背景，`icon.setIsMask(true)` |
| 打包方式 | `qt_add_resources(... PREFIX "/assets" BASE "assets")`，运行时路径 `:/assets/...` / `qrc:/assets/...` |
| 禁止 | 打包字体、大尺寸位图、装饰性插图 |

## 8. 文案规范

- 所有用户可见文案（标题、按钮、设置项、提示、托盘菜单、tooltip 除外应用名）都通过 `qsTr()` / `tr()`，源语言英文。
- 应用名 "TeakDesk" 不翻译。
- 英文文案：标题式大小写（"Theme mode"、"Frosted glass"）；中文文案：简洁名词或动宾短语（"主题模式"、"毛玻璃"）。
- 新增文案必须同步维护 `i18n/teakdesk_zh_CN.ts`，不允许遗留未翻译（unfinished）条目。
