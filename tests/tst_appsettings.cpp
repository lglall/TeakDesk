// 覆盖 AppSettings 默认值、信号、历史值兼容回退（材质/主题/文件路径）、时钟时区/自定义名称与写盘恢复
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrl>
#include <QtTest>

#include "AppSettings.h"
#include "TimeZoneCatalog.h"

namespace {

// 独立按系统当前 UTC 偏移计算默认规范 ID（不复用 TimeZoneCatalog，避免同源错误掩盖问题）
QString expectedDefaultZone()
{
    const QTimeZone zone = QTimeZone::systemTimeZone();
    if (!zone.isValid())
        return QStringLiteral("UTC");
    const int offset = zone.offsetFromUtc(QDateTime::currentDateTime());
    if (offset == 0 || offset % 900 != 0 || offset < -12 * 3600 || offset > 14 * 3600)
        return QStringLiteral("UTC");
    const int absSeconds = qAbs(offset);
    return QStringLiteral("UTC%1%2:%3")
        .arg(offset > 0 ? QLatin1Char('+') : QLatin1Char('-'))
        .arg(absSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((absSeconds % 3600) / 60, 2, 10, QLatin1Char('0'));
}

// 选一个与默认时区不同的目录规范 ID，保证追加用例与宿主环境无关
QString alternateValidZone()
{
    const QString defaultZone = expectedDefaultZone();
    const QStringList candidates = {
        QStringLiteral("UTC"),
        QStringLiteral("UTC+08:00"),
        QStringLiteral("UTC-08:00"),
        QStringLiteral("UTC+05:45"),
    };
    for (const QString &id : candidates) {
        if (id != defaultZone && TimeZoneCatalog::contains(id))
            return id;
    }
    return QString();
}

// 选一个未被排除的目录规范 ID，用于“未选中时区”用例
QString firstUnselectedCatalogZone(const QStringList &excluded)
{
    const QStringList candidates = {
        QStringLiteral("UTC"),
        QStringLiteral("UTC+08:00"),
        QStringLiteral("UTC-08:00"),
        QStringLiteral("UTC+05:45"),
        QStringLiteral("UTC+14:00"),
    };
    for (const QString &id : candidates) {
        if (!excluded.contains(id) && TimeZoneCatalog::contains(id))
            return id;
    }
    return QString();
}

} // namespace

class TestAppSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultsWhenMissing();
    void setGetAndSignals();
    void invalidFileValuesFallBackToDefaults();
    void legacyClockTimeZonesAndNamesMigrate();
    void legacyAcrylicFileValueMapsToFrosted();
    void invalidSetterInputFallsBackToDefault();
    void backgroundImageAcceptsUrlAndPath();
    void dataDirectorySetting();
    void clockStyleAndTimeZones();
    void clockTimeZoneNames();
    void invalidClockFileValuesFallBack();
    void invalidClockTimeZoneNamesFileValuesAreIgnored();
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
    QCOMPARE(settings.dataDirectory(), AppSettings::defaultDataDirectory());
    QVERIFY(!settings.dataDirectory().isEmpty());
    QCOMPARE(settings.clockStyle(), QStringLiteral("digital"));
    QCOMPARE(settings.clockTimeZones(), QStringList{expectedDefaultZone()});
    QVERIFY(settings.clockTimeZoneNames().isEmpty());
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
               "[i18n]\nlanguage=bogus\n[startup]\nautoStart=maybe\n"
               "[storage]\ndataDirectory=relative/data\n"
               "[clock]\nstyle=unknown\ntimeZones= , Invalid/Zone , UTC , UTC , Asia/Shanghai , \n");
    file.close();

    // 旧城市 ID 按当前偏移迁移为规范固定偏移，无效 ID 忽略，去重保序
    const QStringList expectedZones = {
        QStringLiteral("UTC"),
        QStringLiteral("UTC+08:00"),
    };
    AppSettings settings(path);
    QCOMPARE(settings.themeMode(), QStringLiteral("light"));
    QCOMPARE(settings.material(), QStringLiteral("solid"));
    QCOMPARE(settings.effect(), QStringLiteral("none"));
    QCOMPARE(settings.language(), QStringLiteral("system"));
    QCOMPARE(settings.autoStart(), false);
    QCOMPARE(settings.dataDirectory(), AppSettings::defaultDataDirectory());
    QCOMPARE(settings.clockStyle(), QStringLiteral("digital"));
    QCOMPARE(settings.clockTimeZones(), expectedZones);
}

