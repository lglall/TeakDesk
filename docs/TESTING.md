# TESTING — 测试策略

## 1. 策略总览

MVP 采用三层验证，轻量但不缺位：

| 层 | 范围 | 执行时机 | 自动化 |
|---|---|---|---|
| C++ 单元测试（Qt Test） | 纯函数与设置读写：主题解析、语言解析、材质降级、AppSettings | 每次构建后 / CI | 自动（无显示器，`QT_QPA_PLATFORM=offscreen`） |
| QML 组件测试（Qt Quick Test） | 关键组件行为（SegmentedControl、SettingRow），Sprint 3/4 按需补充 | 本地按需 / CI 可选 | 半自动 |
| 手工冒烟 | 窗口、托盘、原生材质、真实系统主题/语言、性能场景 | 每个 Sprint 收尾，Windows 必做；mac/Sprint 5 验证 | 人工，按清单逐项勾选 |

原则：纯函数优先设计（`resolveTheme` / `resolveLanguage` / `resolveMaterial`），把容易写错且跨平台的判定从界面代码中剥离出来，由单测在 CI 三端覆盖。

## 2. 单元测试（`tests/`）

测试通过 `ctest` 运行；测试目标链接 `Qt6::Test`；每个测试用独立临时目录/独立 `QSettings` 文件，不污染真实用户配置。

| 文件 | 被测对象 | 用例 |
|---|---|---|
| `tst_appsettings.cpp` | `AppSettings` | 1) 无配置文件时六项均为默认值（light / solid / none / "" / system / false）<br>2) set 后 get 一致，且触发对应 `*Changed` 信号<br>3) 写入非法值后读取回退为默认（`themeMode=system` → `light`，历史 `material=liquidGlass` / `transparent` / `frosted` → `solid`，未知 `effect`（如 `disco`）→ `none`；旧键 `appearance/backgroundOpacity` 被忽略）<br>4) 背景图片赋值接受本地路径与 `file://` URL 并规范化为本地路径<br>5) 持久化：销毁实例后重新读取同一 ini 文件，值保持（含 `effect`） |
| `tst_theme.cpp` | `ThemeManager::resolveTheme` | 1) `light` → light；`dark` → dark<br>2) 历史值 `system` / 未知值 / 空串 → light（默认浅色） |
| `tst_language.cpp` | `LanguageManager::resolveLanguage` | 1) `zh_CN` 固定 → zh_CN；`en` 固定 → en<br>2) `system` + `["zh-CN","en-US"]` → zh_CN<br>3) `system` + `["zh-Hans-CN"]` → zh_CN；`zh-TW` → zh_CN<br>4) `system` + `["en-US"]` → en<br>5) `system` + `["fr-FR","zh-CN"]` → zh_CN（遍历找首个 zh*）<br>6) `system` + 空列表 → en |
| `tst_material.cpp` | `MaterialBackend::resolveMaterial` | 覆盖 `docs/ARCHITECTURE.md` 第 7 节矩阵全部单元（2 种请求材质 × 5 种能力组合 = 10 组），断言有效材质（Solid / Acrylic / AcrylicDegraded）；历史 `transparent` / `frosted` / `liquidGlass` 值回退 Solid |

运行：

```bash
D:/Qt/Tools/CMake_64/bin/ctest.exe --test-dir build/debug --output-on-failure
```

CI 中使用 `QT_QPA_PLATFORM=offscreen`；涉及 `QSettings` 路径的测试一律注入临时路径，不依赖真实 AppConfigLocation。

## 3. QML 组件测试（按需）

Sprint 3 落地组件后评估是否补充（不强制阻塞）：

- `SegmentedControl`：点击切换发出信号；选中项唯一；左右方向键改变选中；`currentValue` 绑定受控更新。
- `SettingRow`：`description` 为空时不占位；控件槽位正确布局。

使用 `Qt6::QuickTest`，同样以 offscreen 平台在 CI 中运行；若组件测试引入明显复杂度或维护成本，仅保留 C++ 单测 + 手工冒烟，并在本文件登记取舍。

## 4. 手工冒烟清单（对应 `docs/PRD.md` AC-01 ~ AC-17）

Windows 每个 Sprint 收尾必须逐项执行；macOS / Linux 按第 5 节平台差异口径执行。

### 启动与主窗口（AC-01 ~ AC-04）

