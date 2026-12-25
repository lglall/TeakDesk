#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QtPlugin>

// 宿主与插件动态库共享的纯虚接口；只依赖 Qt Core，插件与宿主各自实现对应版本
class TeakDeskPlugin
{
public:
    virtual ~TeakDeskPlugin() = default;
    virtual QString pluginId() const = 0;
    virtual QString displayName() const = 0;
    virtual QString description() const = 0;
    virtual QUrl widgetSource() const = 0;
    // 由插件按当前原始尺寸决定宿主是否绘制标题栏；宿主不得硬编码具体插件规则
    virtual bool titleBarVisible(qreal width, qreal height) const = 0;
    // 宿主是否绘制卡片底色与静止边框；文件/文件夹返回 false 以仅显示图标与名称
    virtual bool backgroundVisible() const = 0;
    // 是否按持久化 path 显示真实文件名与系统图标（由宿主 DesktopLayout/FileIconProvider 解析）
    virtual bool usesFileIcon() const = 0;
};

// 接口 IID 含版本号：接口增删纯虚函数时同步升级，避免加载旧版插件库
#define TeakDeskPlugin_iid "com.teakdesk.TeakDeskPlugin/1.2"
Q_DECLARE_INTERFACE(TeakDeskPlugin, TeakDeskPlugin_iid)
