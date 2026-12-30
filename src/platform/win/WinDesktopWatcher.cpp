#include "core/DesktopWatcher.h"

#include "core/Logging.h"
#include "platform/win/WinDesktopWindow.h"

#include <QMetaObject>

#include <objbase.h>
#include <oleacc.h>
#include <windows.h>

#include <algorithm>
#include <cstdlib>

namespace {

HHOOK g_mouseHook = nullptr;
DesktopWatcher *g_watcher = nullptr;
bool g_comInitialized = false;
// 最近一次左键按下（非拖动）的时间与位置；仅用于判定连续两次按下是否构成系统双击
bool g_hasLastLeftDown = false;
ULONGLONG g_lastLeftDownTick = 0;
POINT g_lastLeftDownPoint{};

// 判断指针是否落在桌面图标（桌面列表视图项）上：无障碍命中测试返回列表项/图标/链接角色时视为图标；
// 桌面空白区域命中列表或桌面窗格本身，据此排除桌面图标，避免双击图标打开文件时误触发主窗口显示
bool isOverDesktopIcon(const POINT &point)
{
    IAccessible *accessible = nullptr;
    VARIANT child;
    VariantInit(&child);
    const HRESULT hr = AccessibleObjectFromPoint(point, &accessible, &child);
    bool isIcon = false;
    if (SUCCEEDED(hr) && accessible) {
        VARIANT role;
        VariantInit(&role);
        if (SUCCEEDED(accessible->get_accRole(child, &role)) && role.vt == VT_I4) {
            isIcon = role.lVal == ROLE_SYSTEM_LISTITEM || role.lVal == ROLE_SYSTEM_GRAPHIC
                     || role.lVal == ROLE_SYSTEM_LINK;
        }
        VariantClear(&role);
        accessible->Release();
    }
    VariantClear(&child);
    return isIcon;
}

// 指针处是否为系统桌面空白区域：顶层窗口属于 explorer 桌面（Progman/WorkerW），且不是桌面图标
bool isDesktopBlankAt(const POINT &point)
{
    const HWND hit = WindowFromPoint(point);
    if (!hit)
        return false;
    const HWND root = GetAncestor(hit, GA_ROOT);
    if (!WinDesktopWindow::isExplorerDesktopWindow(root))
        return false;
    return !isOverDesktopIcon(point);
}

LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_watcher && wParam == WM_LBUTTONDOWN) {
        const auto *info = reinterpret_cast<const MSLLHOOKSTRUCT *>(lParam);
        // 忽略程序合成的鼠标事件，避免误触发
        if (!(info->flags & LLMHF_INJECTED)) {
            const ULONGLONG now = GetTickCount64();
            const int maxDx = std::max(1, GetSystemMetrics(SM_CXDOUBLECLK) / 2);
            const int maxDy = std::max(1, GetSystemMetrics(SM_CYDOUBLECLK) / 2);
            const bool matched =
                g_hasLastLeftDown
                && now - g_lastLeftDownTick <= static_cast<ULONGLONG>(GetDoubleClickTime())
                && std::abs(info->pt.x - g_lastLeftDownPoint.x) <= maxDx
                && std::abs(info->pt.y - g_lastLeftDownPoint.y) <= maxDy;
            if (matched) {
                g_hasLastLeftDown = false;
                DesktopWatcher *watcher = g_watcher;
                const POINT point = info->pt;
                // 空白桌面判定包含无障碍命中测试，排队到主线程事件循环执行，避免阻塞系统鼠标钩子回调
                QMetaObject::invokeMethod(
                    watcher,
                    [watcher, point]() {
                        if (watcher->isEnabled() && isDesktopBlankAt(point))
                            emit watcher->desktopDoubleClicked();
                    },
                    Qt::QueuedConnection);
            } else {
                g_hasLastLeftDown = true;
                g_lastLeftDownTick = now;
                g_lastLeftDownPoint = info->pt;
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

} // namespace

DesktopWatcher::DesktopWatcher(QObject *parent)
    : QObject(parent)
{
    // AccessibleObjectFromPoint 依赖 COM；若 Qt 已以同套间初始化则仅增加引用计数
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_comInitialized = SUCCEEDED(hr);
}

DesktopWatcher::~DesktopWatcher()
{
    setEnabled(false);
    if (g_comInitialized) {
        CoUninitialize();
        g_comInitialized = false;
    }
}

void DesktopWatcher::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;

    if (enabled) {
        g_watcher = this;
        g_hasLastLeftDown = false;
        // 仅在主窗口隐藏期间安装轻量低级鼠标钩子；回调只做时间/距离判定，不拦截原始事件
        g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouseHookProc, GetModuleHandleW(nullptr), 0);
        if (!g_mouseHook) {
            g_watcher = nullptr;
            m_enabled = false;
            qCWarning(lcPlatform) << "Failed to install desktop double-click mouse hook";
        }
        return;
    }

    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = nullptr;
    }
    if (g_watcher == this)
        g_watcher = nullptr;
    g_hasLastLeftDown = false;
}
