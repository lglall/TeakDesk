// 覆盖 QML 脚本插件模板扫描、实例安装/删除/隔离、清单校验、标题栏规则与翻译契约
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTranslator>
#include <QUrl>
#include <QtTest>

#include "PluginRegistry.h"

namespace {

QString testTemplateDirectory()
{
    return QStringLiteral(TEAKDESK_TEST_TEMPLATE_DIR);
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(content) == content.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QJsonObject baseManifestObject(const QString &id)
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), id);
    object.insert(QStringLiteral("name"), QStringLiteral("Good"));
    object.insert(QStringLiteral("description"), QStringLiteral("Good desc"));
    object.insert(QStringLiteral("translationContext"), QStringLiteral("GoodPlugin"));
    object.insert(QStringLiteral("script"), QStringLiteral("Widget.qml"));
    object.insert(QStringLiteral("width"), 10.0);
    object.insert(QStringLiteral("height"), 10.0);
    object.insert(QStringLiteral("resizable"), false);
    object.insert(QStringLiteral("titleBarVisible"), QStringLiteral("always"));
    return object;
}

QByteArray compactJson(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray minimalManifest(const QString &id)
{
    return compactJson(baseManifestObject(id));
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
        if (qstrcmp(context, "FilePlugin") == 0) {
            if (qstrcmp(sourceText, "File") == 0)
                return QStringLiteral("文件");
            if (qstrcmp(sourceText, "Placeholder for a file shortcut.") == 0)
                return QStringLiteral("文件快捷方式占位。");
        }
        if (qstrcmp(context, "FolderPlugin") == 0) {
            if (qstrcmp(sourceText, "Folder") == 0)
                return QStringLiteral("文件夹");
            if (qstrcmp(sourceText, "Placeholder for a folder shortcut.") == 0)
                return QStringLiteral("文件夹快捷方式占位。");
        }
        return {};
    }
};

} // namespace

class TestPlugins : public QObject
{
    Q_OBJECT

private slots:
    void templateScanReadsManifests();
    void builtinPluginsStayBuiltin();
    void titleBarRules();
    void templateRefreshRescans();
    void invalidTemplatesSkipped();
    void installInstanceUniqueAndIsolated();
    void removeInstanceDeletesDirectory();
    void scanInstancesSkipsInvalid();
    void localizationUsesTranslationContext();
};

void TestPlugins::templateScanReadsManifests()
{
    QTemporaryDir instances;
    QVERIFY(instances.isValid());
    PluginRegistry registry(testTemplateDirectory(), instances.path());
    QCOMPARE(registry.templateIds(), QStringList({QStringLiteral("clock"),
                                                  QStringLiteral("container"),
                                                  QStringLiteral("weather")}));
    QVERIFY(registry.instanceIds().isEmpty());

    const PluginRegistry::PluginInfo *weather = registry.templateInfo(QStringLiteral("weather"));
    QVERIFY(weather != nullptr);
    QCOMPARE(weather->id, QStringLiteral("weather"));
    QVERIFY(weather->instanceId.isEmpty());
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
    QCOMPARE(weather->script, QStringLiteral("WeatherWidget.qml"));
    QVERIFY(QFileInfo::exists(weather->scriptPath));
    QCOMPARE(weather->widgetSource(), QUrl::fromLocalFile(weather->scriptPath));
    QVERIFY(weather->widgetSource().isLocalFile());
    QVERIFY(weather->widgetSource().toLocalFile().endsWith(
        QStringLiteral("/weather/WeatherWidget.qml")));
    QVERIFY(weather->titleBarVisible(220.0, 144.0));
    QVERIFY(weather->backgroundVisible);
    QVERIFY(!weather->usesFileIcon);

    const PluginRegistry::PluginInfo *clock = registry.templateInfo(QStringLiteral("clock"));
    QVERIFY(clock != nullptr);
    QCOMPARE(clock->width, 188.0);
    QCOMPARE(clock->height, 120.0);
    QVERIFY(clock->resizable);
    QCOMPARE(clock->minWidth, 160.0);
    QCOMPARE(clock->minHeight, 100.0);
    QVERIFY(!clock->isContainer);
    QVERIFY(clock->titleBarVisible(188.0, 120.0));
    QVERIFY(clock->backgroundVisible);
    QVERIFY(!clock->usesFileIcon);
    QVERIFY(clock->widgetSource().toLocalFile().endsWith(
        QStringLiteral("/clock/ClockWidget.qml")));

    const PluginRegistry::PluginInfo *container =
        registry.templateInfo(QStringLiteral("container"));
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
    QVERIFY(container->titleBarVisible(360.0, 120.0));
    QVERIFY(container->backgroundVisible);
    QVERIFY(!container->usesFileIcon);
    QVERIFY(QFileInfo::exists(container->scriptPath));

    QCOMPARE(registry.localizedName(QStringLiteral("clock")), QStringLiteral("Clock"));
    QVERIFY(registry.localizedName(QStringLiteral("bogus")).isEmpty());
    QVERIFY(registry.localizedDescription(QStringLiteral("bogus")).isEmpty());
    QVERIFY(!registry.containsTemplate(QStringLiteral("bogus")));
    QVERIFY(registry.containsTemplate(QStringLiteral("weather")));
    QVERIFY(!registry.containsTemplate(QStringLiteral("file")));
    QVERIFY(!registry.containsTemplate(QStringLiteral("folder")));

    // 模板目录缺失时为空且不产生实例
    PluginRegistry missing(testTemplateDirectory() + QStringLiteral("/does-not-exist"),
                           instances.path());
    QVERIFY(missing.templateIds().isEmpty());
    QVERIFY(missing.installInstance(QStringLiteral("weather")).isEmpty());
    QVERIFY(missing.containsBuiltin(QStringLiteral("file")));
    QVERIFY(missing.containsBuiltin(QStringLiteral("folder")));
}

