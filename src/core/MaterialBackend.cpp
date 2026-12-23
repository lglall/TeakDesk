#include "MaterialBackend.h"

#include <QWindow>

#if defined(Q_OS_WIN)
#include "platform/win/WinMaterialBackend.h"
#elif defined(Q_OS_MACOS)
#include "platform/mac/MacMaterialBackend.h"
#else
#include "platform/linux/LinuxMaterialBackend.h"
#endif

MaterialBackend *MaterialBackend::s_instance = nullptr;

MaterialBackend *MaterialBackend::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

MaterialBackend *MaterialBackend::instantiate(QObject *parent)
{
#if defined(Q_OS_WIN)
    return new WinMaterialBackend(parent);
#elif defined(Q_OS_MACOS)
    return new MacMaterialBackend(parent);
#else
    return new LinuxMaterialBackend(parent);
#endif
}

MaterialBackend::MaterialBackend(QObject *parent)
    : QObject(parent)
{
    s_instance = this;
}

MaterialBackend::~MaterialBackend()
{
    if (s_instance == this)
        s_instance = nullptr;
}

MaterialBackend::EffectiveMaterial MaterialBackend::expectedMaterial(const QString &requested)
{
    if (requested == QLatin1String("transparent"))
        return EffectiveMaterial::Transparent;
    if (requested == QLatin1String("frosted"))
        return EffectiveMaterial::Frosted;
    if (requested == QLatin1String("liquidGlass"))
        return EffectiveMaterial::LiquidGlass;
    return EffectiveMaterial::Solid;
}

MaterialBackend::EffectiveMaterial MaterialBackend::resolveMaterial(const QString &requested,
                                                                    const Capabilities &capabilities)
{
    if (requested == QLatin1String("transparent"))
        return capabilities.compositing ? EffectiveMaterial::Transparent : EffectiveMaterial::Solid;

    if (requested == QLatin1String("frosted")) {
        if (!capabilities.compositing)
            return EffectiveMaterial::Solid;
        return capabilities.nativeBlur ? EffectiveMaterial::Frosted : EffectiveMaterial::FrostedDegraded;
    }

    if (requested == QLatin1String("liquidGlass")) {
        if (!capabilities.compositing)
            return EffectiveMaterial::Solid;
        return capabilities.nativeBlur ? EffectiveMaterial::LiquidGlass : EffectiveMaterial::LiquidGlassDegraded;
    }

    return EffectiveMaterial::Solid;
}

QString MaterialBackend::toString(EffectiveMaterial material)
{
    switch (material) {
    case EffectiveMaterial::Transparent:
        return QStringLiteral("transparent");
    case EffectiveMaterial::Frosted:
        return QStringLiteral("frosted");
    case EffectiveMaterial::FrostedDegraded:
        return QStringLiteral("frostedDegraded");
    case EffectiveMaterial::LiquidGlass:
        return QStringLiteral("liquidGlass");
    case EffectiveMaterial::LiquidGlassDegraded:
        return QStringLiteral("liquidGlassDegraded");
    case EffectiveMaterial::Solid:
        break;
    }
    return QStringLiteral("solid");
}

void MaterialBackend::detachWindow(QWindow *window)
{
    Q_UNUSED(window)
}

void MaterialBackend::setRequestedMaterial(const QString &material)
{
    const EffectiveMaterial next = resolveMaterial(material, capabilities());
    if (m_requested == material && m_effective == next)
        return;
    m_requested = material;
    m_effective = next;
    emit effectiveMaterialChanged();
}

MaterialBackend::EffectiveMaterial MaterialBackend::effectiveMaterial() const
{
    return m_effective;
}

QString MaterialBackend::effectiveMaterialString() const
{
    return toString(m_effective);
}

bool MaterialBackend::degraded() const
{
    return m_effective != expectedMaterial(m_requested);
}
