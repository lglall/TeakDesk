#include "core/DesktopLayer.h"

#include <QGuiApplication>
#include <QWindow>
#include <qpa/qplatformnativeinterface.h>

#include <xcb/xcb.h>

#include <cstdlib>
#include <cstring>

namespace {

xcb_connection_t *xcbConnection()
{
    // 复用 Qt xcb 插件的连接，避免另开 X 连接
    QPlatformNativeInterface *iface = QGuiApplication::platformNativeInterface();
    return iface ? static_cast<xcb_connection_t *>(iface->nativeResourceForIntegration("connection"))
                 : nullptr;
}

xcb_atom_t internAtom(xcb_connection_t *connection, const char *name)
{
    xcb_intern_atom_reply_t *reply =
        xcb_intern_atom_reply(connection, xcb_intern_atom(connection, 0, std::strlen(name), name),
                              nullptr);
    const xcb_atom_t atom = reply ? reply->atom : XCB_ATOM_NONE;
    free(reply);
    return atom;
}

void replaceAtomProperty(xcb_connection_t *connection, xcb_window_t window, xcb_atom_t property,
                         const xcb_atom_t *atoms, size_t count)
{
    xcb_change_property(connection, XCB_PROP_MODE_REPLACE, window, property, XCB_ATOM_ATOM, 32,
                        static_cast<uint32_t>(count), atoms);
}

} // namespace

void DesktopLayer::apply(QWindow *window)
{
    // Wayland 没有通用的桌面窗口类型协议（layer-shell 并非所有合成器支持），降级为普通底层窗口
    if (!window || QGuiApplication::platformName() != QLatin1String("xcb"))
        return;
    xcb_connection_t *connection = xcbConnection();
    const xcb_window_t wid = window ? static_cast<xcb_window_t>(window->winId()) : XCB_WINDOW_NONE;
    if (!connection || !wid)
        return;

    const xcb_atom_t windowType = internAtom(connection, "_NET_WM_WINDOW_TYPE");
    const xcb_atom_t desktopType = internAtom(connection, "_NET_WM_WINDOW_TYPE_DESKTOP");
    const xcb_atom_t wmState = internAtom(connection, "_NET_WM_STATE");
    const xcb_atom_t sticky = internAtom(connection, "_NET_WM_STATE_STICKY");
    const xcb_atom_t below = internAtom(connection, "_NET_WM_STATE_BELOW");
    if (windowType == XCB_ATOM_NONE || desktopType == XCB_ATOM_NONE || wmState == XCB_ATOM_NONE
        || sticky == XCB_ATOM_NONE || below == XCB_ATOM_NONE) {
        return;
    }

    // EWMH 桌面类型窗口：WM 固定将其压在最底层，且"显示桌面"不会隐藏它；STICKY 随所有工作区显示。
    // 须在映射前写入：WM 只在窗口首次映射时读取 _NET_WM_WINDOW_TYPE；
    // Qt 映射时会读取并合并（而非覆盖）已有 _NET_WM_STATE，因此这里的状态得以保留
    replaceAtomProperty(connection, wid, windowType, &desktopType, 1);
    const xcb_atom_t states[] = {sticky, below};
    replaceAtomProperty(connection, wid, wmState, states, 2);
    xcb_flush(connection);
}
