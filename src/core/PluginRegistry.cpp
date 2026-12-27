#include "PluginRegistry.h"

#include "Logging.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QUuid>
#include <QtAlgorithms>

namespace {

// lupdate 提取锚点：清单英文文案与 i18n/teakdesk_zh_CN.ts 中既有插件上下文保持一致
[[maybe_unused]] const char *const kTranslationAnchors[] = {
    QT_TRANSLATE_NOOP("WeatherPlugin", "Weather"),
    QT_TRANSLATE_NOOP("WeatherPlugin", "Placeholder for a weather widget."),
    QT_TRANSLATE_NOOP("ClockPlugin", "Clock"),
    QT_TRANSLATE_NOOP("ClockPlugin", "Shows the time and date for selected time zones."),
    QT_TRANSLATE_NOOP("FilePlugin", "File"),
    QT_TRANSLATE_NOOP("FilePlugin", "Placeholder for a file shortcut."),
    QT_TRANSLATE_NOOP("FolderPlugin", "Folder"),
    QT_TRANSLATE_NOOP("FolderPlugin", "Placeholder for a folder shortcut."),
    QT_TRANSLATE_NOOP("ContainerPlugin", "Container"),
    QT_TRANSLATE_NOOP("ContainerPlugin", "Groups widgets and arranges them automatically."),
};

bool readPositiveNumber(const QJsonObject &object, const QString &key, qreal &value)
{
    const QJsonValue field = object.value(key);
    if (!field.isDouble())
        return false;
    const qreal number = field.toDouble();
    if (!qIsFinite(number) || number <= 0.0)
        return false;
    value = number;
    return true;
}

bool readOptionalNonNegative(const QJsonObject &object, const QString &key, qreal &value)
{
    if (!object.contains(key))
        return true;
    const QJsonValue field = object.value(key);
    if (!field.isDouble())
        return false;
    const qreal number = field.toDouble();
    if (!qIsFinite(number) || number < 0.0)
        return false;
    value = number;
    return true;
}

bool readOptionalBool(const QJsonObject &object, const QString &key, bool fallback, bool &value)
{
    if (!object.contains(key)) {
        value = fallback;
        return true;
    }
    const QJsonValue field = object.value(key);
    if (!field.isBool())
        return false;
    value = field.toBool();
    return true;
}

bool parseTitleBarRule(const QJsonObject &object, PluginRegistry::PluginInfo &info)
{
    // 标题栏规则只接受 always / never / {"whenLargerThan":{"width":N,"height":M}}
    if (!object.contains(QStringLiteral("titleBarVisible")))
        return false;
    const QJsonValue field = object.value(QStringLiteral("titleBarVisible"));
    if (field.isString()) {
        const QString rule = field.toString();
        if (rule == QLatin1String("always")) {
            info.titleBarRule = PluginRegistry::TitleBarRule::Always;
            return true;
        }
        if (rule == QLatin1String("never")) {
            info.titleBarRule = PluginRegistry::TitleBarRule::Never;
            return true;
        }
        return false;
    }
    if (!field.isObject())
        return false;
    const QJsonObject ruleObject = field.toObject();
    const QJsonValue thresholdValue = ruleObject.value(QStringLiteral("whenLargerThan"));
    if (!thresholdValue.isObject())
        return false;
    const QJsonObject threshold = thresholdValue.toObject();
    qreal width = 0.0;
    qreal height = 0.0;
    if (!readPositiveNumber(threshold, QStringLiteral("width"), width)
        || !readPositiveNumber(threshold, QStringLiteral("height"), height))
        return false;
    info.titleBarRule = PluginRegistry::TitleBarRule::SizeThreshold;
    info.titleBarWidth = width;
    info.titleBarHeight = height;
    return true;
}

bool isHexDigit(QChar ch)
{
    const ushort code = ch.unicode();
    return (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f')
           || (code >= 'A' && code <= 'F');
}

QString translateField(const PluginRegistry::PluginInfo &info, const QString &text)
{
    return QCoreApplication::translate(info.translationContext.toUtf8().constData(),
                                       text.toUtf8().constData());
}

} // namespace

bool PluginRegistry::PluginInfo::titleBarVisible(qreal width, qreal height) const
{
    switch (titleBarRule) {
    case TitleBarRule::Always:
        return true;
    case TitleBarRule::Never:
        return false;
    case TitleBarRule::SizeThreshold:
        return width > titleBarWidth || height > titleBarHeight;
    }
    return true;
}

PluginRegistry::PluginRegistry(const QString &templatesDirectory,
                               const QString &instancesDirectory)
    : m_templatesDirectory(templatesDirectory)
    , m_instancesDirectory(instancesDirectory)
{
    buildBuiltins();
    refreshTemplates();
    scanInstances();
}

PluginRegistry::~PluginRegistry() = default;

void PluginRegistry::buildBuiltins()
{
    // 文件/文件夹属于内置插件：元数据写死在此，QML 随应用资源编译，不参与模板扫描与实例复制
    m_builtinIndex.clear();

    PluginInfo file;
    file.id = QStringLiteral("file");
    file.name = QStringLiteral("File");
    file.description = QStringLiteral("Placeholder for a file shortcut.");
    file.translationContext = QStringLiteral("FilePlugin");
    file.width = 96.0;
    file.height = 96.0;
    file.resizable = false;
    file.minWidth = 96.0;
    file.minHeight = 96.0;
    file.maxWidth = 0.0;
    file.maxHeight = 0.0;
    file.isBuiltin = true;
    file.sourceUrl = QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml"));
    file.titleBarRule = TitleBarRule::Never;
    file.backgroundVisible = false;
    file.usesFileIcon = true;
    m_builtinIndex.insert(file.id, file);

    PluginInfo folder;
    folder.id = QStringLiteral("folder");
    folder.name = QStringLiteral("Folder");
    folder.description = QStringLiteral("Placeholder for a folder shortcut.");
    folder.translationContext = QStringLiteral("FolderPlugin");
    folder.width = 96.0;
    folder.height = 96.0;
    folder.resizable = true;
    folder.minWidth = 96.0;
    folder.minHeight = 96.0;
    folder.maxWidth = 0.0;
    folder.maxHeight = 0.0;
    folder.isBuiltin = true;
    folder.sourceUrl =
        QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FolderWidget.qml"));
    folder.titleBarRule = TitleBarRule::SizeThreshold;
    folder.titleBarWidth = 96.0;
    folder.titleBarHeight = 96.0;
    folder.backgroundVisible = false;
    folder.usesFileIcon = true;
    m_builtinIndex.insert(folder.id, folder);
}

void PluginRegistry::refreshTemplates()
{
    // 模板目录只读扫描：目录名必须与清单 id 一致；损坏/缺字段模板告警并跳过
    m_templates.clear();
    m_templateIndex.clear();

    const QDir root(m_templatesDirectory);
    if (!root.exists())
        return;

    const QStringList dirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &dirName : dirs) {
        // 内置插件 id 保留给应用内置实现，忽略安装目录中可能残留的同名模板目录
        if (m_builtinIndex.contains(dirName))
            continue;
        const QDir pluginDir(root.absoluteFilePath(dirName));
        if (!QFileInfo::exists(pluginDir.absoluteFilePath(QStringLiteral("plugin.json"))))
            continue;
        PluginInfo info;
        if (!parseManifest(pluginDir.absolutePath(), false, info)) {
            qCWarning(lcCore) << "Skipping invalid plugin template:" << pluginDir.absolutePath();
            continue;
        }
        m_templates.append(info);
        m_templateIndex.insert(info.id, info);
    }
}

