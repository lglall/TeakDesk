#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;
class QWindow;

class MaterialBackend : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString effectiveMaterial READ effectiveMaterialString NOTIFY effectiveMaterialChanged)
    Q_PROPERTY(bool degraded READ degraded NOTIFY effectiveMaterialChanged)

public:
    enum class EffectiveMaterial {
        Solid,
        Transparent,
        Frosted,
        FrostedDegraded,
        LiquidGlass,
        LiquidGlassDegraded,
    };
    Q_ENUM(EffectiveMaterial)

    struct Capabilities {
        bool nativeBlur = false;
        bool compositing = true;
        bool win11Backdrop = false;
    };

    explicit MaterialBackend(QObject *parent = nullptr);
    ~MaterialBackend() override;

    static MaterialBackend *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static MaterialBackend *instantiate(QObject *parent = nullptr);

    static EffectiveMaterial resolveMaterial(const QString &requested, const Capabilities &capabilities);
    static QString toString(EffectiveMaterial material);

    virtual Capabilities capabilities() const = 0;
    virtual void applyToWindow(QWindow *window, const QString &theme) = 0;
    virtual void detachWindow(QWindow *window);

    void setRequestedMaterial(const QString &material);
    EffectiveMaterial effectiveMaterial() const;
    QString effectiveMaterialString() const;
    bool degraded() const;

signals:
    void effectiveMaterialChanged();

private:
    static EffectiveMaterial expectedMaterial(const QString &requested);

    QString m_requested = QStringLiteral("solid");
    EffectiveMaterial m_effective = EffectiveMaterial::Solid;

    static MaterialBackend *s_instance;
};
