#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QtPlugin>

class TeakDeskPlugin
{
public:
    virtual ~TeakDeskPlugin() = default;
    virtual QString pluginId() const = 0;
    virtual QString displayName() const = 0;
    virtual QString description() const = 0;
    virtual QUrl widgetSource() const = 0;
};

#define TeakDeskPlugin_iid "com.teakdesk.TeakDeskPlugin/1.0"
Q_DECLARE_INTERFACE(TeakDeskPlugin, TeakDeskPlugin_iid)
