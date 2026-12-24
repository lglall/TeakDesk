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
