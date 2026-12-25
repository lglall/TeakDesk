// 覆盖插件清单扫描、按需加载、翻译、标题栏可见性与外观/系统图标契约（file/folder/clock/weather/container）
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTranslator>
#include <QtTest>

#include "PluginRegistry.h"
#include "plugin/TeakDeskPlugin.h"

namespace {

QString testPluginDirectory()
{
    return QStringLiteral(TEAKDESK_TEST_PLUGIN_DIR);
}

class FakeTranslator : public QTranslator
{
public:
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override
    {
        Q_UNUSED(disambiguation)
        Q_UNUSED(n)
        if (qstrcmp(context, "WeatherPlugin") == 0) {
            if (qstrcmp(sourceText, "Weather") == 0)
                return QStringLiteral("天气");
            if (qstrcmp(sourceText, "Placeholder for a weather widget.") == 0)
                return QStringLiteral("天气小组件占位。");
        }
        return {};
    }
};

} // namespace

class TestPlugins : public QObject
{
    Q_OBJECT

private slots:
    void scanDoesNotLoad();
    void loadOnDemand();
    void unknownAndBroken();
    void localizationUsesTranslationContext();
};

void TestPlugins::scanDoesNotLoad()
{
    PluginRegistry registry(testPluginDirectory());
    QCOMPARE(registry.pluginIds(), QStringList({QStringLiteral("clock"),
                                               QStringLiteral("container"),
                                               QStringLiteral("file"),
                                               QStringLiteral("folder"),
                                               QStringLiteral("weather")}));
    QVERIFY(registry.loadedPluginIds().isEmpty());

    const PluginRegistry::PluginInfo *weather = registry.pluginInfo(QStringLiteral("weather"));
    QVERIFY(weather != nullptr);
    QCOMPARE(weather->name, QStringLiteral("Weather"));
    QCOMPARE(weather->description, QStringLiteral("Placeholder for a weather widget."));
    QCOMPARE(weather->translationContext, QStringLiteral("WeatherPlugin"));
    QCOMPARE(weather->width, 220.0);
    QCOMPARE(weather->height, 144.0);
    QVERIFY(weather->resizable);
    QCOMPARE(weather->minWidth, 180.0);
    QCOMPARE(weather->minHeight, 120.0);
    QCOMPARE(weather->maxWidth, 0.0);
    QCOMPARE(weather->maxHeight, 0.0);
    QVERIFY(!weather->isContainer);
    QVERIFY(QFileInfo::exists(weather->libraryPath));

    const PluginRegistry::PluginInfo *clock = registry.pluginInfo(QStringLiteral("clock"));
    QVERIFY(clock != nullptr);
    QCOMPARE(clock->width, 188.0);
    QCOMPARE(clock->height, 120.0);
    QVERIFY(clock->resizable);
    QCOMPARE(clock->minWidth, 160.0);
    QCOMPARE(clock->minHeight, 100.0);
    QVERIFY(!clock->isContainer);

    const PluginRegistry::PluginInfo *container =
        registry.pluginInfo(QStringLiteral("container"));
    QVERIFY(container != nullptr);
    QCOMPARE(container->name, QStringLiteral("Container"));
    QCOMPARE(container->description,
             QStringLiteral("Groups widgets and arranges them automatically."));
    QCOMPARE(container->translationContext, QStringLiteral("ContainerPlugin"));
    QCOMPARE(container->width, 360.0);
    QCOMPARE(container->height, 120.0);
    QVERIFY(!container->resizable);
    QCOMPARE(container->minWidth, 360.0);
    QCOMPARE(container->minHeight, 120.0);
    QVERIFY(container->isContainer);
    QVERIFY(QFileInfo::exists(container->libraryPath));

    const PluginRegistry::PluginInfo *file = registry.pluginInfo(QStringLiteral("file"));
    QVERIFY(file != nullptr);
    QCOMPARE(file->width, 96.0);
    QCOMPARE(file->height, 96.0);
    QVERIFY(!file->resizable);
    QVERIFY(!file->isContainer);

    const PluginRegistry::PluginInfo *folder = registry.pluginInfo(QStringLiteral("folder"));
    QVERIFY(folder != nullptr);
    QCOMPARE(folder->width, 96.0);
    QCOMPARE(folder->height, 96.0);
    QVERIFY(folder->resizable);
    QCOMPARE(folder->minWidth, 96.0);
    QCOMPARE(folder->minHeight, 96.0);
    QCOMPARE(folder->maxWidth, 0.0);
    QCOMPARE(folder->maxHeight, 0.0);
    QVERIFY(!folder->isContainer);

    QCOMPARE(registry.localizedName(QStringLiteral("clock")), QStringLiteral("Clock"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("folder")),
             QStringLiteral("Placeholder for a folder shortcut."));
    QVERIFY(registry.localizedName(QStringLiteral("bogus")).isEmpty());
    QVERIFY(registry.loadedPluginIds().isEmpty());
}

