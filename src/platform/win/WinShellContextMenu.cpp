#include "core/ShellContextMenu.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QWindow>

#include <windows.h>
#include <objbase.h>
#include <shlguid.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <vector>

namespace {

// QueryContextMenu 的 ID 范围：第一个命令 ID 为 1，最后边界为 0x7FFF；
// TrackPopupMenuEx 返回的 command 需减去 kIdCmdFirst 才是 verbs 偏移
constexpr UINT kIdCmdFirst = 1;
constexpr UINT kIdCmdLast = 0x7FFF;

template <typename T>
class ComPtr
{
public:
    ComPtr() = default;
    ~ComPtr() { reset(); }
    ComPtr(const ComPtr &) = delete;
    ComPtr &operator=(const ComPtr &) = delete;

    T *get() const { return m_ptr; }
    T **put()
    {
        reset();
        return &m_ptr;
    }
    T *operator->() const { return m_ptr; }
    explicit operator bool() const { return m_ptr != nullptr; }
    void reset()
    {
        if (m_ptr) {
            m_ptr->Release();
            m_ptr = nullptr;
        }
    }

private:
    T *m_ptr = nullptr;
};

class PidlList
{
public:
    PidlList() = default;
    ~PidlList()
    {
        for (PIDLIST_ABSOLUTE pidl : m_items)
            ::CoTaskMemFree(pidl);
    }
    PidlList(const PidlList &) = delete;
    PidlList &operator=(const PidlList &) = delete;

    void append(PIDLIST_ABSOLUTE pidl)
    {
        if (pidl)
            m_items.push_back(pidl);
    }
    bool isEmpty() const { return m_items.empty(); }
    std::size_t size() const { return m_items.size(); }
    PIDLIST_ABSOLUTE at(std::size_t index) const { return m_items[index]; }

private:
    std::vector<PIDLIST_ABSOLUTE> m_items;
};

class MenuHandle
{
public:
    MenuHandle()
        : m_menu(::CreatePopupMenu())
    {
    }
    ~MenuHandle()
    {
        if (m_menu)
            ::DestroyMenu(m_menu);
    }
    MenuHandle(const MenuHandle &) = delete;
    MenuHandle &operator=(const MenuHandle &) = delete;

    HMENU get() const { return m_menu; }
    explicit operator bool() const { return m_menu != nullptr; }

private:
    HMENU m_menu = nullptr;
};

class ComInitializer
{
public:
    ComInitializer()
    {
        // 右键菜单交互需 STA；已有不同套间模式时不再调用 CoUninitialize，但仍尝试使用 Shell API
        const HRESULT hr =
            ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        m_canUninitialize = SUCCEEDED(hr);
        m_usable = m_canUninitialize || hr == RPC_E_CHANGED_MODE;
    }
    ~ComInitializer()
    {
        if (m_canUninitialize)
            ::CoUninitialize();
    }
    ComInitializer(const ComInitializer &) = delete;
    ComInitializer &operator=(const ComInitializer &) = delete;

    bool usable() const { return m_usable; }

private:
    bool m_canUninitialize = false;
    bool m_usable = false;
};

// 原生弹出菜单期间转发 shell 扩展需要的菜单消息；必须在 InvokeCommand 前卸载，
// 避免劫持 shell 命令后续弹出的对话框菜单消息
class MenuMessageFilter : public QAbstractNativeEventFilter
{
public:
    MenuMessageFilter(HWND owner, IContextMenu3 *menu3, IContextMenu2 *menu2)
        : m_owner(owner)
        , m_menu3(menu3)
        , m_menu2(menu2)
    {
    }

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override
    {
        if (!message || !result)
            return false;
        if (eventType != QByteArrayLiteral("windows_generic_MSG")
            && eventType != QByteArrayLiteral("windows_dispatcher_MSG"))
            return false;
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg->hwnd != m_owner)
            return false;
        switch (msg->message) {
        case WM_INITMENUPOPUP:
        case WM_DRAWITEM:
        case WM_MEASUREITEM:
        case WM_MENUCHAR:
            break;
        default:
            return false;
        }
        if (m_menu3) {
            LRESULT menuResult = 0;
            if (SUCCEEDED(m_menu3->HandleMenuMsg2(msg->message, msg->wParam, msg->lParam,
                                                   &menuResult))) {
                *result = static_cast<qintptr>(menuResult);
                return true;
            }
            if (SUCCEEDED(m_menu3->HandleMenuMsg(msg->message, msg->wParam, msg->lParam))) {
                *result = 0;
                return true;
            }
            return false;
        }
        if (m_menu2
            && SUCCEEDED(m_menu2->HandleMenuMsg(msg->message, msg->wParam, msg->lParam))) {
            *result = 0;
            return true;
        }
        return false;
    }

private:
    HWND m_owner = nullptr;
    IContextMenu3 *m_menu3 = nullptr;
    IContextMenu2 *m_menu2 = nullptr;
};