void TestPlugins::builtinPluginsStayBuiltin()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());

    // 即使模板目录残留同名 file/folder 目录，内置定义仍优先且不进入模板列表
    for (const QString &name : {QStringLiteral("file"), QStringLiteral("folder"),
                                QStringLiteral("demo")}) {
        const QString dir = templates.filePath(name);
        QVERIFY(writeFile(dir + QStringLiteral("/Widget.qml"), "import QtQuick\n"));
        QVERIFY(writeFile(dir + QStringLiteral("/plugin.json"), minimalManifest(name)));
    }

    PluginRegistry registry(templates.path(), instances.path());
    QCOMPARE(registry.templateIds(), QStringList({QStringLiteral("demo")}));
    QCOMPARE(registry.builtinIds(),
             QStringList({QStringLiteral("file"), QStringLiteral("folder")}));
    QVERIFY(!registry.containsTemplate(QStringLiteral("file")));
    QVERIFY(!registry.containsTemplate(QStringLiteral("folder")));
    QVERIFY(registry.containsBuiltin(QStringLiteral("file")));
    QVERIFY(registry.containsBuiltin(QStringLiteral("folder")));
    QVERIFY(!registry.containsBuiltin(QStringLiteral("demo")));
    QVERIFY(registry.builtinInfo(QStringLiteral("bogus")) == nullptr);

    // 文件：固定 96×96、无标题栏、无卡片背景、系统图标、应用资源 QML
    const PluginRegistry::PluginInfo *file = registry.builtinInfo(QStringLiteral("file"));
    QVERIFY(file != nullptr);
    QCOMPARE(file->id, QStringLiteral("file"));
    QVERIFY(file->instanceId.isEmpty());
    QCOMPARE(file->name, QStringLiteral("File"));
    QCOMPARE(file->description, QStringLiteral("Placeholder for a file shortcut."));
    QCOMPARE(file->translationContext, QStringLiteral("FilePlugin"));
    QCOMPARE(file->width, 96.0);
    QCOMPARE(file->height, 96.0);
    QCOMPARE(file->minWidth, 96.0);
    QCOMPARE(file->minHeight, 96.0);
    QCOMPARE(file->maxWidth, 0.0);
    QCOMPARE(file->maxHeight, 0.0);
    QVERIFY(!file->resizable);
    QVERIFY(file->isBuiltin);
    QVERIFY(!file->isContainer);
    QVERIFY(file->directory.isEmpty());
    QVERIFY(file->script.isEmpty());
    QVERIFY(file->scriptPath.isEmpty());
    QVERIFY(!file->titleBarVisible(96.0, 96.0));
    QVERIFY(!file->titleBarVisible(300.0, 200.0));
    QVERIFY(!file->backgroundVisible);
    QVERIFY(file->usesFileIcon);
    QCOMPARE(file->widgetSource(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml")));
    QVERIFY(!file->widgetSource().isLocalFile());

    // 文件夹：96×96 起步可缩放，超过 96 进入列表态显示标题栏，应用资源 QML
    const PluginRegistry::PluginInfo *folder = registry.builtinInfo(QStringLiteral("folder"));
    QVERIFY(folder != nullptr);
    QCOMPARE(folder->id, QStringLiteral("folder"));
    QCOMPARE(folder->name, QStringLiteral("Folder"));
    QCOMPARE(folder->description, QStringLiteral("Placeholder for a folder shortcut."));
    QCOMPARE(folder->translationContext, QStringLiteral("FolderPlugin"));
    QCOMPARE(folder->width, 96.0);
    QCOMPARE(folder->height, 96.0);
    QCOMPARE(folder->minWidth, 96.0);
    QCOMPARE(folder->minHeight, 96.0);
    QCOMPARE(folder->maxWidth, 0.0);
    QCOMPARE(folder->maxHeight, 0.0);
    QVERIFY(folder->resizable);
    QVERIFY(folder->isBuiltin);
    QVERIFY(!folder->isContainer);
    QCOMPARE(folder->titleBarRule, PluginRegistry::TitleBarRule::SizeThreshold);
    QCOMPARE(folder->titleBarWidth, 96.0);
    QCOMPARE(folder->titleBarHeight, 96.0);
    QVERIFY(!folder->titleBarVisible(96.0, 96.0));
    QVERIFY(folder->titleBarVisible(97.0, 96.0));
    QVERIFY(folder->titleBarVisible(96.0, 97.0));
    QVERIFY(folder->titleBarVisible(260.0, 180.0));
    QVERIFY(!folder->backgroundVisible);
    QVERIFY(folder->usesFileIcon);
    QCOMPARE(folder->widgetSource(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FolderWidget.qml")));

    // 内置插件不能通过模板实例化，也不产生用户插件目录
    QVERIFY(registry.installInstance(QStringLiteral("file")).isEmpty());
    QVERIFY(registry.installInstance(QStringLiteral("folder")).isEmpty());
    QVERIFY(registry.instanceIds().isEmpty());
    QVERIFY(QDir(instances.path())
                .entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)
                .isEmpty());

    QCOMPARE(registry.localizedName(QStringLiteral("file")), QStringLiteral("File"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("folder")),
             QStringLiteral("Placeholder for a folder shortcut."));

    FakeTranslator translator;
    QCoreApplication::installTranslator(&translator);
    QCOMPARE(registry.localizedName(QStringLiteral("file")), QStringLiteral("文件"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("file")),
             QStringLiteral("文件快捷方式占位。"));
    QCOMPARE(registry.localizedName(QStringLiteral("folder")), QStringLiteral("文件夹"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("folder")),
             QStringLiteral("文件夹快捷方式占位。"));
    QCoreApplication::removeTranslator(&translator);
}

void TestPlugins::titleBarRules()
{
    PluginRegistry::PluginInfo info;

    // always 规则在任何尺寸下显示
    info.titleBarRule = PluginRegistry::TitleBarRule::Always;
    QVERIFY(info.titleBarVisible(1.0, 1.0));

    // never 规则在任何尺寸下隐藏
    info.titleBarRule = PluginRegistry::TitleBarRule::Never;
    QVERIFY(!info.titleBarVisible(1000.0, 800.0));

    // SizeThreshold 仅在宽或高超过阈值时显示（严格大于）
    info.titleBarRule = PluginRegistry::TitleBarRule::SizeThreshold;
    info.titleBarWidth = 96.0;
    info.titleBarHeight = 96.0;
    QVERIFY(!info.titleBarVisible(96.0, 96.0));
    QVERIFY(info.titleBarVisible(96.5, 96.0));
    QVERIFY(info.titleBarVisible(96.0, 96.5));
    QVERIFY(info.titleBarVisible(200.0, 100.0));
}

void TestPlugins::templateRefreshRescans()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());

    const QString firstDir = templates.filePath(QStringLiteral("first"));
    const QString secondDir = templates.filePath(QStringLiteral("second"));
    QVERIFY(writeFile(firstDir + QStringLiteral("/Widget.qml"), "import QtQuick\n"));
    QVERIFY(writeFile(firstDir + QStringLiteral("/plugin.json"),
                      minimalManifest(QStringLiteral("first"))));
    QVERIFY(writeFile(secondDir + QStringLiteral("/Widget.qml"), "import QtQuick\n"));
    QJsonObject second = baseManifestObject(QStringLiteral("second"));
    second.insert(QStringLiteral("titleBarVisible"), QStringLiteral("never"));
    QVERIFY(writeFile(secondDir + QStringLiteral("/plugin.json"), compactJson(second)));

    PluginRegistry registry(templates.path(), instances.path());
    QCOMPARE(registry.templateIds(),
             QStringList({QStringLiteral("first"), QStringLiteral("second")}));

    // 删除模板目录后重新扫描应移除对应模板
    QVERIFY(QDir(firstDir).removeRecursively());
    registry.refreshTemplates();
    QCOMPARE(registry.templateIds(), QStringList({QStringLiteral("second")}));
    QVERIFY(!registry.containsTemplate(QStringLiteral("first")));
    QVERIFY(registry.installInstance(QStringLiteral("first")).isEmpty());
}

