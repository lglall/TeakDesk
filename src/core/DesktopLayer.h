#pragma once

class QWindow;

// 桌面层窗口平台适配统一入口：使主窗口位于桌面底层（普通应用窗口之下、覆盖桌面图标），
// 且不受系统"显示桌面"操作（Win+D / 任务栏"显示桌面"按钮 / macOS 显示桌面 / Linux 显示桌面）影响。
// 各平台策略不同：Windows 无法把顶层窗口排除在"显示桌面"之外，改为撤销系统触发的最小化；
// macOS 设置桌面图标窗口层级；Linux X11 设置 EWMH 桌面窗口类型。
// 仅由 WindowManager 对主窗口调用；不新增 Timer、动画或轮询。
class DesktopLayer
{
public:
    // 把窗口设置为桌面层，须在窗口首次显示前调用；可重复调用（幂等）。
    // 平台无对应能力（如 Linux Wayland）时不做任何操作，窗口保持原层级。
    static void apply(QWindow *window);
};
