#include "core/SystemNewTypes.h"

// Linux 没有统一的 ShellNew 注册表，降级返回空列表：主窗口空白区右键“新建”仅保留“文件夹”
QList<SystemNewType> SystemNewTypes::available()
{
    return {};
}