void TestPlugins::invalidTemplatesSkipped()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());
    const QDir root(templates.path());
    const QByteArray qml = "import QtQuick\n";

    auto makeDir = [&](const QString &name) {
        const QString dirPath = root.filePath(name);
        QDir().mkpath(dirPath);
        return dirPath;
    };
    auto expectManifest = [&](const QString &name, const QByteArray &manifest,
                              const QByteArray &script = QByteArray(),
                              bool createScriptFile = true) {
        const QString dirPath = makeDir(name);
        if (createScriptFile)
            writeFile(dirPath + QStringLiteral("/Widget.qml"),
                      script.isEmpty() ? qml : script);
        writeFile(dirPath + QStringLiteral("/plugin.json"), manifest);
    };
    auto expectSkipped = [&](const QString &name, const QJsonObject &object) {
        expectManifest(name, compactJson(object));
    };

    // 合法模板作为对照
    expectManifest(QStringLiteral("good"), minimalManifest(QStringLiteral("good")));

    makeDir(QStringLiteral("nomanifest"));
    expectManifest(QStringLiteral("brokenjson"), "not json");
    expectManifest(QStringLiteral("missing"), QByteArray(), qml, false);
    expectManifest(QStringLiteral("missingscript"),
                   minimalManifest(QStringLiteral("missingscript")), qml, false);
    expectManifest(QStringLiteral("wrongid"), minimalManifest(QStringLiteral("other")));

    // 脚本路径越界（..）或绝对路径均拒绝，即使目标文件存在
    writeFile(root.filePath(QStringLiteral("evil.qml")), qml);
    QJsonObject badScript = baseManifestObject(QStringLiteral("badscript"));
    badScript.insert(QStringLiteral("script"), QStringLiteral("../evil.qml"));
    expectSkipped(QStringLiteral("badscript"), badScript);
    QJsonObject absScript = baseManifestObject(QStringLiteral("absscript"));
    absScript.insert(QStringLiteral("script"), root.filePath(QStringLiteral("evil.qml")));
    expectSkipped(QStringLiteral("absscript"), absScript);

    QJsonObject badTitle = baseManifestObject(QStringLiteral("badtitle"));
    badTitle.insert(QStringLiteral("titleBarVisible"), QStringLiteral("sometimes"));
    expectSkipped(QStringLiteral("badtitle"), badTitle);
    QJsonObject badThreshold = baseManifestObject(QStringLiteral("badthreshold"));
    QJsonObject incomplete = {{QStringLiteral("width"), 96.0}};
    badThreshold.insert(QStringLiteral("titleBarVisible"),
                        QJsonObject{{QStringLiteral("whenLargerThan"), incomplete}});
    expectSkipped(QStringLiteral("badthreshold"), badThreshold);

    QJsonObject badWidth = baseManifestObject(QStringLiteral("badwidth"));
    badWidth.insert(QStringLiteral("width"), -1.0);
    expectSkipped(QStringLiteral("badwidth"), badWidth);
    QJsonObject minOver = baseManifestObject(QStringLiteral("minover"));
    minOver.insert(QStringLiteral("minWidth"), 20.0);
    expectSkipped(QStringLiteral("minover"), minOver);
    QJsonObject maxUnder = baseManifestObject(QStringLiteral("maxunder"));
    maxUnder.insert(QStringLiteral("maxWidth"), 5.0);
    expectSkipped(QStringLiteral("maxunder"), maxUnder);
    QJsonObject badBool = baseManifestObject(QStringLiteral("badbool"));
    badBool.insert(QStringLiteral("backgroundVisible"), QStringLiteral("yes"));
    expectSkipped(QStringLiteral("badbool"), badBool);
    QJsonObject badContainer = baseManifestObject(QStringLiteral("badcontainer"));
    badContainer.insert(QStringLiteral("container"), 1);
    expectSkipped(QStringLiteral("badcontainer"), badContainer);

    QJsonObject badContext = baseManifestObject(QStringLiteral("badcontext"));
    badContext.remove(QStringLiteral("translationContext"));
    expectSkipped(QStringLiteral("badcontext"), badContext);

    PluginRegistry registry(templates.path(), instances.path());
    QCOMPARE(registry.templateIds(), QStringList({QStringLiteral("good")}));
    QVERIFY(registry.templateInfo(QStringLiteral("brokenjson")) == nullptr);
    QVERIFY(registry.templateInfo(QStringLiteral("missingscript")) == nullptr);
    QVERIFY(registry.templateInfo(QStringLiteral("badscript")) == nullptr);
    QVERIFY(registry.templateInfo(QStringLiteral("absscript")) == nullptr);
}

