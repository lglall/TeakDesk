#include "DeskSDK.h"

DeskSDK *DeskSDK::s_instance = nullptr;

DeskSDK::DeskSDK(QObject *parent, AppSettings *settings)
    : QObject(parent)
    , m_sys(new DeskSdkSys(this, settings))
    , m_file(new DeskSdkFile(this))
    , m_net(new DeskSdkNet(this))
    , m_db(new DeskSdkDb(this))
{
    s_instance = this;
}

DeskSDK::~DeskSDK()
{
    if (s_instance == this)
        s_instance = nullptr;
}

DeskSDK *DeskSDK::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

DeskSdkSys *DeskSDK::sys() const
{
    return m_sys;
}

DeskSdkFile *DeskSDK::file() const
{
    return m_file;
}

DeskSdkNet *DeskSDK::net() const
{
    return m_net;
}

DeskSdkDb *DeskSDK::db() const
{
    return m_db;
}
