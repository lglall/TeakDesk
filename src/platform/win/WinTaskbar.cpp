#include "core/Taskbar.h"

#include <QWindow>

#include <windows.h>

void Taskbar::hideIcon(QWindow *window)
{
    if (!window)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;

    // WS_EX_TOOLWINDOW 使窗口不出现在任务栏与 Alt+Tab；清除 WS_EX_APPWINDOW 防止系统重新加入任务栏
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle &= ~static_cast<LONG_PTR>(WS_EX_APPWINDOW);
    exStyle |= static_cast<LONG_PTR>(WS_EX_TOOLWINDOW);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);

    // 立即应用扩展样式变更；不改变位置、尺寸、Z 序与激活状态
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