void PluginRegistry::scanInstances()
{
    // 用户插件目录中的已安装实例：目录名即 instanceId，清单 id 仍为模板 id
    m_instanceIndex.clear();
    const QDir root(m_instancesDirectory);
    if (!root.exists())
        return;

    const QStringList dirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &dirName : dirs) {
        const QDir pluginDir(root.absoluteFilePath(dirName));
        if (!QFileInfo::exists(pluginDir.absoluteFilePath(QStringLiteral("plugin.json"))))
            continue;
        PluginInfo info;
        if (!parseManifest(pluginDir.absolutePath(), true, info)) {
            qCWarning(lcCore) << "Skipping invalid plugin instance:" << pluginDir.absolutePath();
            continue;
        }
        // 内置插件不通过模板实例化，忽略可能残留的同名实例目录
        if (m_builtinIndex.contains(info.id))
            continue;
        m_instanceIndex.insert(info.instanceId, info);
    }
}

bool PluginRegistry::parseManifest(const QString &directory, bool instance, PluginInfo &info)
{
    // 校验清单字段完整性与尺寸约束；任何非法字段都跳过整个模板/实例目录
    const QDir pluginDir(directory);
    QFile file(pluginDir.absoluteFilePath(QStringLiteral("plugin.json")));
    if (!file.open(QIODevice::ReadOnly))
        return false;

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    const QJsonObject object = document.object();

    const QString id = object.value(QStringLiteral("id")).toString();
    if (id.isEmpty())
        return false;
    const QString directoryName = QFileInfo(directory).fileName();
    QString instanceId;
    if (!instance) {
        if (id != directoryName)
            return false;
    } else {
        // 实例目录名必须是 <模板id>-<8位hex>，防止清单 id 与实例目录脱节
        const QString prefix = id + QLatin1Char('-');
        if (!directoryName.startsWith(prefix))
            return false;
        const QString suffix = directoryName.mid(prefix.size());
        if (suffix.size() != 8)
            return false;
        for (QChar ch : suffix) {
            if (!isHexDigit(ch))
                return false;
        }
        instanceId = directoryName;
    }

    const QString name = object.value(QStringLiteral("name")).toString();
    const QString description = object.value(QStringLiteral("description")).toString();
    const QString translationContext =
        object.value(QStringLiteral("translationContext")).toString();
    if (name.isEmpty() || description.isEmpty() || translationContext.isEmpty())
        return false;

    const QJsonValue resizableValue = object.value(QStringLiteral("resizable"));
    if (!resizableValue.isBool())
        return false;

    bool isContainer = false;
    if (object.contains(QStringLiteral("container"))) {
        const QJsonValue containerValue = object.value(QStringLiteral("container"));
        if (!containerValue.isBool())
            return false;
        isContainer = containerValue.toBool();
    }

    // 入口脚本必须是插件目录内存存在的相对路径，禁止绝对路径与 .. 越界
    const QJsonValue scriptValue = object.value(QStringLiteral("script"));
    if (!scriptValue.isString())
        return false;
    const QString script = scriptValue.toString().trimmed();
    if (script.isEmpty() || QDir::isAbsolutePath(script))
        return false;
    const QString cleanScript = QDir::cleanPath(script);
    if (cleanScript == QLatin1String(".") || cleanScript == QLatin1String("..")
        || cleanScript.startsWith(QLatin1String("../")))
        return false;
    const QString scriptPath = pluginDir.absoluteFilePath(cleanScript);
    const QFileInfo scriptInfo(scriptPath);
    if (!scriptInfo.exists() || !scriptInfo.isFile())
        return false;
    const QString directoryPrefix = pluginDir.absolutePath() + QLatin1Char('/');
    if (!scriptInfo.absoluteFilePath().startsWith(directoryPrefix, Qt::CaseInsensitive))
        return false;

    PluginInfo parsed;
    parsed.id = id;
    parsed.instanceId = instanceId;
    parsed.name = name;
    parsed.description = description;
    parsed.translationContext = translationContext;
    parsed.resizable = resizableValue.toBool();
    parsed.isContainer = isContainer;
    parsed.directory = pluginDir.absolutePath();
    parsed.script = cleanScript;
    parsed.scriptPath = scriptInfo.absoluteFilePath();
    parsed.sourceUrl = QUrl::fromLocalFile(parsed.scriptPath);

    if (!parseTitleBarRule(object, parsed))
        return false;
    if (!readOptionalBool(object, QStringLiteral("backgroundVisible"), true,
                          parsed.backgroundVisible)
        || !readOptionalBool(object, QStringLiteral("usesFileIcon"), false,
                             parsed.usesFileIcon))
        return false;

    if (!readPositiveNumber(object, QStringLiteral("width"), parsed.width)
        || !readPositiveNumber(object, QStringLiteral("height"), parsed.height))
        return false;

    if (object.contains(QStringLiteral("minWidth"))) {
        if (!readPositiveNumber(object, QStringLiteral("minWidth"), parsed.minWidth))
            return false;
    } else {
        parsed.minWidth = parsed.width;
    }
    if (object.contains(QStringLiteral("minHeight"))) {
        if (!readPositiveNumber(object, QStringLiteral("minHeight"), parsed.minHeight))
            return false;
    } else {
        parsed.minHeight = parsed.height;
    }
    if (!readOptionalNonNegative(object, QStringLiteral("maxWidth"), parsed.maxWidth)
        || !readOptionalNonNegative(object, QStringLiteral("maxHeight"), parsed.maxHeight))
        return false;

    if (parsed.minWidth > parsed.width || parsed.minHeight > parsed.height)
        return false;
    if (parsed.maxWidth > 0.0 && parsed.maxWidth < parsed.width)
        return false;
    if (parsed.maxHeight > 0.0 && parsed.maxHeight < parsed.height)
        return false;

    info = parsed;
    return true;
}

