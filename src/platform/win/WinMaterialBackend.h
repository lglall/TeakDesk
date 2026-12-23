#pragma once

#include "core/MaterialBackend.h"

class WinMaterialBackend final : public MaterialBackend
{
    Q_OBJECT

public:
    explicit WinMaterialBackend(QObject *parent = nullptr);

    Capabilities capabilities() const override;
    void applyToWindow(QWindow *window, const QString &theme, EffectiveMaterial material) override;
};
