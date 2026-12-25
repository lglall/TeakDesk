// 覆盖主题解析：light/dark 与历史 system 回退 light
#include <QtTest>

#include "ThemeManager.h"

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    void resolvesModes();
    void legacySystemFallsBackToLight();
};

void TestTheme::resolvesModes()
{
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("light")), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("dark")), QStringLiteral("dark"));
}

void TestTheme::legacySystemFallsBackToLight()
{
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("system")), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("unknown")), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QString()), QStringLiteral("light"));
}

QTEST_GUILESS_MAIN(TestTheme)
#include "tst_theme.moc"