void TestAppSettings::legacyClockTimeZonesAndNamesMigrate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    {
        // 旧配置含 IANA 城市、Etc/*、非规范固定偏移与无效项；名称映射同时含旧键与显式规范键
        QSettings ini(path, QSettings::IniFormat);
        ini.setValue(QStringLiteral("clock/timeZones"),
                     QStringLiteral("Asia/Shanghai,Africa/Abidjan,Etc/GMT-8,UTC+08:00,UTC+08:45,"
                                    "UTC-08:00,Invalid/Zone"));
        QJsonObject names;
        names.insert(QStringLiteral("Asia/Shanghai"), QStringLiteral("Shanghai"));
        names.insert(QStringLiteral("UTC+08:00"), QStringLiteral("Explicit"));
        names.insert(QStringLiteral("Africa/Abidjan"), QStringLiteral("  Abidjan  "));
        names.insert(QStringLiteral("Etc/GMT-8"), QStringLiteral("Etc"));
        names.insert(QStringLiteral("UTC+08:45"), QStringLiteral("Kathmandu"));
        names.insert(QStringLiteral("UTC-08:00"), QStringLiteral("   "));
        names.insert(QStringLiteral("Not/AZone"), QStringLiteral("Bad"));
        names.insert(QStringLiteral("UTC+14:00"), QStringLiteral("Unselected"));
        ini.setValue(QStringLiteral("clock/timeZoneNames"),
                     QString::fromUtf8(QJsonDocument(names).toJson(QJsonDocument::Compact)));
        ini.sync();
    }

    AppSettings settings(path);
    QCOMPARE(settings.clockTimeZones(),
             QStringList({QStringLiteral("UTC+08:00"), QStringLiteral("UTC"),
                          QStringLiteral("UTC+08:45"), QStringLiteral("UTC-08:00")}));
    // 显式规范键优先于迁移键；旧键迁移时 trim；空白/无效/未选时区忽略
    QCOMPARE(settings.clockTimeZoneNames().size(), 3);
    QCOMPARE(settings.clockTimeZoneNames().value(QStringLiteral("UTC+08:00")).toString(),
             QStringLiteral("Explicit"));
    QCOMPARE(settings.clockTimeZoneNames().value(QStringLiteral("UTC")).toString(),
             QStringLiteral("Abidjan"));
    QCOMPARE(settings.clockTimeZoneNames().value(QStringLiteral("UTC+08:45")).toString(),
             QStringLiteral("Kathmandu"));
    QVERIFY(!settings.clockTimeZoneNames().contains(QStringLiteral("Asia/Shanghai")));
    QVERIFY(!settings.clockTimeZoneNames().contains(QStringLiteral("UTC-08:00")));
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

    settings.setClockStyle(QStringLiteral("analog"));
    QCOMPARE(settings.clockStyle(), QStringLiteral("analog"));
    settings.setClockStyle(QStringLiteral("watch"));
    QCOMPARE(settings.clockStyle(), QStringLiteral("digital"));
}

void TestAppSettings::dataDirectorySetting()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    const QString customDir = dir.filePath(QStringLiteral("custom-data"));
    const QString expectedCustom = QDir::cleanPath(customDir);
    {
        AppSettings settings(path);
        QCOMPARE(settings.dataDirectory(), AppSettings::defaultDataDirectory());
        QCOMPARE(settings.defaultDataDirectoryValue(), AppSettings::defaultDataDirectory());
        QVERIFY(!settings.dataDirectory().isEmpty());

        QSignalSpy spy(&settings, &AppSettings::dataDirectoryChanged);
        // file:// URL 规范化为本地绝对路径并只发出一次信号
        settings.setDataDirectory(QUrl::fromLocalFile(customDir).toString());
        QCOMPARE(settings.dataDirectory(), expectedCustom);
        QCOMPARE(spy.count(), 1);
        settings.setDataDirectory(expectedCustom);
        QCOMPARE(spy.count(), 1);
        // 相对路径/空值回退默认；相同默认值不重复发信号
        settings.setDataDirectory(QStringLiteral("relative/data"));
        QCOMPARE(settings.dataDirectory(), AppSettings::defaultDataDirectory());
        QCOMPARE(spy.count(), 2);
        settings.setDataDirectory(QString());
        QCOMPARE(settings.dataDirectory(), AppSettings::defaultDataDirectory());
        QCOMPARE(spy.count(), 2);

        settings.setDataDirectory(customDir);
        QCOMPARE(settings.dataDirectory(), expectedCustom);
    }
    AppSettings reader(path);
    QCOMPARE(reader.dataDirectory(), expectedCustom);
}