void TestPlugins::loadOnDemand()
{
    PluginRegistry registry(testPluginDirectory());
    TeakDeskPlugin *weather = registry.load(QStringLiteral("weather"));
    QVERIFY(weather != nullptr);
    QCOMPARE(weather->pluginId(), QStringLiteral("weather"));
    QCOMPARE(weather->displayName(), QStringLiteral("Weather"));
    QCOMPARE(weather->description(), QStringLiteral("Placeholder for a weather widget."));
    QCOMPARE(weather->widgetSource().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/weather/WeatherWidget.qml"));
    QVERIFY(weather->titleBarVisible(220.0, 144.0));
    QVERIFY(weather->backgroundVisible());
    QVERIFY(!weather->usesFileIcon());
    QCOMPARE(registry.loadedPluginIds(), QStringList({QStringLiteral("weather")}));
    QVERIFY(registry.isLoaded(QStringLiteral("weather")));

    TeakDeskPlugin *again = registry.load(QStringLiteral("weather"));
    QCOMPARE(again, weather);
    QCOMPARE(registry.loadedPluginIds().size(), 1);

    TeakDeskPlugin *clock = registry.load(QStringLiteral("clock"));
    QVERIFY(clock != nullptr);
    QCOMPARE(clock->pluginId(), QStringLiteral("clock"));
    QCOMPARE(clock->widgetSource().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/clock/ClockWidget.qml"));
    QVERIFY(clock->titleBarVisible(188.0, 120.0));
    QVERIFY(clock->backgroundVisible());
    QVERIFY(!clock->usesFileIcon());
    QCOMPARE(registry.loadedPluginIds().size(), 2);
    QVERIFY(!registry.loadedPluginIds().contains(QStringLiteral("file")));

    TeakDeskPlugin *file = registry.load(QStringLiteral("file"));
    QVERIFY(file != nullptr);
    QCOMPARE(file->pluginId(), QStringLiteral("file"));
    QCOMPARE(file->widgetSource().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/file/FileWidget.qml"));
    QVERIFY(!file->titleBarVisible(96.0, 96.0));
    QVERIFY(!file->titleBarVisible(300.0, 200.0));
    QVERIFY(!file->backgroundVisible());
    QVERIFY(file->usesFileIcon());
    TeakDeskPlugin *folder = registry.load(QStringLiteral("folder"));
    QVERIFY(folder != nullptr);
    QCOMPARE(folder->pluginId(), QStringLiteral("folder"));
    QCOMPARE(folder->widgetSource().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/folder/FolderWidget.qml"));
    QVERIFY(!folder->titleBarVisible(96.0, 96.0));
    QVERIFY(folder->titleBarVisible(97.0, 96.0));
    QVERIFY(folder->titleBarVisible(96.0, 97.0));
    QVERIFY(folder->titleBarVisible(260.0, 180.0));
    QVERIFY(!folder->backgroundVisible());
    QVERIFY(folder->usesFileIcon());
    TeakDeskPlugin *container = registry.load(QStringLiteral("container"));
    QVERIFY(container != nullptr);
    QCOMPARE(container->pluginId(), QStringLiteral("container"));
    QCOMPARE(container->displayName(), QStringLiteral("Container"));
    QCOMPARE(container->description(),
             QStringLiteral("Groups widgets and arranges them automatically."));
    QCOMPARE(container->widgetSource().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/container/ContainerWidget.qml"));
    QVERIFY(container->titleBarVisible(360.0, 120.0));
    QVERIFY(container->backgroundVisible());
    QVERIFY(!container->usesFileIcon());
}

void TestPlugins::unknownAndBroken()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir root(dir.path());
    QVERIFY(root.mkdir(QStringLiteral("broken")));
    QVERIFY(root.mkdir(QStringLiteral("missing")));
    QVERIFY(root.mkdir(QStringLiteral("badfields")));
    QVERIFY(root.mkdir(QStringLiteral("wrongid")));

    QFile broken(dir.filePath(QStringLiteral("broken/plugin.json")));
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not json");
    broken.close();

    QFile badFields(dir.filePath(QStringLiteral("badfields/plugin.json")));
    QVERIFY(badFields.open(QIODevice::WriteOnly));
    badFields.write("{\"id\":\"badfields\",\"name\":\"Bad\",\"description\":\"Bad\","
                    "\"translationContext\":\"BadPlugin\",\"width\":-1,\"height\":10,"
                    "\"resizable\":false}");
    badFields.close();

    QFile wrongId(dir.filePath(QStringLiteral("wrongid/plugin.json")));
    QVERIFY(wrongId.open(QIODevice::WriteOnly));
    wrongId.write("{\"id\":\"other\",\"name\":\"Other\",\"description\":\"Other\","
                  "\"translationContext\":\"OtherPlugin\",\"width\":10,\"height\":10,"
                  "\"resizable\":false}");
    wrongId.close();

    PluginRegistry registry(dir.path());
    QVERIFY(registry.pluginIds().isEmpty());
    QVERIFY(registry.loadedPluginIds().isEmpty());
    QVERIFY(registry.load(QStringLiteral("bogus")) == nullptr);
    QVERIFY(registry.load(QStringLiteral("broken")) == nullptr);
    QVERIFY(registry.load(QStringLiteral("missing")) == nullptr);
    QVERIFY(registry.loadedPluginIds().isEmpty());

    PluginRegistry missingDir(dir.filePath(QStringLiteral("does-not-exist")));
    QVERIFY(missingDir.pluginIds().isEmpty());
    QVERIFY(missingDir.load(QStringLiteral("weather")) == nullptr);

    PluginRegistry realRegistry(testPluginDirectory());
    QVERIFY(realRegistry.load(QStringLiteral("bogus")) == nullptr);
    QVERIFY(realRegistry.loadedPluginIds().isEmpty());
}

void TestPlugins::localizationUsesTranslationContext()
{
    PluginRegistry registry(testPluginDirectory());
    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("Weather"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("weather")),
             QStringLiteral("Placeholder for a weather widget."));

    FakeTranslator translator;
    QCoreApplication::installTranslator(&translator);
    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("天气"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("weather")),
             QStringLiteral("天气小组件占位。"));
    QCOMPARE(registry.localizedName(QStringLiteral("clock")), QStringLiteral("Clock"));
    QCoreApplication::removeTranslator(&translator);

    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("Weather"));
}

QTEST_GUILESS_MAIN(TestPlugins)
#include "tst_plugins.moc"
