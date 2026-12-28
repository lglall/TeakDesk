#pragma once

class QWindow;

// 任务栏图标平台适配统一入口：hideIcon 需在窗口首次显示前调用；
// Windows 通过工具窗口扩展样式隐藏任务栏与 Alt+Tab 图标，macOS/Linux 为空操作降级。
// 不拦截最小化/显示桌面，不新增 Timer、动画或轮询。
class Taskbar
{
public:
    // 隐藏窗口在任务栏的入口（同时不进入 Alt+Tab）；window 为空时忽略
    static void hideIcon(QWindow *window);
};
