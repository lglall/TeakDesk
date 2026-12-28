#pragma once

#include <QStringList>

class QWindow;

// 系统右键菜单统一入口：show 由平台层实现（Windows 原生资源管理器菜单，macOS/Linux 降级 QMenu）；
// showFallback 提供共享 QMenu 降级菜单（打开 / 在文件夹中显示 / 复制路径）。
// 所有路径均应为已校验的本地绝对路径；不新增 QML 菜单、定时器或动画。
class ShellContextMenu
{
public:
    // 显示系统右键菜单；owner 为菜单归属窗口（Windows 用于原生 HWND 与消息转发），
    // paths 为空或菜单无法显示时返回 false；用户取消菜单视为显示成功（无动作）。
    static bool show(QWindow *owner, const QStringList &paths);
    // 平台无关的共享降级菜单（macOS/Linux 使用）；仅保留存在路径，无路径返回 false
    static bool showFallback(QWindow *owner, const QStringList &paths);
};
