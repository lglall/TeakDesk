# UI_DESIGN — 界面与主题设计规范

## 1. 设计原则

- **克制**：效率工具，界面只服务于内容与设置，默认不做装饰性元素；"外观 → 特效"是默认关闭的可选装饰层，供需要氛围感的用户主动开启。
- **令牌驱动**：所有颜色、间距、圆角、字号、时长只通过 `Theme` 单例引用，组件内不出现魔法值。
- **明暗同源**：同一套语义令牌映射浅色/深色两套色值，组件不感知主题。
- **材质是叠加层**：窗口 = 材质底（原生亚克力/纯色）+ 半透明着色层 +（主窗口可选）背景图片/特效 + 1px 边框；内容控件不随材质变化。
- **默认零动效**：默认不使用任何动画，所有交互状态切换即时生效；唯一例外是默认关闭的可选特效层（见第 6 节）。

## 2. 设计令牌（`src/ui/Theme.qml` 单例）

### 2.1 颜色令牌

| 令牌（属性名） | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `bgWindow` | `#F5F6F8` | `#1B1D21` | 窗口底色（纯色材质填充 / 亚克力材质的着色基底） |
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

### 2.3 材质填充透明度与背景层

`Theme` 暴露与材质对应的着色层 alpha（按下表映射到 `bgWindow` 的 rgba）：

| 材质（有效值） | 浅色 alpha | 深色 alpha | 说明 |
|---|---|---|---|
| `solid` | 1.00 | 1.00 | 纯色，默认 |
| `acrylic` | 0.65 | 0.60 | 叠在原生亚克力背景之上 |
| `acrylicDegraded` | 0.88 | 0.88 | 无原生亚克力支持时的近似（Linux） |

- `Theme.alphaImageTint`（0.35）：有背景图片时着色层在此系数基础上叠加，保证文字可读。
- 主窗口不再提供背景层透明度设置（已移除）；背景图片与着色层始终按上表系数绘制。
- `Theme` 不提供通用交互时长/缓动令牌（交互无动画）；仅提供第 2.4 节的特效专用令牌。

### 2.4 特效令牌

`Theme` 为 `EffectLayer` 暴露颜色、透明度与时长令牌（浅色/深色各一套，避免在 QML 中硬编码）：

| 令牌 | 浅色 | 深色 | 用途 |
|---|---|---|---|
| `effectAuroraA` / `effectAuroraB` / `effectAuroraC` | `#D9844A` / `#3FA7A0` / `#7C6FE0` | `#E19A5C` / `#4FC3B8` / `#8E7CF0` | 极光三条光带（柚木橙 / 青绿 / 紫） |
| `effectAuroraOpacity` | `0.15` | `0.24` | 极光光带整体不透明度 |
| `effectShimmerA` / `effectShimmerB` | `#C77837` / `#A55A24` | `#FFF2DE` / `#E19A5C` | 流光两条斜向扫光 |
| `effectShimmerOpacity` | `0.10` | `0.14` | 流光扫光不透明度 |
| `effectStar` | `#A55A24` | `#FFE7C4` | 星光点颜色 |
| `effectStarOpacityMin` / `effectStarOpacityMax` | `0.08` / `0.45` | `0.08` / `0.85` | 星光闪烁透明度区间 |
| `effectAuroraSlow` / `effectAuroraMid` | `18000 ms` / `14000 ms` | 同左 | 极光往复漂移周期 |
| `effectShimmerFast` / `effectShimmerSlow` | `4800 ms` / `7200 ms` | 同左 | 流光扫过周期 |
| `effectStarTwinkleMin` / `effectStarTwinkleMax` | `1600 ms` / `3800 ms` | 同左 | 星光单次明暗周期范围 |

## 3. 材质规范

### 3.1 表现定义

