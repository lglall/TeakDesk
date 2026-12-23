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
| `tst_appsettings.cpp` | `AppSettings` | 1) 无配置文件时三项均为默认值（system / solid / system）<br>2) set 后 get 一致，且触发对应 `*Changed` 信号<br>3) 写入非法值后读取回退为默认<br>4) 持久化：销毁实例后重新读取同一 ini 文件，值保持 |
| `tst_theme.cpp` | `ThemeManager::resolveTheme` | 1) `light`/`dark` 忽略系统值<br>2) `system` + `Qt::ColorScheme::Dark` → dark<br>3) `system` + `Light` → light<br>4) `system` + `Unknown` → light（默认浅色） |
| `tst_language.cpp` | `LanguageManager::resolveLanguage` | 1) `zh_CN` 固定 → zh_CN；`en` 固定 → en<br>2) `system` + `["zh-CN","en-US"]` → zh_CN<br>3) `system` + `["zh-Hans-CN"]` → zh_CN；`zh-TW` → zh_CN<br>4) `system` + `["en-US"]` → en<br>5) `system` + `["fr-FR","zh-CN"]` → zh_CN（遍历找首个 zh*）<br>6) `system` + 空列表 → en |
| `tst_material.cpp` | `MaterialBackend::resolveMaterial` | 覆盖 `docs/ARCHITECTURE.md` 第 7 节矩阵全部单元（5 种能力组合 × 4 种请求材质 = 20 组），断言有效材质（Solid / Transparent / Frosted / FrostedDegraded / LiquidGlass / LiquidGlassDegraded） |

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

## 4. 手工冒烟清单（对应 `docs/PRD.md` AC-01 ~ AC-15）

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

### 设置窗口（AC-09）

- [ ] 设置窗口 520×440 固定大小，无边框，标题栏含标题与关闭按钮；Esc 可关闭
- [ ] AC-09 关闭设置窗口后重新打开（经托盘双击/菜单"设置…"）状态与内容正常
- [ ] 关闭设置窗口 5 s 后，"专用工作集"回落至打开前水平（±3 MB，对应 PERFORMANCE S5）

### 主题 / 材质（AC-10、AC-11）

- [ ] AC-10 选择"浅色"/"深色"：主窗口、设置窗口立即变色
- [ ] AC-10 选择"跟随系统"：切换 Windows 系统"应用模式（默认浅色/深色）"，界面实时跟随
- [ ] AC-11 依次切换 纯色 / 透明 / 毛玻璃 / 液态玻璃：两窗口立即生效，无错位、无闪烁
- [ ] 透明/毛玻璃下桌面内容可透出；液态玻璃可见内高光与流动光斑；窗口失活时高光静止（目视/CPU 观察）
- [ ] 当前环境发生材质降级时，材质行下方出现降级提示文案（在 Windows 本机可用不支持的模拟或 Linux/CI 场景验证）

### 语言（AC-12）

- [ ] AC-12 切到 English：主窗口标题/占位文案、设置窗口全部文案、托盘菜单/显隐项、降级提示变为英文
- [ ] 切到 中文：以上全部变为中文
- [ ] 切到 跟随系统：按解析规则生效（中文系统 → 中文；非中文系统 → 英文）
- [ ] 切换后无残留旧语言文案、无截断错位

### 持久化与单实例（AC-13、AC-14）

- [ ] AC-13 修改主题/材质/语言后退出并重启：三项设置保持
- [ ] AC-14 应用运行中再次双击 `TeakDesk.exe`：主窗口显示并置前；新进程退出；无第二份常驻进程

### 性能（AC-15 / PERFORMANCE）

- [ ] 按 `docs/PERFORMANCE.md` 第 5 节执行 S1 ~ S5 场景（每种材质记录内存），结果填入实测记录表
- [ ] AGENTS.md 红线与 PERFORMANCE 第 7 节检查清单逐项确认

## 5. 平台差异验收口径

| 平台 | 差异点 | 验收口径 |
|---|---|---|
| Windows 10（本机） | 无 Mica；acrylic 拖动可能发滞 | 毛玻璃用 `SetWindowCompositionAttribute`；全量冒烟必须通过；发滞处置回写 UI_DESIGN |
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
