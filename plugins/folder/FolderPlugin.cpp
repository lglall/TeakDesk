#include "FolderPlugin.h"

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
