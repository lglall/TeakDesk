#include "core/Taskbar.h"

#include <QtGlobal>
#include <QWindow>

// macOS 降级：保留 Qt 窗口标志与平台默认任务栏/Dock 行为
void Taskbar::hideIcon(QWindow *window)
{
    Q_UNUSED(window)
}