| 材质 | 组成 | 平台实现 |
|---|---|---|
| 纯色 `solid` | 不透明 `bgWindow` + 1px `borderStrong` 外框 | 无平台调用（成本最低） |
| 亚克力 `acrylic` | 原生亚克力背景 + 半透明着色层 + 外框 | Windows：Win10 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_ACRYLICBLURBEHIND`）；Win11 22H2+ `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)`（`TransientWindow`，即 Acrylic）。macOS：`NSVisualEffectView`（`blendingMode = BehindWindow`，`material = UnderWindowBackground`，`state = Active`，appearance 随有效明暗）。Linux：降级 `acrylicDegraded`（α 0.88，无模糊） |

> 透明、毛玻璃、液态玻璃（`transparent` / `frosted` / `liquidGlass`）已在 Sprint 6 移除，不保留 UI 入口与实现代码；历史配置值回退 `solid`。
>
> 原生层（`MaterialBackend`）只负责启用/关闭系统亚克力背景（及 Win11/macOS 的明暗外观）；窗口着色与背景图片均由 QML `GlassSurface` 提供。

### 3.2 降级矩阵

- Windows 10：无 Mica；当前实现用 `SetWindowCompositionAttribute` 的 `ACCENT_ENABLE_ACRYLICBLURBEHIND`（GradientColor `0x01000000` 仅用于启用亚克力模糊，着色由 QML 层负责）；如拖动出现发滞需复测并记录。
- Windows 11 22H2+：优先 DWM backdrop（`DWMWA_SYSTEMBACKDROP_TYPE`，亚克力用 `TransientWindow`（Acrylic））。
- macOS 12+：`NSVisualEffectView`。
- Linux：有合成器 → `acrylicDegraded`；无合成器 → 全部退化为 `solid`。

### 3.3 材质切换过渡（防闪）

切换材质时不同时修改 QML 着色层 alpha 与原生亚克力开关，采用两阶段过渡（C++ `WindowManager` 编排，不使用 QML 动画）：

- 纯色 → 亚克力：先以旧的不透明 QML 着色层覆盖窗口并开启原生亚克力；延迟 60 ms（`kMaterialSettleMs`）待合成器稳定后再切换 `MaterialBackend.effectiveMaterial`，让 QML 着色层降到亚克力 alpha。
- 亚克力 → 纯色：先立即切换 `effectiveMaterial` 让 QML 着色层变为不透明（覆盖原生亚克力），延迟 60 ms 后再关闭原生亚克力。
- Linux 等无原生亚克力切换的平台直接即时切换，无延迟。
- 快速连续切换时后一次请求会取消前一次未完成的定时过渡，保证最终状态与设置一致。

### 3.4 降级提示

当 `EffectiveMaterial != AppSettings.material` 时，设置窗口"材质"行下方显示一行 caption（`textSecondary`、`fontCaption`）：

- zh_CN：`当前环境不支持亚克力效果，已降级显示。`
- en：`Acrylic is unavailable on this system; a fallback appearance is used.`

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
| 外观 | 材质 | `SegmentedControl`：纯色 / 亚克力；降级时下方显示降级提示 |
| 外观 | 颜色模式 | `SegmentedControl`：浅色 / 深色（默认浅色，不跟随系统） |
| 外观 | 特效 | `Dropdown`：不开启特效（默认，`none`）/ 极光（`aurora`）/ 流光（`shimmer`）/ 星光（`starlight`）；驱动 `AppSettings.effect` |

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

### 5.6 `Dropdown.qml`

- 下拉选择控件（`QtQuick.Controls.Basic` 的 `Popup` + `ListView` 自绘，不依赖原生 `ComboBox` 样式）；属性：`options: [{ text, value }]`、`currentValue`，信号 `activated(value)`。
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

- 属性：`effect`（`none` / `aurora` / `shimmer` / `starlight`）。当 `effect === "none"` 时 `Loader.active = false`，不实例化任何图元与动画对象（零成本）。
- 挂载：主窗口与设置窗口均在内容之上、标题栏（`z: 5`）与缩放热区（`z: 10`）之下以 `z: 4` 放置 `EffectLayer { anchors.fill: parent; effect: AppSettings.effect }`；主窗口缩放热区与设置窗口 Popup（overlay 层）不受影响。
- 播放条件：`running` 仅在 `effect !== "none" && Window.window.visible && visibility 非 Minimized/Hidden && Window.window.active` 时为真；窗口隐藏、最小化或失焦（如主窗口被设置窗口覆盖变为非活动）后动画立即暂停并保留静态帧，不产生持续绘制；重新激活后继续。
- `aurora`（极光）：3 条贯穿窗口高度的斜向软边渐变色带（透明→颜色→透明，宽度约 0.36–0.42 倍窗口宽、高度 2.2 倍窗口高，旋转 -18°/-8°/7°，避免出现硬边），以 `SequentialAnimation`（`InOutSine`）沿 X 轴缓慢往复漂移，颜色与时长取第 2.4 节令牌。
- `shimmer`（流光）：2 条窄斜向（24°）软边渐亮带以不同周期（`effectShimmerFast` / `effectShimmerSlow`）从左向右循环扫过。
- `starlight`（星光）：28 个 2–4px 圆点，位置/尺寸/闪烁相位由确定性哈希函数 `hash(index, seed)` 按窗口尺寸生成（窗口缩放时重排），每个点以随机周期在 `effectStarOpacityMin` 与 `effectStarOpacityMax` 间 `InOutSine` 呼吸闪烁。

## 6. 动效规范（白名单）

- **默认白名单为空**：悬停、按下、选中、开关、窗口显示、侧边栏切页、材质/主题切换全部即时生效，无补间/过渡动画；禁止对 `width/height/Layout` 做动画，禁止窗口级转场动画，禁止白名单之外的循环动画。
- **唯一例外**：`src/ui/components/EffectLayer.qml` 内部允许对纯视觉属性 `x` / `opacity` / `rotation`（不含 `width` / `height` / `Layout.*`）使用 `NumberAnimation` / `SequentialAnimation` / `PauseAnimation`，且必须受 `running: root.animating`（窗口可见且活动、特效非 `none`）门控；不得在其它 QML 文件中引入动画或 `Timer`。
- 窗口隐藏/失焦/最小化不触发任何持续绘制；特效关闭时不创建任何动画对象。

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
- 英文文案：标题式大小写（"Theme mode"、"Acrylic"）；中文文案：简洁名词或动宾短语（"主题模式"、"亚克力"）。
- 新增文案必须同步维护 `i18n/teakdesk_zh_CN.ts`，不允许遗留未翻译（unfinished）条目。
