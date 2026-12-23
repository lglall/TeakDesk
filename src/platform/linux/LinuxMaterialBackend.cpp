#include "LinuxMaterialBackend.h"

#include <QGuiApplication>

LinuxMaterialBackend::LinuxMaterialBackend(QObject *parent)
    : MaterialBackend(parent)
{
}

MaterialBackend::Capabilities LinuxMaterialBackend::capabilities() const
{
    // Linux 无通用原生背景模糊协议；合成器可用性以平台插件为准（offscreen/minimal 视为无合成器）
    const QString platform = QGuiApplication::platformName();
    const bool compositing = platform != QLatin1String("offscreen") && platform != QLatin1String("minimal");
    return Capabilities{false, compositing, false};
}

void LinuxMaterialBackend::applyToWindow(QWindow *window, const QString &theme, EffectiveMaterial material)
{
    // 降级材质完全由 QML 材质层呈现，无原生调用
    Q_UNUSED(window)
    Q_UNUSED(theme)
    Q_UNUSED(material)
}
