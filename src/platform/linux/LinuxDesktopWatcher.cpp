#include "core/DesktopWatcher.h"

// Linux 等无安全全局输入监听能力的平台降级为空操作：保持接口可用与三端可编译
DesktopWatcher::DesktopWatcher(QObject *parent)
    : QObject(parent)
{
}

DesktopWatcher::~DesktopWatcher()
{
    setEnabled(false);
}

void DesktopWatcher::setEnabled(bool enabled)
{
    m_enabled = enabled;
}