void TestAppSettings::clockStyleAndTimeZones()
{
    QTemporaryDir dir;
    AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));

    const QString alternate = alternateValidZone();
    QVERIFY(!alternate.isEmpty());

    QSignalSpy styleSpy(&settings, &AppSettings::clockStyleChanged);
    QSignalSpy zonesSpy(&settings, &AppSettings::clockTimeZonesChanged);

    // 样式只在发生变化时发出信号
    settings.setClockStyle(QStringLiteral("analog"));
    QCOMPARE(settings.clockStyle(), QStringLiteral("analog"));
    QCOMPARE(styleSpy.count(), 1);
    settings.setClockStyle(QStringLiteral("analog"));
    QCOMPARE(styleSpy.count(), 1);

    // 选中：追加有效 ID；重复选中与目录外/非规范 ID 返回 false 且不发信号
    QVERIFY(settings.setClockTimeZoneSelected(alternate, true));
    QCOMPARE(settings.clockTimeZones(), QStringList({expectedDefaultZone(), alternate}));
    QCOMPARE(zonesSpy.count(), 1);
    QVERIFY(!settings.setClockTimeZoneSelected(alternate, true));
    QVERIFY(!settings.setClockTimeZoneSelected(QStringLiteral("Not/AZone"), true));
    QVERIFY(!settings.setClockTimeZoneSelected(QStringLiteral("   "), true));
    const QStringList rejectedIds = {
        QStringLiteral("Asia/Shanghai"),
        QStringLiteral("Etc/GMT-8"),
        QStringLiteral("UTC+00:00"),
        QStringLiteral("UTC+8:00"),
        QStringLiteral("UTC+08:10"),
        QStringLiteral("UTC+14:15"),
        QStringLiteral("UTC-12:15"),
    };
    for (const QString &id : rejectedIds)
        QVERIFY2(!settings.setClockTimeZoneSelected(id, true), qPrintable(id));
    QCOMPARE(settings.clockTimeZones(), QStringList({expectedDefaultZone(), alternate}));
    QCOMPARE(zonesSpy.count(), 1);

    // 目录内其它规范固定偏移（含 45 分钟档）可正常选中与取消
    QString extra = QStringLiteral("UTC+08:45");
    if (extra == expectedDefaultZone() || extra == alternate)
        extra = QStringLiteral("UTC-08:00");
    if (extra == expectedDefaultZone() || extra == alternate)
        extra = QStringLiteral("UTC+05:45");
    QVERIFY(settings.setClockTimeZoneSelected(extra, true));
    QCOMPARE(settings.clockTimeZones(), QStringList({expectedDefaultZone(), alternate, extra}));
    QCOMPARE(zonesSpy.count(), 2);
    QVERIFY(settings.setClockTimeZoneSelected(extra, false));
    QCOMPARE(settings.clockTimeZones(), QStringList({expectedDefaultZone(), alternate}));
    QCOMPARE(zonesSpy.count(), 3);

    // 取消非最后一项成功；重复取消返回 false
    QVERIFY(settings.setClockTimeZoneSelected(alternate, false));
    QCOMPARE(settings.clockTimeZones(), QStringList{expectedDefaultZone()});
    QCOMPARE(zonesSpy.count(), 4);
    QVERIFY(!settings.setClockTimeZoneSelected(alternate, false));

    // 仅剩最后一个时区时取消被拒绝，列表保持不变
    QVERIFY(!settings.setClockTimeZoneSelected(expectedDefaultZone(), false));
    QCOMPARE(settings.clockTimeZones(), QStringList{expectedDefaultZone()});
    QCOMPARE(zonesSpy.count(), 4);
}

void TestAppSettings::invalidClockFileValuesFallBack()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    // 全部时区均无效时回退系统本地时区
    file.write("[clock]\nstyle=analog\ntimeZones= , Invalid/Zone , \n");
    file.close();

    AppSettings settings(path);
    QCOMPARE(settings.clockStyle(), QStringLiteral("analog"));
    QCOMPARE(settings.clockTimeZones(), QStringList{expectedDefaultZone()});
}

