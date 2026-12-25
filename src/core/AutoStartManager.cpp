#include "AutoStartManager.h"

#include "AppSettings.h"
#include "AutoStart.h"
#include "Logging.h"

AutoStartManager::AutoStartManager(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(m_settings, &AppSettings::autoStartChanged, this, &AutoStartManager::apply);
    apply();
}

void AutoStartManager::apply()
{
    // 平台层只负责注册/注销，失败仅记录告警，不阻断应用启动
    if (!AutoStart::setEnabled(m_settings->autoStart()))
        qCWarning(lcCore) << "Failed to update auto-start registration";
}
