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
