#include "WinDesktopWindow.h"

#include <cwchar>

namespace {

BOOL CALLBACK findHighestVisibleDesktop(HWND hwnd, LPARAM param)
{
    if (WinDesktopWindow::isExplorerDesktopWindow(hwnd) && IsWindowVisible(hwnd)) {
        *reinterpret_cast<HWND *>(param) = hwnd;
        return FALSE;
    }
    return TRUE;
}

} // namespace

namespace WinDesktopWindow {

DWORD explorerProcessId()
{
    // explorer 进程 ID 取自 Progman 所属进程；桌面窗口通常稳定，懒加载后复用避免每次枚举都查询
    static DWORD cachedPid = 0;
    if (cachedPid)
        return cachedPid;
    if (HWND progman = FindWindowW(L"Progman", nullptr))
        GetWindowThreadProcessId(progman, &cachedPid);
    return cachedPid;
}

bool isExplorerDesktopWindow(HWND hwnd)
{
    if (!hwnd)
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid || pid != explorerProcessId())
        return false;
    wchar_t className[32]{};
    GetClassNameW(hwnd, className, 32);
    return std::wcscmp(className, L"Progman") == 0 || std::wcscmp(className, L"WorkerW") == 0;
}

HWND highestVisibleDesktopWindow()
{
    HWND found = nullptr;
    EnumWindows(findHighestVisibleDesktop, reinterpret_cast<LPARAM>(&found));
    return found;
}

HWND insertAfterForAboveDesktop()
{
    // SetWindowPos 的 hWndInsertAfter 语义是"位于该窗口之下"：要紧贴 desktop 之上，须插入到 desktop
    // 的前一个窗口之后；desktop 已在最顶时用 HWND_TOP
    const HWND desktop = highestVisibleDesktopWindow();
    if (!desktop)
        return nullptr;
    if (const HWND above = GetWindow(desktop, GW_HWNDPREV))
        return above;
    return HWND_TOP;
}

} // namespace WinDesktopWindow
