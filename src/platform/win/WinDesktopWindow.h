#pragma once

#include <windows.h>

// Windows 桌面窗口识别共享助手：供 DesktopLayer 的 Z 序策略与 DesktopWatcher 的桌面双击判定复用。
namespace WinDesktopWindow {

// explorer 进程 ID（取自 Progman 所属进程，懒缓存）；未找到 Progman 时返回 0
DWORD explorerProcessId();

// 是否为 explorer 的桌面顶层窗口（Progman / WorkerW，不含可见性判断）
bool isExplorerDesktopWindow(HWND hwnd);

// Z 序中最高的可见桌面窗口：普通状态为 Progman，系统"显示桌面"时可能是被提升的 WorkerW
HWND highestVisibleDesktopWindow();

// SetWindowPos 的 hWndInsertAfter 参数：紧贴最高可见桌面窗口之上；返回 nullptr 表示无需改变 Z 序
HWND insertAfterForAboveDesktop();

} // namespace WinDesktopWindow
