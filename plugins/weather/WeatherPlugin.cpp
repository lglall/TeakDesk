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

bool WeatherPlugin::titleBarVisible(qreal width, qreal height) const
{
    // 小组件始终显示通用标题栏
    Q_UNUSED(width)
    Q_UNUSED(height)
    return true;
}

bool WeatherPlugin::backgroundVisible() const
{
    // 小组件保留卡片背景色与边框
    return true;
}

bool WeatherPlugin::usesFileIcon() const
{
    return false;
}