// 克隆父 PIDL 用于判断多个条目是否同父目录；失败返回空（走桌面 IShellFolder 跨父路径）
PIDLIST_ABSOLUTE cloneParentPidl(PIDLIST_ABSOLUTE pidl)
{
    // ILClone 返回通用相对 PIDL，显式转回绝对 PIDL 类型以兼容严格 PIDL 类型编译
    PIDLIST_ABSOLUTE parent = reinterpret_cast<PIDLIST_ABSOLUTE>(::ILClone(pidl));
    if (!parent)
        return nullptr;
    if (!::ILRemoveLastID(reinterpret_cast<PUIDLIST_RELATIVE>(parent))) {
        ::ILFree(reinterpret_cast<PIDLIST_RELATIVE>(parent));
        return nullptr;
    }
    return parent;
}

bool allSameParent(const PidlList &pidls)
{
    if (pidls.size() <= 1)
        return true;
    PidlList parents;
    for (std::size_t i = 0; i < pidls.size(); ++i) {
        PIDLIST_ABSOLUTE parent = cloneParentPidl(pidls.at(i));
        if (!parent)
            return false;
        parents.append(parent);
    }
    for (std::size_t i = 1; i < parents.size(); ++i) {
        if (!::ILIsEqual(parents.at(0), parents.at(i)))
            return false;
    }
    return true;
}

bool createContextMenu(HWND hwnd, const PidlList &pidls, ComPtr<IContextMenu> &contextMenu)
{
    // 同父目录多选（含单选）用父 IShellFolder::GetUIObjectOf 多 child PIDL；
    // 跨父目录用桌面 IShellFolder 完整 PIDL；成功后返回 IContextMenu
    if (pidls.isEmpty())
        return false;
    HRESULT hr = E_FAIL;
    if (allSameParent(pidls)) {
        ComPtr<IShellFolder> parent;
        PCUITEMID_CHILD firstChild = nullptr;
        hr = ::SHBindToParent(pidls.at(0), IID_IShellFolder,
                              reinterpret_cast<void **>(parent.put()), &firstChild);
        if (SUCCEEDED(hr) && parent) {
            std::vector<PCUITEMID_CHILD> children;
            children.reserve(pidls.size());
            for (std::size_t i = 0; i < pidls.size(); ++i)
                children.push_back(::ILFindLastID(pidls.at(i)));
            hr = parent->GetUIObjectOf(hwnd, static_cast<UINT>(children.size()), children.data(),
                                       IID_IContextMenu, nullptr,
                                       reinterpret_cast<void **>(contextMenu.put()));
        }
    }
    if (!contextMenu) {
        ComPtr<IShellFolder> desktop;
        hr = ::SHGetDesktopFolder(desktop.put());
        if (SUCCEEDED(hr) && desktop) {
            std::vector<PCUITEMID_CHILD> items;
            items.reserve(pidls.size());
            for (std::size_t i = 0; i < pidls.size(); ++i) {
                // 桌面 IShellFolder 将完整绝对 PIDL 作为 child PIDL 传入（实测可生成跨父目录多选菜单）
                items.push_back(reinterpret_cast<PCUITEMID_CHILD>(pidls.at(i)));
            }
            hr = desktop->GetUIObjectOf(hwnd, static_cast<UINT>(items.size()), items.data(),
                                        IID_IContextMenu, nullptr,
                                        reinterpret_cast<void **>(contextMenu.put()));
        }
    }
    return SUCCEEDED(hr) && contextMenu;
}

} // namespace

