#pragma once

#include <QList>
#include <QString>

// 系统支持的文件“新建”类型（供主窗口空白区右键菜单使用）：
// Windows 枚举 HKCR 下带 ShellNew 子键的扩展名并取系统本地化类型名；
// macOS/Linux 无统一 ShellNew 注册表，降级返回空列表（菜单只保留“文件夹”）。
struct SystemNewType
{
    QString displayName;
    QString extension;
};

class SystemNewTypes
{
public:
    // 返回已按类型名排序（忽略大小写）的系统新建类型；扩展名不含前导点
    static QList<SystemNewType> available();
};
