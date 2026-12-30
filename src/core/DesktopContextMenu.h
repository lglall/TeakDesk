#pragma once

#include "SystemNewTypes.h"

#include <QList>
#include <QString>

class QWindow;

// 主窗口空白区右键菜单结果：菜单项（刷新 / 新建 ▸ / 设置）与新建类型的扩展名/显示名
struct DesktopContextMenuResult
{
    enum class Action {
        None,
        Refresh,
        NewFolder,
        NewFile,
        Settings,
    };

    Action action = Action::None;
    QString extension;
    QString displayName;
};

// 主窗口空白区自定义右键菜单：使用宿主 C++ QMenu（不引入 QML 菜单、Timer 或动画），
// 菜单项为 刷新、新建 ▸（文件夹 + 系统支持的新建类型）、设置。
class DesktopContextMenu
{
public:
    // 在光标位置弹出菜单并返回所选动作；owner 保留给窗口归属语义（当前 QMenu 无父窗口亦可在光标处弹出）
    static DesktopContextMenuResult show(QWindow *owner, const QList<SystemNewType> &newTypes);
};
