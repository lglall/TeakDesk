#include "FolderPlugin.h"

namespace {
constexpr qreal kCompactSize = 96.0;
}

QString FolderPlugin::pluginId() const
{
    return QStringLiteral("folder");
}

QString FolderPlugin::displayName() const
{
    return tr("Folder");
}

QString FolderPlugin::description() const
{
    return tr("Placeholder for a folder shortcut.");
}

QUrl FolderPlugin::widgetSource() const
{
    return QUrl(QStringLiteral("qrc:/teakdesk-plugins/folder/FolderWidget.qml"));
}

bool FolderPlugin::titleBarVisible(qreal width, qreal height) const
{
    // 与 plugin.json 的默认/最小尺寸 96×96 对应：图标态无标题栏，任一方向拉大进入列表态后显示。
    return width > kCompactSize || height > kCompactSize;
}

bool FolderPlugin::backgroundVisible() const
{
    // 文件夹快捷方式不绘制宿主卡片背景，仅显示系统图标与真实文件夹名
    return false;
}

bool FolderPlugin::usesFileIcon() const
{
    return true;
}
