#include "ClockPlugin.h"

QString ClockPlugin::pluginId() const
{
    return QStringLiteral("clock");
}

QString ClockPlugin::displayName() const
{
    return tr("Clock");
}

QString ClockPlugin::description() const
{
    return tr("Placeholder for a clock widget.");
}

QUrl ClockPlugin::widgetSource() const
{
    return QUrl(QStringLiteral("qrc:/teakdesk-plugins/clock/ClockWidget.qml"));
}