void TestPlugins::installInstanceUniqueAndIsolated()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());

    // 模板带有脚本与图片/图标等附加资源，安装时必须整目录复制
    const QString templateDir = templates.filePath(QStringLiteral("demo"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/Widget.qml"),
                      "import QtQuick\nItem {}\n"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/assets/icon.png"), "PNGDATA"));
    QJsonObject demo = baseManifestObject(QStringLiteral("demo"));
    demo.insert(QStringLiteral("backgroundVisible"), false);
    demo.insert(QStringLiteral("usesFileIcon"), true);
    demo.insert(QStringLiteral("minWidth"), 8.0);
    demo.insert(QStringLiteral("maxWidth"), 40.0);
    QVERIFY(writeFile(templateDir + QStringLiteral("/plugin.json"), compactJson(demo)));

    PluginRegistry registry(templates.path(), instances.path());

    const QString first = registry.installInstance(QStringLiteral("demo"));
    const QString second = registry.installInstance(QStringLiteral("demo"));
    QVERIFY(!first.isEmpty());
    QVERIFY(!second.isEmpty());
    QVERIFY(first != second);
    QVERIFY(first.startsWith(QStringLiteral("demo-")));
    QVERIFY(second.startsWith(QStringLiteral("demo-")));
    QVERIFY(first.size() == QStringLiteral("demo-").size() + 8);
    QVERIFY(registry.containsInstance(first));
    QVERIFY(registry.containsInstance(second));
    QVERIFY(registry.instanceIds().contains(first));
    QVERIFY(registry.instanceIds().contains(second));
    QVERIFY(registry.instanceIds().size() == 2);

    const PluginRegistry::PluginInfo *firstInfo = registry.instanceInfo(first);
    QVERIFY(firstInfo != nullptr);
    QCOMPARE(firstInfo->id, QStringLiteral("demo"));
    QCOMPARE(firstInfo->instanceId, first);
    QVERIFY(firstInfo->widgetSource().isLocalFile());
    QCOMPARE(firstInfo->widgetSource().toLocalFile(),
             QDir(instances.filePath(first)).absoluteFilePath(QStringLiteral("Widget.qml")));
    QVERIFY(!firstInfo->backgroundVisible);
    QVERIFY(firstInfo->usesFileIcon);
    QCOMPARE(firstInfo->minWidth, 8.0);
    QCOMPARE(firstInfo->maxWidth, 40.0);

    // 实例目录是模板完整副本，且实例之间互不影响
    const QDir firstDir(instances.filePath(first));
    const QDir secondDir(instances.filePath(second));
    QVERIFY(firstDir.exists(QStringLiteral("Widget.qml")));
    QVERIFY(firstDir.exists(QStringLiteral("assets/icon.png")));
    QVERIFY(secondDir.exists(QStringLiteral("assets/icon.png")));
    QVERIFY(writeFile(firstDir.absoluteFilePath(QStringLiteral("Widget.qml")), "modified\n"));
    QCOMPARE(readFile(firstDir.absoluteFilePath(QStringLiteral("Widget.qml"))),
             QByteArray("modified\n"));
    QCOMPARE(readFile(secondDir.absoluteFilePath(QStringLiteral("Widget.qml"))),
             QByteArray("import QtQuick\nItem {}\n"));
    QCOMPARE(readFile(templateDir + QStringLiteral("/Widget.qml")),
             QByteArray("import QtQuick\nItem {}\n"));

    // 未知模板不产生实例
    QVERIFY(registry.installInstance(QStringLiteral("bogus")).isEmpty());
    QCOMPARE(registry.instanceIds().size(), 2);

    // 新注册表从磁盘重新扫描实例目录，不需要再次复制模板
    PluginRegistry rescan(templates.path(), instances.path());
    QVERIFY(rescan.containsInstance(first));
    QVERIFY(rescan.containsInstance(second));
    QCOMPARE(rescan.instanceInfo(first)->widgetSource().toLocalFile(),
             firstDir.absoluteFilePath(QStringLiteral("Widget.qml")));
}

void TestPlugins::removeInstanceDeletesDirectory()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());
    const QString templateDir = templates.filePath(QStringLiteral("demo"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/Widget.qml"), "import QtQuick\n"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/plugin.json"),
                      minimalManifest(QStringLiteral("demo"))));

    PluginRegistry registry(templates.path(), instances.path());
    const QString instanceId = registry.installInstance(QStringLiteral("demo"));
    QVERIFY(!instanceId.isEmpty());
    const QString instanceDir = instances.filePath(instanceId);
    QVERIFY(QDir(instanceDir).exists());

    // 删除实例同时删除实例目录，但保留只读模板；重复删除/未知实例返回 false
    QVERIFY(registry.removeInstance(instanceId));
    QVERIFY(!QDir(instanceDir).exists());
    QVERIFY(!registry.containsInstance(instanceId));
    QVERIFY(registry.instanceInfo(instanceId) == nullptr);
    QVERIFY(!registry.removeInstance(instanceId));
    QVERIFY(!registry.removeInstance(QStringLiteral("bogus")));
    QVERIFY(QDir(templateDir).exists());
    QVERIFY(QFileInfo::exists(templateDir + QStringLiteral("/Widget.qml")));
}