bool PluginRegistry::copyDirectoryRecursively(const QString &source, const QString &destination)
{
    // 递归复制模板完整目录（保留脚本与图片/图标等资源）；任一步失败由调用方清理半成品
    const QDir sourceDir(source);
    if (!sourceDir.exists())
        return false;
    const QString destPath = QDir(destination).absolutePath();
    if (!QDir().mkpath(destPath))
        return false;

    QDirIterator it(sourceDir.absolutePath(),
                    QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo entry = it.fileInfo();
        const QString relative = sourceDir.relativeFilePath(entry.absoluteFilePath());
        const QString target = QDir(destPath).absoluteFilePath(relative);
        if (entry.isDir()) {
            if (!QDir().mkpath(target))
                return false;
        } else if (entry.isFile()) {
            if (!QDir().mkpath(QFileInfo(target).absolutePath()))
                return false;
            if (!QFile::copy(entry.absoluteFilePath(), target))
                return false;
        }
    }
    return true;
}

QList<PluginRegistry::PluginInfo> PluginRegistry::templates() const
{
    return m_templates;
}

QStringList PluginRegistry::templateIds() const
{
    QStringList ids;
    ids.reserve(m_templates.size());
    for (const PluginInfo &info : m_templates)
        ids.append(info.id);
    return ids;
}