- [ ] AC-01 启动应用：主窗口出现，尺寸 960×640，居中
- [ ] AC-02 拖标题栏可移动窗口；拉四边/四角可缩放；缩到 720×480 后无法再小；无系统标题栏残留
- [ ] AC-03 点 × 或 Alt+F4：主窗口消失，托盘图标在，任务管理器进程仍在
- [ ] AC-04 点最小化：主窗口最小化到任务栏，托盘不受影响

### 托盘（AC-05 ~ AC-08）

- [ ] 托盘出现，鼠标悬停 tooltip 为 "TeakDesk"
- [ ] AC-05 双击托盘图标：设置窗口打开并位于前台；再次双击：已打开的设置窗口置前激活（不会出现第二个）
- [ ] AC-06 右键托盘：菜单项为 显示/隐藏主窗口（二选一）、设置…、分隔线、退出
- [ ] 主窗口可见时右键项显示"隐藏主窗口"，隐藏时显示"显示主窗口"（实时正确）
- [ ] AC-07 菜单"隐藏主窗口"→ 窗口隐藏；"显示主窗口"→ 窗口显示并置前
- [ ] AC-08 菜单"退出"→ 进程结束，托盘图标消失
- [ ] 左键单击托盘不触发任何动作

### 设置窗口（AC-09、AC-16）

- [ ] 设置窗口 640×460 固定大小，无边框，标题栏含标题与关闭按钮；Esc 可关闭
- [ ] 左侧导航含"常规""外观"，默认选中"常规"；点击切换右侧页面，选中态/标题即时变化，无动画
- [ ] 两个页面底部显示一行"更多选项持续完善中。"占位提示
- [ ] AC-09 关闭设置窗口后重新打开（经托盘双击/菜单"设置…"）状态与内容正常
- [ ] 关闭设置窗口 5 s 后，"专用工作集"回落至打开前水平（±3 MB，对应 PERFORMANCE S5）

### 常规（AC-12、AC-16）

- [ ] AC-12 界面语言下拉：展开列表选中跟随系统 / 中文 / English，主窗口标题/占位文案、设置窗口全部文案、托盘菜单/显隐项、降级提示即时切换；下拉宽度足够容纳语言名，无截断
- [ ] 切换语言后无残留旧语言文案；当前选中项高亮正确
- [ ] 切到 跟随系统：按解析规则生效（中文系统 → 中文；非中文系统 → 英文）
- [ ] AC-16 开机启动开关：打开后系统自启项写入（Windows `HKCU\...\Run` 的 `TeakDesk`；macOS LaunchAgent plist；Linux `~/.config/autostart/teakdesk.desktop`），关闭后移除；重启应用开关状态保持
- [ ] 切换语言后下拉列表/导航/占位文案均同步翻译

### 外观（AC-10、AC-11、AC-16、AC-17）

- [ ] AC-10 颜色模式：浅色 / 深色两态（无跟随系统入口）；选择后两窗口立即变色
- [ ] AC-11 材质：纯色 / 亚克力两态（无透明/毛玻璃/液态玻璃入口）；两窗口立即生效，无错位、无明显闪烁（两阶段过渡：纯色→亚克力先开原生再切 QML 着色，亚克力→纯色先恢复不透明再关原生）
- [ ] AC-17 特效下拉：外观页"特效"下拉默认"不开启特效"，展开含 不开启特效 / 极光 / 流光 / 星光；选择后主窗口与设置窗口立即显示对应特效并持久化；默认"不开启特效"时无任何动画与持续重绘
- [ ] AC-17 特效仅活动窗口播放：设置窗口活动时主窗口特效静止、设置窗口特效播放；切回主窗口则相反；主窗口隐藏或最小化后无持续 CPU 占用（E2）
- [ ] 亚克力下桌面内容可透出；当前环境发生材质降级时，材质行下方出现降级提示文案；Win10 亚克力拖动主窗口无明显发滞
- [ ] AC-16 背景图片：点击"选择图片…"弹出文件对话框，选中 png/jpg 后主窗口立即显示（保持比例裁剪铺满背景），按钮变为"更换图片…"并出现"清除"；点击"清除"恢复无图背景；取消/选非图片不影响
- [ ] 背景图片在重启后保持；设置窗口外观页各项布局无溢出、无截断（四行 + 占位提示在 640×460 内完整显示）

### 持久化与单实例（AC-13、AC-14）

- [ ] AC-13 修改颜色模式/材质/特效/语言/背景图片/开机启动后退出并重启：全部设置保持
- [ ] AC-14 应用运行中再次双击 `TeakDesk.exe`：主窗口显示并置前；新进程退出；无第二份常驻进程