void TestAppSettings::clockTimeZoneNames()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    AppSettings settings(path);

    const QString alternate = alternateValidZone();
    QVERIFY(!alternate.isEmpty());
    QVERIFY(settings.setClockTimeZoneSelected(alternate, true));

    QSignalSpy namesSpy(&settings, &AppSettings::clockTimeZoneNamesChanged);

    // 设置名称并 trim 空白；相同值不重复发信号
    QVERIFY(settings.setClockTimeZoneName(alternate, QStringLiteral("  Home  ")));
    QCOMPARE(settings.clockTimeZoneNames().value(alternate).toString(), QStringLiteral("Home"));
    QCOMPARE(namesSpy.count(), 1);
    QVERIFY(!settings.setClockTimeZoneName(alternate, QStringLiteral("Home")));
    QCOMPARE(namesSpy.count(), 1);

    // 覆盖为新名称
    QVERIFY(settings.setClockTimeZoneName(alternate, QStringLiteral("Office")));
    QCOMPARE(settings.clockTimeZoneNames().value(alternate).toString(), QStringLiteral("Office"));
    QCOMPARE(namesSpy.count(), 2);

    // 空名称删除映射并移除设置键；原本未设置时返回 false
    QVERIFY(settings.setClockTimeZoneName(alternate, QStringLiteral("   ")));
    QVERIFY(!settings.clockTimeZoneNames().contains(alternate));
    QCOMPARE(namesSpy.count(), 3);
    QVERIFY(!settings.setClockTimeZoneName(alternate, QString()));
    QVERIFY(!settings.setClockTimeZoneName(alternate, QStringLiteral(" ")));
    QCOMPARE(namesSpy.count(), 3);
    {
        QSettings ini(path, QSettings::IniFormat);
        QVERIFY(!ini.contains(QStringLiteral("clock/timeZoneNames")));
    }

    // 目录外/非规范 ID 与未选中时区均拒绝设置
    const QString unselected = firstUnselectedCatalogZone(settings.clockTimeZones());
    QVERIFY(!unselected.isEmpty());
    QVERIFY(!settings.setClockTimeZoneName(QStringLiteral("Not/AZone"), QStringLiteral("X")));
    QVERIFY(!settings.setClockTimeZoneName(QStringLiteral("Asia/Shanghai"), QStringLiteral("X")));
    QVERIFY(!settings.setClockTimeZoneName(QStringLiteral("UTC+00:00"), QStringLiteral("X")));
    QVERIFY(!settings.setClockTimeZoneName(QStringLiteral("   "), QStringLiteral("X")));
    QVERIFY(!settings.setClockTimeZoneName(unselected, QStringLiteral("X")));
    QCOMPARE(namesSpy.count(), 3);

    // 取消勾选时同步清理该时区的自定义名称
    QVERIFY(settings.setClockTimeZoneName(alternate, QStringLiteral("Home")));
    QCOMPARE(namesSpy.count(), 4);
    QVERIFY(settings.setClockTimeZoneSelected(alternate, false));
    QVERIFY(!settings.clockTimeZoneNames().contains(alternate));
    QCOMPARE(namesSpy.count(), 5);
    {
        QSettings ini(path, QSettings::IniFormat);
        QVERIFY(!ini.contains(QStringLiteral("clock/timeZoneNames")));
    }
}

