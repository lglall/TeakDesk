#include <QtTest>

#include "MaterialBackend.h"

class TestMaterial : public QObject
{
    Q_OBJECT

private slots:
    void resolveMatrix();
    void unknownRequestedFallsBackToSolid();
    void legacyMaterialValuesFallBackToSolid();
};

namespace {

using EM = MaterialBackend::EffectiveMaterial;

int asInt(EM material)
{
    return static_cast<int>(material);
}

} // namespace

void TestMaterial::resolveMatrix()
{
    const MaterialBackend::Capabilities win10{true, true, false};
    const MaterialBackend::Capabilities win11{true, true, true};
    const MaterialBackend::Capabilities mac{true, true, false};
    const MaterialBackend::Capabilities linuxComp{false, true, false};
    const MaterialBackend::Capabilities linuxNoComp{false, false, false};

    const struct {
        const char *requested;
        EM win10;
        EM win11;
        EM mac;
        EM linuxComp;
        EM linuxNoComp;
    } rows[] = {
        {"solid", EM::Solid, EM::Solid, EM::Solid, EM::Solid, EM::Solid},
        {"acrylic", EM::Acrylic, EM::Acrylic, EM::Acrylic, EM::AcrylicDegraded, EM::Solid},
    };

    for (const auto &row : rows) {
        const QString requested = QString::fromLatin1(row.requested);
        QCOMPARE(asInt(MaterialBackend::resolveMaterial(requested, win10)), asInt(row.win10));
        QCOMPARE(asInt(MaterialBackend::resolveMaterial(requested, win11)), asInt(row.win11));
        QCOMPARE(asInt(MaterialBackend::resolveMaterial(requested, mac)), asInt(row.mac));
        QCOMPARE(asInt(MaterialBackend::resolveMaterial(requested, linuxComp)), asInt(row.linuxComp));
        QCOMPARE(asInt(MaterialBackend::resolveMaterial(requested, linuxNoComp)), asInt(row.linuxNoComp));
    }
}

void TestMaterial::unknownRequestedFallsBackToSolid()
{
    const MaterialBackend::Capabilities mac{true, true, false};
    QCOMPARE(asInt(MaterialBackend::resolveMaterial(QStringLiteral("unknown"), mac)), asInt(EM::Solid));
}

void TestMaterial::legacyMaterialValuesFallBackToSolid()
{
    const MaterialBackend::Capabilities win10{true, true, false};
    QCOMPARE(asInt(MaterialBackend::resolveMaterial(QStringLiteral("transparent"), win10)), asInt(EM::Solid));
    QCOMPARE(asInt(MaterialBackend::resolveMaterial(QStringLiteral("frosted"), win10)), asInt(EM::Solid));
    QCOMPARE(asInt(MaterialBackend::resolveMaterial(QStringLiteral("liquidGlass"), win10)), asInt(EM::Solid));
}

QTEST_GUILESS_MAIN(TestMaterial)
#include "tst_material.moc"