void TestPlugins::scanInstancesSkipsInvalid()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());
    const QString templateDir = templates.filePath(QStringLiteral("good"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/Widget.qml"), "import QtQuick\n"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/plugin.json"),
                      minimalManifest(QStringLiteral("good"))));

    const QDir root(instances.path());
    auto makeInstance = [&](const QString &dirName, const QByteArray &manifest,
                            bool withScript = true) {
        const QString dirPath = root.filePath(dirName);
        QDir().mkpath(dirPath);
        if (withScript)
            writeFile(dirPath + QStringLiteral("/Widget.qml"), "import QtQuick\n");
        writeFile(dirPath + QStringLiteral("/plugin.json"), manifest);
    };

    makeInstance(QStringLiteral("good-1a2b3c4d"), minimalManifest(QStringLiteral("good")));
    // 非 8 位 hex 后缀、长度不对、清单 id 与目录前缀不一致、缺脚本均跳过
    makeInstance(QStringLiteral("good_1a2b3c4d"), minimalManifest(QStringLiteral("good")));
    makeInstance(QStringLiteral("good-xyz12345"), minimalManifest(QStringLiteral("good")));
    makeInstance(QStringLiteral("good-1a2b3c4d00"), minimalManifest(QStringLiteral("good")));
    makeInstance(QStringLiteral("other-1a2b3c4d"), minimalManifest(QStringLiteral("good")));
    makeInstance(QStringLiteral("good-2b3c4d5e"), minimalManifest(QStringLiteral("other")));
    makeInstance(QStringLiteral("good-3c4d5e6f"), minimalManifest(QStringLiteral("good")), false);
    QJsonObject missingTitle = baseManifestObject(QStringLiteral("good"));
    missingTitle.remove(QStringLiteral("titleBarVisible"));
    makeInstance(QStringLiteral("good-4d5e6f70"), compactJson(missingTitle));

    PluginRegistry registry(templates.path(), instances.path());
    QCOMPARE(registry.instanceIds(), QStringList({QStringLiteral("good-1a2b3c4d")}));
    QVERIFY(registry.instanceInfo(QStringLiteral("good-1a2b3c4d")) != nullptr);
    QVERIFY(registry.instanceInfo(QStringLiteral("good_1a2b3c4d")) == nullptr);
    QVERIFY(registry.instanceInfo(QStringLiteral("good-xyz12345")) == nullptr);
    QVERIFY(registry.instanceInfo(QStringLiteral("good-2b3c4d5e")) == nullptr);
    QVERIFY(registry.instanceInfo(QStringLiteral("good-3c4d5e6f")) == nullptr);
    QCOMPARE(registry.instanceInfo(QStringLiteral("good-1a2b3c4d"))->id,
             QStringLiteral("good"));
}

