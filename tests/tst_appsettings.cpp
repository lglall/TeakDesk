#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "AppSettings.h"

class TestAppSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultsWhenMissing();
    void setGetAndSignals();
    void invalidFileValuesFallBackToDefaults();
    void invalidSetterInputFallsBackToDefault();
    void persistsAcrossInstances();
};

void TestAppSettings::defaultsWhenMissing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));
    QCOMPARE(settings.themeMode(), QStringLiteral("system"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
}

void TestAppSettings::setGetAndSignals()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    QSignalSpy themeSpy(&settings, &AppSettings::themeModeChanged);
    QSignalSpy materialSpy(&settings, &AppSettings::materialChanged);
    QSignalSpy languageSpy(&settings, &AppSettings::languageChanged);

    settings.setThemeMode(QStringLiteral("dark"));
    settings.setMaterial(QStringLiteral("liquidGlass"));
    settings.setLanguage(QStringLiteral("zh_CN"));

    QCOMPARE(settings.themeMode(), QStringLiteral("dark"));
    QCOMPARE(settings.material(), QStringLiteral("liquidGlass"));
    QCOMPARE(settings.language(), QStringLiteral("zh_CN"));
    QCOMPARE(themeSpy.count(), 1);
    QCOMPARE(materialSpy.count(), 1);
    QCOMPARE(languageSpy.count(), 1);

    settings.setThemeMode(QStringLiteral("dark"));
    QCOMPARE(themeSpy.count(), 1);
}

void TestAppSettings::invalidFileValuesFallBackToDefaults()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[appearance]\nthemeMode=bogus\nmaterial=bogus\n[i18n]\nlanguage=bogus\n");
    file.close();

    AppSettings settings(path);
    QCOMPARE(settings.themeMode(), QStringLiteral("system"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
}

void TestAppSettings::invalidSetterInputFallsBackToDefault()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    settings.setThemeMode(QStringLiteral("dark"));
    settings.setThemeMode(QStringLiteral("bogus"));
    QCOMPARE(settings.themeMode(), QStringLiteral("system"));

    settings.setMaterial(QStringLiteral("bogus"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));

    settings.setLanguage(QStringLiteral("fr_FR"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
}

void TestAppSettings::persistsAcrossInstances()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    {
        AppSettings writer(path);
        writer.setThemeMode(QStringLiteral("light"));
        writer.setMaterial(QStringLiteral("frosted"));
        writer.setLanguage(QStringLiteral("en"));
    }
    AppSettings reader(path);
    QCOMPARE(reader.themeMode(), QStringLiteral("light"));
    QCOMPARE(reader.material(), QStringLiteral("frosted"));
    QCOMPARE(reader.language(), QStringLiteral("en"));
}

QTEST_GUILESS_MAIN(TestAppSettings)
#include "tst_appsettings.moc"