### 性能（AC-15 / PERFORMANCE）

- [ ] 按 `docs/PERFORMANCE.md` 第 5 节执行 S1 ~ S5 场景（每种材质记录内存；记录背景图片场景）及 E1 / E2 特效场景（各特效活动窗口内存与 CPU、隐藏/非活动暂停），结果填入实测记录表
- [ ] AGENTS.md 红线与 PERFORMANCE 第 7 节检查清单逐项确认（默认无动画；仅 `EffectLayer.qml` 受窗口活动/可见门控的动画；背景图片 `sourceSize` 限制）

## 5. 平台差异验收口径

| 平台 | 差异点 | 验收口径 |
|---|---|---|
| Windows 10（本机） | 无 Mica；亚克力拖动可能发滞 | 亚克力用 `SetWindowCompositionAttribute`（`ACCENT_ENABLE_ACRYLICBLURBEHIND`）；全量冒烟必须通过；发滞处置回写 UI_DESIGN |
| Windows 11 22H2+ | 走 DWM backdrop | 同全量冒烟；若本机无 Win11，依赖 CI 编译 + 后续真机抽检并登记 |
| macOS 12+ | 托盘点击由系统弹菜单；双击可能不派发；NSVisualEffectView | 冒烟中 AC-05 放宽为"托盘菜单'设置…'可打开设置窗口"；系统托盘菜单行为以真机为准；录结果 |
| Linux | 托盘依赖桌面环境；无原生模糊；合成器缺失 | 托盘在支持环境（KDE / GNOME+AppIndicator）验证；材质只验降级表现与降级提示；无合成器验证退化纯色 |

平台验证结果统一回写到本文件末尾的登记表。

## 6. 平台验证登记

