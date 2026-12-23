#include <QtTest>

#include "ThemeManager.h"

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    void fixedModesOverrideSystem();
    void followSystem();
};

void TestTheme::fixedModesOverrideSystem()
{
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("light"), Qt::ColorScheme::Dark), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("light"), Qt::ColorScheme::Light), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("dark"), Qt::ColorScheme::Light), QStringLiteral("dark"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("dark"), Qt::ColorScheme::Unknown), QStringLiteral("dark"));
}

void TestTheme::followSystem()
{
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("system"), Qt::ColorScheme::Dark), QStringLiteral("dark"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("system"), Qt::ColorScheme::Light), QStringLiteral("light"));
    QCOMPARE(ThemeManager::resolveTheme(QStringLiteral("system"), Qt::ColorScheme::Unknown), QStringLiteral("light"));
}

QTEST_GUILESS_MAIN(TestTheme)
#include "tst_theme.moc"
