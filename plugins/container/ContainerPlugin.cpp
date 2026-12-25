#include "ContainerPlugin.h"

QString ContainerPlugin::pluginId() const
{
    return QStringLiteral("container");
}

QString ContainerPlugin::displayName() const
{
    return tr("Container");
}

QString ContainerPlugin::description() const
{
    return tr("Groups widgets and arranges them automatically.");
}

QUrl ContainerPlugin::widgetSource() const
{
    return QUrl(QStringLiteral("qrc:/teakdesk-plugins/container/ContainerWidget.qml"));
}

bool ContainerPlugin::titleBarVisible(qreal width, qreal height) const
{
    // 容器始终需要标题栏作为拖动条与折叠入口
    Q_UNUSED(width)
    Q_UNUSED(height)
    return true;
}

bool ContainerPlugin::backgroundVisible() const
{
    // 容器保留分组卡片背景
    return true;
}

bool ContainerPlugin::usesFileIcon() const
{
    return false;
}
