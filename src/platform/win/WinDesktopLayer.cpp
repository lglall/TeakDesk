#include "core/DesktopLayer.h"

#include <QAbstractEventDispatcher>
#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QWindow>

#include <windows.h>
#include <dwmapi.h>

#include <cwctype>

namespace {

// DWMWA_TRANSITIONS_FORCEDISABLED：禁用最小化/恢复等窗口过渡动画
constexpr DWORD kDwmwaTransitionsForcedDisabled = 3;

HWND g_mainHwnd = nullptr;
// explorer 进程 ID（取自 Progman 所属进程），用于识别系统桌面窗口
DWORD g_explorerPid = 0;
HWINEVENTHOOK g_desktopHooks[2] = {nullptr, nullptr};
bool g_guardInstalled = false;

// explorer 进程的桌面窗口（Progman / WorkerW），不含可见性判断（隐藏事件到达时窗口已不可见）
bool isExplorerDesktopWindow(HWND hwnd)
{
    if (!hwnd)
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != g_explorerPid)
        return false;
    wchar_t className[32]{};
    GetClassNameW(hwnd, className, 32);
    return std::wcscmp(className, L"Progman") == 0 || std::wcscmp(className, L"WorkerW") == 0;
}

BOOL CALLBACK findHighestVisibleDesktop(HWND hwnd, LPARAM param)
{
    if (isExplorerDesktopWindow(hwnd) && IsWindowVisible(hwnd)) {
        *reinterpret_cast<HWND *>(param) = hwnd;
        return FALSE;
    }
    return TRUE;
}

// Z 序中最高的可见桌面窗口：主窗口必须紧贴其上方。
// 普通状态下它是 Progman（主窗口即位于桌面底层）；系统"显示桌面"时 explorer 会显示一个 WorkerW
// 并把它提到 Z 序顶部，主窗口随之位于该窗口之上而不被盖住，同时仍低于其它应用窗口
HWND highestVisibleDesktopWindow()
{
    HWND found = nullptr;
    EnumWindows(findHighestVisibleDesktop, reinterpret_cast<LPARAM>(&found));
    return found;
}

// SetWindowPos 的 hWndInsertAfter 语义是"位于该窗口之下"：要紧贴 desktop 之上，须插入到 desktop
// 的前一个窗口之后；desktop 已在最顶时用 HWND_TOP。返回 nullptr 表示无需改变 Z 序
HWND insertAfterForAboveDesktop()
{
    const HWND desktop = highestVisibleDesktopWindow();
    if (!desktop)
        return nullptr;
    if (const HWND above = GetWindow(desktop, GW_HWNDPREV))
        return above;
    return HWND_TOP;
}

class MainWindowGuard : public QObject, public QAbstractNativeEventFilter
{
public:
    void watch(HWND hwnd) { m_hwnd = hwnd; }

    bool nativeEventFilter(const QByteArray &type, void *message, qintptr *) override
    {
        if (type != QByteArrayLiteral("windows_generic_MSG"))
            return false;
        MSG *msg = static_cast<MSG *>(message);
        if (msg->hwnd != m_hwnd)
            return false;

        if (msg->message == WM_SYSCOMMAND && (msg->wParam & 0xFFF0) == SC_MINIMIZE) {
            // 系统快捷键/菜单发出的最小化命令：直接丢弃，主窗口不提供最小化
            return true;
        }
        if (msg->message == WM_SIZE && msg->wParam == SIZE_MINIMIZED) {
            // 系统直接以 ShowWindow 最小化（不经过 SC_MINIMIZE）时立即无激活恢复；
            // 丢弃本条最小化消息使 Qt 的窗口状态保持 Normal
            ::ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
            return true;
        }
        if (msg->message == WM_WINDOWPOSCHANGING) {
            auto *pos = reinterpret_cast<WINDOWPOS *>(msg->lParam);
            if (!(pos->flags & SWP_NOZORDER)) {
                // 主窗口 Z 序策略：任何 Z 序变更（激活、显示、拖动后的重排等）都落到 Z 序最高的
                // 可见桌面窗口正上方，既不会盖住其它应用窗口，也不会被显示桌面时的 WorkerW 盖住。
                // 不使用 WindowStaysOnBottomHint：Qt 会强制 HWND_BOTTOM，把窗口压到 Progman 之下
                if (const HWND insertAfter = insertAfterForAboveDesktop())
                    pos->hwndInsertAfter = insertAfter;
            }
        }
        return false;
    }

private:
    HWND m_hwnd = nullptr;
};

MainWindowGuard g_mainWindowGuard;

// explorer 的桌面窗口显示/隐藏/重排时（如切换"显示桌面"），按同一策略重新定位主窗口
void CALLBACK desktopWindowEvent(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild,
                                 DWORD, DWORD)
{
    if (idObject != OBJID_WINDOW || idChild != 0)
        return;
    if (event != EVENT_OBJECT_SHOW && event != EVENT_OBJECT_HIDE && event != EVENT_OBJECT_REORDER)
        return;
    if (!g_mainHwnd || !isExplorerDesktopWindow(hwnd))
        return;
    if (const HWND insertAfter = insertAfterForAboveDesktop())
        ::SetWindowPos(g_mainHwnd, insertAfter, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

} // namespace

void DesktopLayer::apply(QWindow *window)
{
    if (!window)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;

    // 过渡动画禁用后，撤销最小化不产生收缩/展开动画
    const BOOL disableTransitions = TRUE;
    ::DwmSetWindowAttribute(hwnd, kDwmwaTransitionsForcedDisabled, &disableTransitions,
                            sizeof(disableTransitions));

    g_mainHwnd = hwnd;
    g_mainWindowGuard.watch(hwnd);
    if (!g_guardInstalled) {
        QAbstractEventDispatcher::instance()->installNativeEventFilter(&g_mainWindowGuard);
        g_guardInstalled = true;
    }

    // 以 Progman 所属进程识别 explorer 的桌面窗口，并监听其显示/隐藏/Z 序变化（事件驱动，无轮询）
    if (HWND progman = FindWindowW(L"Progman", nullptr)) {
        GetWindowThreadProcessId(progman, &g_explorerPid);
        if (g_explorerPid && !g_desktopHooks[0]) {
            g_desktopHooks[0] = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_HIDE, nullptr,
                                                 desktopWindowEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
            g_desktopHooks[1] = SetWinEventHook(EVENT_OBJECT_REORDER, EVENT_OBJECT_REORDER, nullptr,
                                                 desktopWindowEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
        }
    }

    // 首次定位到桌面底层（紧贴最高可见桌面窗口之上）
    if (const HWND insertAfter = insertAfterForAboveDesktop())
        ::SetWindowPos(hwnd, insertAfter, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
