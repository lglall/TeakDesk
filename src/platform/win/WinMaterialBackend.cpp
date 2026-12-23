#include "WinMaterialBackend.h"

#include <QOperatingSystemVersion>
#include <QWindow>

#include <windows.h>
#include <dwmapi.h>

namespace {

// Win10 1803+ 未公开接口：SetWindowCompositionAttribute
constexpr DWORD kAccentDisabled = 0;
constexpr DWORD kAccentEnableBlurBehind = 3;
constexpr DWORD kWindowCompositionAccentPolicy = 19;

// Win11 22H2+ 公开接口
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaSystemBackdropType = 38;
constexpr DWORD kBackdropNone = 1;
constexpr DWORD kBackdropTransientWindow = 3; // Acrylic

struct AccentPolicy {
    DWORD accentState;
    DWORD accentFlags;
    DWORD gradientColor; // AABBGGRR
    DWORD animationId;
};

struct WindowCompositionAttribData {
    DWORD attrib;
    PVOID data;
    SIZE_T size;
};

using SetWindowCompositionAttributeFn = BOOL(WINAPI *)(HWND, WindowCompositionAttribData *);

SetWindowCompositionAttributeFn setWindowCompositionAttributeFn()
{
    static const auto fn = reinterpret_cast<SetWindowCompositionAttributeFn>(
        ::GetProcAddress(::GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
    return fn;
}

bool isWin11BackdropAvailable()
{
    return QOperatingSystemVersion::current()
           >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 22621);
}

void applyBlurBehind(HWND hwnd, bool enabled)
{
    const auto fn = setWindowCompositionAttributeFn();
    if (!fn)
        return;

    AccentPolicy policy{};
    policy.accentState = enabled ? kAccentEnableBlurBehind : kAccentDisabled;
    // 极低 alpha 仅用于启用 Win10 BlurBehind；着色与透明度由 QML 材质层负责
    policy.gradientColor = enabled ? 0x01000000u : 0u;

    WindowCompositionAttribData data{kWindowCompositionAccentPolicy, &policy, sizeof(policy)};
    fn(hwnd, &data);
}

void applyWin11Backdrop(HWND hwnd, bool enabled, bool dark)
{
    const BOOL darkMode = dark ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hwnd, kDwmwaUseImmersiveDarkMode, &darkMode, sizeof(darkMode));

    const DWORD backdrop = enabled ? kBackdropTransientWindow : kBackdropNone;
    ::DwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &backdrop, sizeof(backdrop));
}

} // namespace

WinMaterialBackend::WinMaterialBackend(QObject *parent)
    : MaterialBackend(parent)
{
}

MaterialBackend::Capabilities WinMaterialBackend::capabilities() const
{
    return Capabilities{true, true, isWin11BackdropAvailable()};
}

void WinMaterialBackend::applyToWindow(QWindow *window, const QString &theme)
{
    if (!window)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;

    const EffectiveMaterial current = effectiveMaterial();
    const bool wantsBlur = current == EffectiveMaterial::Frosted || current == EffectiveMaterial::LiquidGlass;
    const bool dark = theme == QLatin1String("dark");

    if (isWin11BackdropAvailable()) {
        applyWin11Backdrop(hwnd, wantsBlur, dark);
        return;
    }
    applyBlurBehind(hwnd, wantsBlur);
}
