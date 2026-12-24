#include "WeatherPlugin.h"

QString WeatherPlugin::pluginId() const
{
    return QStringLiteral("weather");
}

QString WeatherPlugin::displayName() const
{
    return tr("Weather");
}

QString WeatherPlugin::description() const
{
    return tr("Placeholder for a weather widget.");
}

QUrl WeatherPlugin::widgetSource() const
{
    return QUrl(QStringLiteral("qrc:/teakdesk-plugins/weather/WeatherWidget.qml"));
}