| 日期 | 平台/环境 | 验证范围 | 结果 | 备注 |
|---|---|---|---|---|
| 2026-12-23 | Windows 10 19045 / Release | Sprint 2 自动验证（脚本） | 通过 | 启动 960×640 居中、无系统标题栏（WS_CAPTION 缺省）；WM_CLOSE 后进程存活、窗口隐藏、CPU 0；重复启动 134 ms 内退出并唤起已隐藏主窗口；设置窗口打开/关闭销毁经临时验证入口确认（验证后已移除）。托盘双击/右键菜单、拖动缩放、最小化待人工点击确认 |
| 2026-12-23 | Windows 10 19045 (125%) / Release | Sprint 3 自动验证 + 截图确认 | 通过（交互点击待人工确认） | 单测 3/3 通过；截图确认浅色纯色、浅色毛玻璃（Win10 原生模糊可见）、深色液态玻璃、透明四态与设置窗口布局（中/英选项不溢出）；临时入口设置主题/材质并打开设置窗口无告警（入口已移除）；S1/S3/S4/S5 性能达标（见 PERFORMANCE 实测记录）。设置控件点击切换、跟随系统明暗实时切换待人工确认 |
| 2026-12-23 | Windows 10 19045 (125%) / Release | Sprint 4 自动验证 | 通过（托盘菜单待人工确认） | 单测 4/4 通过（含 `tst_language` 解析用例）；运行时验证：启动强制英文后 2.5s 切换为中文，截图确认主窗口/设置窗口全部文案与语言控件选中态同步刷新、无 QML 告警（临时入口已移除）；`lupdate` 19 条文案 0 新增、译文完整。托盘菜单随语言切换待人工确认 |
| 2026-12-23 | Windows 10 19045 (125%) / Release 0.1.0 + 打包版 | Sprint 5 最终性能验收与打包 | 通过（CI 三端待补跑） | 单测 4/4 通过；S1~S5 按 PERFORMANCE 第 5 节 60 s 采样全部达标（S2 变体 50.2–50.5 MB，预算经用户确认校准为 ≤52 MB）；`scripts/package-windows.ps1` 生成 `dist/TeakDesk-win64`（61 文件 / 83.6 MB，exe 含图标与 VERSIONINFO 0.1.0，带 `--qmldir src` 部署 QML 模块）；剔除 Qt/MinGW PATH 后打包版启动、主窗口显示、私有内存 47.9 MB、单实例（第二实例 87 ms 退出、进程数 1）通过；临时测量钩子已移除并重新构建。macOS/Linux 打包脚本已落地未在本机执行；GitHub CI 三端构建与单测待推送远端后补跑 |
| 2026-12-23 | Windows 10 19045 (125%) / Release 0.1.0 | Sprint 6 设置改版（最终：左右布局、移除液态玻璃/透明/毛玻璃/透明度/跟随系统，材质纯色/亚克力、颜色模式浅色/深色、语言下拉、开机启动、背景图片） | 通过（自动验证 + 截图） | 单测 4/4 通过（tst_appsettings 五项设置/旧值回退/URL 用例；tst_theme 两态 + 历史 system 回退；tst_material 2×5 矩阵 + 历史 transparent/frosted/liquidGlass 回退）；`lupdate -no-obsolete` 29 条文案译文完整；截图确认中文浅色纯色外观页（无透明度行，纯色/亚克力、浅色/深色）、英文深色亚克力 + 背景图片外观页与占位提示（无 QML 告警）；Windows 开机启动注册表项 `HKCU\...\Run\TeakDesk` 写入/移除实测通过并清理；最终性能 60 s 采样：S1 中位 193 ms、S2 48.2 MB / CPU 0.141 s（复测 6 样本 0.016–0.156 s）、S3 47.3–47.6 MB（浅色纯色 48.4）、S4 58.7–59.0 MB / CPU 0.078 s、S2b 50.8 MB（回到 ≤52 MB），均达标；S3 背景图片 54.9–55.0 MB、S4 背景图片+设置 66.9 MB、S5 55.9 MB（+8.3 MB）已由用户确认校准为 ≤58 / ≤70 MB、+12 MB；`scripts/package-windows.ps1` 生成 `dist/TeakDesk-win64`（157 文件 / 89.7 MB）；干净 PATH 下打包版启动、主窗口显示、私有内存 47.7 MB、单实例（第二实例 120 ms 退出、进程数 1）、关闭主窗口隐藏进程存活、stderr 为空均通过；临时测量钩子已移除后重新构建/打包。CI 三端待 Sprint 6 推送后验证；下拉/开关/文件对话框/材质切换等鼠标交互与 Win10 亚克力拖动流畅度待用户前台确认 |
| 2026-12-23 | Windows 10 19045 (125%) / Release 0.1.0 + 最终打包版 | Sprint 6 增补：材质切换两阶段防闪 + 外观"特效"下拉（不开启特效 / 极光 / 流光 / 星光） | 通过（自动验证 + 截图） | 材质切换：`WindowManager` 两阶段过渡（单次 60 ms 定时器，非轮询）+ `MaterialBackend::applyToWindow(window, theme, material)` 显式材质参数；脚本点击真实界面采样帧亮度：纯色 36.6 → 亚克力 38.4、亚克力 → 纯色 36.6，过渡帧无黑屏/跳变，30 ms 间隔连续 4 次切换无崩溃、stderr 为空；截图确认外观页 4 行布局正常。特效：`AppSettings` 新增 `appearance/effect`（默认 `none`，非法值回退 `none`，持久化），`tst_appsettings` 六项设置用例更新，ctest 4/4 通过；`lupdate` 34 条文案 0 新增、0 未完成；中英文截图确认下拉四项与弹层不溢出；`EffectLayer.qml` 纯 QML 图元动画（无 Shader/Canvas），截图帧差极光 2.25 / 流光 2.48 / 星光 0.01（`none` 0.00）；动画门控增加 `Minimized`/`Hidden` 可见性判断（本机前台异常时 `active` 可能仍为 true），实测最小化后 CPU 0.016 s/15 s（≈0.1%），隐藏 0.172 s/60 s（≈0.29%，48.1 MB），设置窗口活动时仅单窗口播放（0.656 s/15 s ≈4.38%）；E1 主窗口活动 60 s：极光 48.3 MB / 4.01%、流光 48.0 MB / 3.85%、星光 54.0 MB / 5.18%、极光 + 亚克力 48.1 MB / 3.46%，E1 预算已由用户确认校准为 ≤58 MB / ≤15%（E2 暂停基线）；临时测试入口与调试日志已移除后重新构建。最终重新打包 `dist/TeakDesk-win64`（157 文件 / 90.7 MB）；干净 PATH 打包版：启动 47.7 MB、单实例 126 ms 退出、关闭主窗口隐藏进程存活、stderr 为空；预置 `effect=aurora` + `language=zh_CN` 启动 48.5 MB、stderr 为空。特效下拉选中点击、Win10 亚克力拖动流畅度待用户前台确认 |
