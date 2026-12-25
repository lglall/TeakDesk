#include "FilePlugin.h"

QString FilePlugin::pluginId() const
{
    return QStringLiteral("file");
}

QString FilePlugin::displayName() const
{
    return tr("File");
}

QString FilePlugin::description() const
{
    return tr("Placeholder for a file shortcut.");
}

QUrl FilePlugin::widgetSource() const
{
    return QUrl(QStringLiteral("qrc:/teakdesk-plugins/file/FileWidget.qml"));
}

bool FilePlugin::titleBarVisible(qreal width, qreal height) const
{
    // 文件快捷方式只需图标与名称，任何尺寸都不显示标题栏
    Q_UNUSED(width)
    Q_UNUSED(height)
    return false;
}

bool FilePlugin::backgroundVisible() const
{
    // 文件快捷方式不绘制宿主卡片背景，仅显示系统图标与真实文件名
    return false;
}

bool FilePlugin::usesFileIcon() const
{
    return true;
}