bool PluginRegistry::containsTemplate(const QString &templateId) const
{
    return m_templateIndex.contains(templateId);
}

const PluginRegistry::PluginInfo *PluginRegistry::templateInfo(const QString &templateId) const
{
    const auto it = m_templateIndex.constFind(templateId);
    if (it == m_templateIndex.constEnd())
        return nullptr;
    return &it.value();
}

QStringList PluginRegistry::builtinIds() const
{
    QStringList ids = m_builtinIndex.keys();
    ids.sort();
    return ids;
}

bool PluginRegistry::containsBuiltin(const QString &pluginId) const
{
    return m_builtinIndex.contains(pluginId);
}

const PluginRegistry::PluginInfo *PluginRegistry::builtinInfo(const QString &pluginId) const
{
    const auto it = m_builtinIndex.constFind(pluginId);
    if (it == m_builtinIndex.constEnd())
        return nullptr;
    return &it.value();
}

QString PluginRegistry::localizedName(const QString &pluginId) const
{
    const PluginInfo *info = templateInfo(pluginId);
    if (!info)
        info = builtinInfo(pluginId);
    if (!info)
        return {};
    return translateField(*info, info->name);
}

QString PluginRegistry::localizedDescription(const QString &pluginId) const
{
    const PluginInfo *info = templateInfo(pluginId);
    if (!info)
        info = builtinInfo(pluginId);
    if (!info)
        return {};
    return translateField(*info, info->description);
}

QStringList PluginRegistry::instanceIds() const
{
    QStringList ids = m_instanceIndex.keys();
    ids.sort();
    return ids;
}

bool PluginRegistry::containsInstance(const QString &instanceId) const
{
    return m_instanceIndex.contains(instanceId);
}

const PluginRegistry::PluginInfo *PluginRegistry::instanceInfo(const QString &instanceId) const
{
    const auto it = m_instanceIndex.constFind(instanceId);
    if (it == m_instanceIndex.constEnd())
        return nullptr;
    return &it.value();
}

QString PluginRegistry::installInstance(const QString &templateId)
{
    // 复制模板为唯一实例目录 <id>-<8位hex>；复制或清单校验失败时清理半成品并返回空
    if (m_instancesDirectory.isEmpty())
        return {};
    const PluginInfo *template_ = templateInfo(templateId);
    if (!template_)
        return {};

    const QDir root(m_instancesDirectory);
    if (!root.exists() && !QDir().mkpath(root.absolutePath()))
        return {};

    for (int attempt = 0; attempt < 64; ++attempt) {
        const QString suffix =
            QUuid::createUuid().toString(QUuid::Id128).left(8);
        const QString instanceId = templateId + QLatin1Char('-') + suffix;
        const QString target = root.absoluteFilePath(instanceId);
        if (QFileInfo::exists(target))
            continue;
        if (!copyDirectoryRecursively(template_->directory, target)) {
            QDir(target).removeRecursively();
            qCWarning(lcCore) << "Failed to copy plugin template:" << templateId;
            return {};
        }
        PluginInfo parsed;
        if (!parseManifest(target, true, parsed) || parsed.id != templateId) {
            QDir(target).removeRecursively();
            qCWarning(lcCore) << "Invalid installed plugin instance:" << instanceId;
            return {};
        }
        m_instanceIndex.insert(instanceId, parsed);
        return instanceId;
    }
    return {};
}

bool PluginRegistry::removeInstance(const QString &instanceId)
{
    const auto it = m_instanceIndex.constFind(instanceId);
    if (it == m_instanceIndex.constEnd())
        return false;
    const QString directory = it->directory;
    m_instanceIndex.erase(it);
    if (!QDir(directory).removeRecursively()) {
        qCWarning(lcCore) << "Failed to remove plugin instance directory:" << directory;
        return false;
    }
    return true;
}

QString PluginRegistry::localizedInstanceName(const QString &instanceId) const
{
    const PluginInfo *info = instanceInfo(instanceId);
    if (!info)
        return {};
    return translateField(*info, info->name);
}

QString PluginRegistry::localizedInstanceDescription(const QString &instanceId) const
{
    const PluginInfo *info = instanceInfo(instanceId);
    if (!info)
        return {};
    return translateField(*info, info->description);
}