void TestAppSettings::invalidClockTimeZoneNamesFileValuesAreIgnored()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("settings.ini"));
    const QString defaultZone = expectedDefaultZone();
    const QString alternate = alternateValidZone();
    QVERIFY(!alternate.isEmpty());
    const QString zonesValue = defaultZone + QLatin1Char(',') + alternate;

    auto writeNames = [&](const QString &value) {
        QSettings ini(path, QSettings::IniFormat);
        ini.setValue(QStringLiteral("clock/timeZones"), zonesValue);
        ini.setValue(QStringLiteral("clock/timeZoneNames"), value);
        ini.sync();
    };

    // 非法 JSON 忽略
    writeNames(QStringLiteral("{not valid json"));
    {
        AppSettings settings(path);
        QCOMPARE(settings.clockTimeZones(), QStringList({defaultZone, alternate}));
        QVERIFY(settings.clockTimeZoneNames().isEmpty());
    }

    // 非对象 JSON 忽略
    writeNames(QStringLiteral("[]"));
    {
        AppSettings settings(path);
        QVERIFY(settings.clockTimeZoneNames().isEmpty());
    }

    // 有效且已选的字符串名称保留并 trim；非字符串、未选时区、无效时区与空白名称忽略
    const QString unselected = firstUnselectedCatalogZone({defaultZone, alternate});
    QVERIFY(!unselected.isEmpty());

    QJsonObject names;
    names.insert(defaultZone, QStringLiteral("  Coordinated  "));
    names.insert(alternate, 123);
    names.insert(unselected, QStringLiteral("Unselected"));
    names.insert(QStringLiteral("Not/AZone"), QStringLiteral("Invalid"));
    writeNames(QString::fromUtf8(QJsonDocument(names).toJson(QJsonDocument::Compact)));
    {
        AppSettings settings(path);
        QCOMPARE(settings.clockTimeZoneNames().size(), 1);
        QCOMPARE(settings.clockTimeZoneNames().value(defaultZone).toString(),
                 QStringLiteral("Coordinated"));
        QVERIFY(!settings.clockTimeZoneNames().contains(alternate));
        QVERIFY(!settings.clockTimeZoneNames().contains(unselected));
        QVERIFY(!settings.clockTimeZoneNames().contains(QStringLiteral("Not/AZone")));
    }

    // 已选时区的空白名称忽略
    QJsonObject blankNames;
    blankNames.insert(defaultZone, QStringLiteral("   "));
    blankNames.insert(alternate, QStringLiteral("  Office  "));
    writeNames(QString::fromUtf8(QJsonDocument(blankNames).toJson(QJsonDocument::Compact)));
    {
        AppSettings settings(path);
        QCOMPARE(settings.clockTimeZoneNames().size(), 1);
        QVERIFY(!settings.clockTimeZoneNames().contains(defaultZone));
        QCOMPARE(settings.clockTimeZoneNames().value(alternate).toString(), QStringLiteral("Office"));
    }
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
    const QString dataDir = QDir(dir.filePath(QStringLiteral("custom-data"))).absolutePath();
    QStringList savedZones;
    const QString defaultZone = expectedDefaultZone();
    const QString otherZone = alternateValidZone();
    QVERIFY(!otherZone.isEmpty());
    {
        AppSettings writer(path);
        writer.setThemeMode(QStringLiteral("dark"));
        writer.setMaterial(QStringLiteral("frosted"));
        writer.setEffect(QStringLiteral("starlight"));
        writer.setLanguage(QStringLiteral("en"));
        writer.setBackgroundImage(imagePath);
        writer.setAutoStart(true);
        writer.setDataDirectory(dataDir);
        writer.setClockStyle(QStringLiteral("analog"));
        QVERIFY(writer.setClockTimeZoneSelected(otherZone, true));
        savedZones = writer.clockTimeZones();
        QVERIFY(savedZones.contains(defaultZone));
        QVERIFY(savedZones.contains(otherZone));
        QVERIFY(savedZones.size() >= 2);
        QVERIFY(writer.setClockTimeZoneName(defaultZone,
                                            QStringLiteral("  Coordinated Universal Time  ")));
        QVERIFY(writer.setClockTimeZoneName(otherZone, QStringLiteral("Shanghai Office")));
    }
    AppSettings reader(path);
    QCOMPARE(reader.themeMode(), QStringLiteral("dark"));
    QCOMPARE(reader.material(), QStringLiteral("frosted"));
    QCOMPARE(reader.effect(), QStringLiteral("starlight"));
    QCOMPARE(reader.language(), QStringLiteral("en"));
    QCOMPARE(reader.backgroundImage(), imagePath);
    QCOMPARE(reader.autoStart(), true);
    QCOMPARE(reader.dataDirectory(), QDir::cleanPath(dataDir));
    QCOMPARE(reader.clockStyle(), QStringLiteral("analog"));
    QCOMPARE(reader.clockTimeZones(), savedZones);
    QCOMPARE(reader.clockTimeZoneNames().size(), 2);
    QCOMPARE(reader.clockTimeZoneNames().value(defaultZone).toString(),
             QStringLiteral("Coordinated Universal Time"));
    QCOMPARE(reader.clockTimeZoneNames().value(otherZone).toString(), QStringLiteral("Shanghai Office"));
}

QTEST_GUILESS_MAIN(TestAppSettings)
#include "tst_appsettings.moc"
