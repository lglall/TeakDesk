#pragma once

#include "core/MaterialBackend.h"

class LinuxMaterialBackend final : public MaterialBackend
{
    Q_OBJECT

public:
    explicit LinuxMaterialBackend(QObject *parent = nullptr);

    Capabilities capabilities() const override;
    void applyToWindow(QWindow *window, const QString &theme, EffectiveMaterial material) override;
};
