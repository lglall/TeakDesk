#include "core/ShellContextMenu.h"

bool ShellContextMenu::show(QWindow *owner, const QStringList &paths)
{
    // Linux 暂使用共享 QMenu 降级菜单，保证三端行为一致与可编译
    return showFallback(owner, paths);
}
