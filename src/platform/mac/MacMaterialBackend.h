#pragma once

#include "core/MaterialBackend.h"

class MacMaterialBackend final : public MaterialBackend
{
    Q_OBJECT

public:
    explicit MacMaterialBackend(QObject *parent = nullptr);
    ~MacMaterialBackend() override;

    Capabilities capabilities() const override;
    void applyToWindow(QWindow *window, const QString &theme, EffectiveMaterial material) override;
    void detachWindow(QWindow *window) override;

private:
    QHash<QWindow *, void *> m_effectViews; // QWindow* -> NSVisualEffectView*
};