void TestPlugins::localizationUsesTranslationContext()
{
    QTemporaryDir templates;
    QTemporaryDir instances;
    QVERIFY(templates.isValid());
    QVERIFY(instances.isValid());
    const QString templateDir = templates.filePath(QStringLiteral("weather"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/WeatherWidget.qml"), "import QtQuick\n"));
    QVERIFY(writeFile(templateDir + QStringLiteral("/plugin.json"),
                      "{\"id\":\"weather\",\"name\":\"Weather\","
                      "\"description\":\"Placeholder for a weather widget.\","
                      "\"translationContext\":\"WeatherPlugin\",\"script\":\"WeatherWidget.qml\","
                      "\"width\":220,\"height\":144,\"resizable\":true,"
                      "\"titleBarVisible\":\"always\"}"));

    PluginRegistry registry(templates.path(), instances.path());
    const QString instanceId = registry.installInstance(QStringLiteral("weather"));
    QVERIFY(!instanceId.isEmpty());
    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("Weather"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("weather")),
             QStringLiteral("Placeholder for a weather widget."));
    QCOMPARE(registry.localizedInstanceName(instanceId), QStringLiteral("Weather"));
    QCOMPARE(registry.localizedInstanceDescription(instanceId),
             QStringLiteral("Placeholder for a weather widget."));

    FakeTranslator translator;
    QCoreApplication::installTranslator(&translator);
    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("天气"));
    QCOMPARE(registry.localizedDescription(QStringLiteral("weather")),
             QStringLiteral("天气小组件占位。"));
    QCOMPARE(registry.localizedInstanceName(instanceId), QStringLiteral("天气"));
    QCOMPARE(registry.localizedInstanceDescription(instanceId),
             QStringLiteral("天气小组件占位。"));
    QCoreApplication::removeTranslator(&translator);

    QCOMPARE(registry.localizedName(QStringLiteral("weather")), QStringLiteral("Weather"));
    QCOMPARE(registry.localizedInstanceName(QStringLiteral("unknown-instance")), QString());
    QCOMPARE(registry.localizedInstanceDescription(QStringLiteral("unknown-instance")),
             QString());
}

QTEST_GUILESS_MAIN(TestPlugins)
#include "tst_plugins.moc"
