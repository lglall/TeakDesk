#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include "plugin/TeakDeskPlugin.h"

class ContainerPlugin : public QObject, public TeakDeskPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "com.teakdesk.TeakDeskPlugin/1.0" FILE "plugin.json")
    Q_INTERFACES(TeakDeskPlugin)

public:
    QString pluginId() const override;
    QString displayName() const override;
    QString description() const override;
    QUrl widgetSource() const override;
};
