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

bool ClockPlugin::titleBarVisible(qreal width, qreal height) const
{
    // 小组件始终显示通用标题栏（提供拖动、设置与折叠区域）
    Q_UNUSED(width)
    Q_UNUSED(height)
    return true;
}

bool ClockPlugin::backgroundVisible() const
{
    // 小组件保留卡片背景色与边框
    return true;
}

bool ClockPlugin::usesFileIcon() const
{
    return false;
}
