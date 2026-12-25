// 覆盖 AppSettings 默认值、信号、历史值兼容回退（材质/主题/文件路径）与写盘恢复
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

#include "AppSettings.h"

class TestAppSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultsWhenMissing();
    void setGetAndSignals();
    void invalidFileValuesFallBackToDefaults();
    void legacyAcrylicFileValueMapsToFrosted();
    void invalidSetterInputFallsBackToDefault();
    void backgroundImageAcceptsUrlAndPath();
    void persistsAcrossInstances();
};

void TestAppSettings::defaultsWhenMissing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));
    QCOMPARE(settings.themeMode(), QStringLiteral("light"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    QCOMPARE(settings.effect(), QStringLiteral("none"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
    QCOMPARE(settings.backgroundImage(), QString());
    QCOMPARE(settings.backgroundImageUrl(), QUrl());
    QCOMPARE(settings.autoStart(), false);
}

void TestAppSettings::setGetAndSignals()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    const QString imagePath = dir.filePath(QStringLiteral("bg.png"));

    QSignalSpy themeSpy(&settings, &AppSettings::themeModeChanged);
    QSignalSpy materialSpy(&settings, &AppSettings::materialChanged);
    QSignalSpy effectSpy(&settings, &AppSettings::effectChanged);
    QSignalSpy languageSpy(&settings, &AppSettings::languageChanged);
    QSignalSpy imageSpy(&settings, &AppSettings::backgroundImageChanged);
    QSignalSpy autoStartSpy(&settings, &AppSettings::autoStartChanged);

    settings.setThemeMode(QStringLiteral("dark"));
    settings.setMaterial(QStringLiteral("frosted"));
    settings.setEffect(QStringLiteral("aurora"));
    settings.setLanguage(QStringLiteral("zh_CN"));
    settings.setBackgroundImage(imagePath);
    settings.setAutoStart(true);

    QCOMPARE(settings.themeMode(), QStringLiteral("dark"));
    QCOMPARE(settings.material(), QStringLiteral("frosted"));
    QCOMPARE(settings.effect(), QStringLiteral("aurora"));
    QCOMPARE(settings.language(), QStringLiteral("zh_CN"));
    QCOMPARE(settings.backgroundImage(), imagePath);
    QCOMPARE(settings.backgroundImageUrl(), QUrl::fromLocalFile(imagePath));
    QCOMPARE(settings.autoStart(), true);
    QCOMPARE(themeSpy.count(), 1);
    QCOMPARE(materialSpy.count(), 1);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(languageSpy.count(), 1);
    QCOMPARE(imageSpy.count(), 1);
    QCOMPARE(autoStartSpy.count(), 1);

    settings.setThemeMode(QStringLiteral("dark"));
    settings.setMaterial(QStringLiteral("frosted"));
    settings.setEffect(QStringLiteral("aurora"));
    settings.setBackgroundImage(imagePath);
    settings.setAutoStart(true);
    QCOMPARE(themeSpy.count(), 1);
    QCOMPARE(materialSpy.count(), 1);
    QCOMPARE(effectSpy.count(), 1);
    QCOMPARE(imageSpy.count(), 1);
    QCOMPARE(autoStartSpy.count(), 1);
}

void TestAppSettings::invalidFileValuesFallBackToDefaults()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[appearance]\nthemeMode=system\nmaterial=liquidGlass\neffect=disco\nbackgroundOpacity=0.4\n"
               "[i18n]\nlanguage=bogus\n[startup]\nautoStart=maybe\n");
    file.close();

    AppSettings settings(path);
    QCOMPARE(settings.themeMode(), QStringLiteral("light"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    QCOMPARE(settings.effect(), QStringLiteral("none"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
    QCOMPARE(settings.autoStart(), false);
}

void TestAppSettings::legacyAcrylicFileValueMapsToFrosted()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[appearance]\nmaterial=acrylic\n");
    file.close();

    AppSettings settings(path);
    QCOMPARE(settings.material(), QStringLiteral("frosted"));
}

void TestAppSettings::invalidSetterInputFallsBackToDefault()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    settings.setThemeMode(QStringLiteral("dark"));
    settings.setThemeMode(QStringLiteral("system"));
    QCOMPARE(settings.themeMode(), QStringLiteral("light"));

    settings.setMaterial(QStringLiteral("frosted"));
    QCOMPARE(settings.material(), QStringLiteral("frosted"));
    settings.setMaterial(QStringLiteral("acrylic"));
    QCOMPARE(settings.material(), QStringLiteral("frosted"));
    settings.setMaterial(QStringLiteral("transparent"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    settings.setMaterial(QStringLiteral("liquidGlass"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    settings.setMaterial(QStringLiteral("bogus"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));

    settings.setEffect(QStringLiteral("starlight"));
    QCOMPARE(settings.effect(), QStringLiteral("starlight"));
    settings.setEffect(QStringLiteral("shimmer"));
    QCOMPARE(settings.effect(), QStringLiteral("none"));
    settings.setEffect(QStringLiteral("disco"));
    QCOMPARE(settings.effect(), QStringLiteral("none"));
    settings.setEffect(QStringLiteral("aurora"));
    QCOMPARE(settings.effect(), QStringLiteral("aurora"));

    settings.setLanguage(QStringLiteral("fr_FR"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
}

void TestAppSettings::backgroundImageAcceptsUrlAndPath()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    const QString imagePath = dir.filePath(QStringLiteral("bg image.png"));
    settings.setBackgroundImage(QUrl::fromLocalFile(imagePath).toString());
    QCOMPARE(settings.backgroundImage(), imagePath);

    settings.setBackgroundImage(QStringLiteral("  ") + imagePath + QStringLiteral("  "));
    QCOMPARE(settings.backgroundImage(), imagePath);

    settings.setBackgroundImage(QString());
    QCOMPARE(settings.backgroundImage(), QString());
    QCOMPARE(settings.backgroundImageUrl(), QUrl());
}

void TestAppSettings::persistsAcrossInstances()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    const QString imagePath = dir.filePath(QStringLiteral("bg.png"));
    {
        AppSettings writer(path);
        writer.setThemeMode(QStringLiteral("dark"));
        writer.setMaterial(QStringLiteral("frosted"));
        writer.setEffect(QStringLiteral("starlight"));
        writer.setLanguage(QStringLiteral("en"));
        writer.setBackgroundImage(imagePath);
        writer.setAutoStart(true);
    }
    AppSettings reader(path);
    QCOMPARE(reader.themeMode(), QStringLiteral("dark"));
    QCOMPARE(reader.material(), QStringLiteral("frosted"));
    QCOMPARE(reader.effect(), QStringLiteral("starlight"));
    QCOMPARE(reader.language(), QStringLiteral("en"));
    QCOMPARE(reader.backgroundImage(), imagePath);
    QCOMPARE(reader.autoStart(), true);
}

QTEST_GUILESS_MAIN(TestAppSettings)
#include "tst_appsettings.moc"
