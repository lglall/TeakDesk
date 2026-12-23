#pragma once

#include <QObject>

class AppSettings;

class AutoStartManager : public QObject
{
    Q_OBJECT

public:
    explicit AutoStartManager(AppSettings *settings, QObject *parent = nullptr);

private:
    void apply();

    AppSettings *m_settings = nullptr;
};