bool ShellContextMenu::show(QWindow *owner, const QStringList &paths)
{
    // Windows 原生资源管理器右键菜单：解析存在路径 PIDL → 创建 IContextMenu →
    // QueryContextMenu → TrackPopupMenuEx（期间转发菜单消息）→ 按光标位置返回的 command 调用 InvokeCommand；
    // 使用原生 GetCursorPos 定位（物理像素，不依赖 QML 逻辑坐标），全程无 QML Timer/动画
    if (!owner || paths.isEmpty())
        return false;
    const WId windowId = owner->winId();
    if (windowId == 0)
        return false;
    const HWND hwnd = reinterpret_cast<HWND>(windowId);

    const ComInitializer com;
    if (!com.usable())
        return false;

    PidlList pidls;
    for (const QString &raw : paths) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty())
            continue;
        const QFileInfo info(trimmed);
        if (!info.exists() || (!info.isFile() && !info.isDir()))
            continue;
        const QString nativePath = QDir::toNativeSeparators(info.absoluteFilePath());
        if (nativePath.isEmpty())
            continue;
        PIDLIST_ABSOLUTE pidl = nullptr;
        const HRESULT hr = ::SHParseDisplayName(
            reinterpret_cast<LPCWSTR>(nativePath.utf16()), nullptr, &pidl, 0, nullptr);
        if (FAILED(hr) || !pidl) {
            if (pidl)
                ::CoTaskMemFree(pidl);
            continue;
        }
        pidls.append(pidl);
    }
    if (pidls.isEmpty())
        return false;

    ComPtr<IContextMenu> contextMenu;
    if (!createContextMenu(hwnd, pidls, contextMenu))
        return false;

    MenuHandle menu;
    if (!menu)
        return false;
    const HRESULT queryResult = contextMenu->QueryContextMenu(
        menu.get(), 0, kIdCmdFirst, kIdCmdLast, CMF_NORMAL | CMF_EXPLORE);
    if (FAILED(queryResult) || ::GetMenuItemCount(menu.get()) <= 0)
        return false;

    // 查询扩展接口：优先 IContextMenu3::HandleMenuMsg2，否则回退 IContextMenu2::HandleMenuMsg
    ComPtr<IContextMenu3> menu3;
    ComPtr<IContextMenu2> menu2;
    if (FAILED(contextMenu->QueryInterface(IID_IContextMenu3,
                                           reinterpret_cast<void **>(menu3.put()))))
        menu3.reset();
    if (!menu3
        && FAILED(contextMenu->QueryInterface(IID_IContextMenu2,
                                              reinterpret_cast<void **>(menu2.put()))))
        menu2.reset();

    POINT cursorPos{};
    if (!::GetCursorPos(&cursorPos))
        return false;

    UINT command = 0;
    {
        MenuMessageFilter filter(hwnd, menu3.get(), menu2.get());
        QCoreApplication *app = QCoreApplication::instance();
        if (app)
            app->installNativeEventFilter(&filter);
        ::SetForegroundWindow(hwnd);
        command = static_cast<UINT>(::TrackPopupMenuEx(
            menu.get(), TPM_RETURNCMD | TPM_RIGHTBUTTON, cursorPos.x, cursorPos.y, hwnd,
            nullptr));
        // 通知前台窗口管理器菜单循环已结束（Explorer 菜单的标准收尾，避免焦点残留）
        ::PostMessageW(hwnd, WM_NULL, 0, 0);
        if (app)
            app->removeNativeEventFilter(&filter);
    }

    if (command == static_cast<UINT>(-1))
        return false;
    if (command == 0 || command < kIdCmdFirst || command >= kIdCmdLast)
        return true;

    const UINT offset = command - kIdCmdFirst;
    CMINVOKECOMMANDINFOEX info{};
    info.cbSize = sizeof(info);
    info.fMask = CMIC_MASK_UNICODE;
    info.hwnd = hwnd;
    info.lpVerb = MAKEINTRESOURCEA(offset);
    info.lpVerbW = MAKEINTRESOURCEW(offset);
    info.nShow = SW_SHOWNORMAL;
    const HRESULT invokeResult =
        contextMenu->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info));
    return SUCCEEDED(invokeResult);
}
