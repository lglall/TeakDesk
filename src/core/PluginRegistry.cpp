#include "PluginRegistry.h"

#include "Logging.h"
#include "plugin/TeakDeskPlugin.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QPluginLoader>
#include <QtAlgorithms>

namespace {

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

QString findLibrary(const QDir &pluginDir, const QString &pluginId)
{
    // 跨平台动态库后缀匹配（Windows .dll / macOS .dylib / Linux .so*），按命名约定定位插件库
    const QString stem = QStringLiteral("teakdesk_plugin_%1").arg(pluginId);
    const QStringList files = pluginDir.entryList(QDir::Files, QDir::Name);
    for (const QString &name : files) {
        const bool libraryFile = name.endsWith(QLatin1String(".dll"), Qt::CaseInsensitive)
                                 || name.endsWith(QLatin1String(".dylib"), Qt::CaseInsensitive)
                                 || name.contains(QLatin1String(".so"));
        if (libraryFile && name.contains(stem))
            return pluginDir.absoluteFilePath(name);
    }
    return {};
}

} // namespace

PluginRegistry::PluginRegistry(const QString &pluginsDirectory)
    : m_directory(pluginsDirectory)
{
    scan();
}

PluginRegistry::~PluginRegistry()
{
    qDeleteAll(m_loaders);
    m_loaders.clear();
    m_instances.clear();
}

void PluginRegistry::scan()
{
    // 仅扫描 plugin.json 与库文件存在性，不调用 QPluginLoader::load()，满足按需加载约束
    m_plugins.clear();
    m_index.clear();

    QDir root(m_directory);
    if (!root.exists())
        return;

    const QStringList dirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &dirName : dirs) {
        const QDir pluginDir(root.absoluteFilePath(dirName));
        if (!QFileInfo::exists(pluginDir.absoluteFilePath(QStringLiteral("plugin.json"))))
            continue;
        PluginInfo info;
        if (!parseManifest(pluginDir.absolutePath(), dirName, info)) {
            qCWarning(lcCore) << "Skipping invalid plugin manifest:" << pluginDir.absolutePath();
            continue;
        }
        info.libraryPath = findLibrary(pluginDir, info.id);
        if (info.libraryPath.isEmpty()) {
            qCWarning(lcCore) << "Skipping plugin without library:" << info.id;
            continue;
        }
        m_plugins.append(info);
        m_index.insert(info.id, info);
    }
}

bool PluginRegistry::parseManifest(const QString &directory, const QString &directoryName,
                                   PluginInfo &info)
{
    // 校验清单字段完整性与尺寸约束；任何非法字段都跳过整个插件目录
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
    if (id.isEmpty() || id != directoryName)
        return false;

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

    PluginInfo parsed;
    parsed.id = id;
    parsed.name = name;
    parsed.description = description;
    parsed.translationContext = translationContext;
    parsed.resizable = resizableValue.toBool();
    parsed.isContainer = isContainer;
    parsed.directory = directory;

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

QList<PluginRegistry::PluginInfo> PluginRegistry::plugins() const
{
    return m_plugins;
}

QStringList PluginRegistry::pluginIds() const
{
    QStringList ids;
    ids.reserve(m_plugins.size());
    for (const PluginInfo &info : m_plugins)
        ids.append(info.id);
    return ids;
}

bool PluginRegistry::contains(const QString &pluginId) const
{
    return m_index.contains(pluginId);
}

const PluginRegistry::PluginInfo *PluginRegistry::pluginInfo(const QString &pluginId) const
{
    const auto it = m_index.constFind(pluginId);
    if (it == m_index.constEnd())
        return nullptr;
    return &it.value();
}

QString PluginRegistry::localizedName(const QString &pluginId) const
{
    const PluginInfo *info = pluginInfo(pluginId);
    if (!info)
        return {};
    return QCoreApplication::translate(info->translationContext.toUtf8().constData(),
                                       info->name.toUtf8().constData());
}

QString PluginRegistry::localizedDescription(const QString &pluginId) const
{
    const PluginInfo *info = pluginInfo(pluginId);
    if (!info)
        return {};
    return QCoreApplication::translate(info->translationContext.toUtf8().constData(),
                                       info->description.toUtf8().constData());
}

TeakDeskPlugin *PluginRegistry::load(const QString &pluginId)
{
    // 同一插件只加载一次；校验 IID 与 pluginId 防止旧版/错配动态库注入宿主
    if (TeakDeskPlugin *existing = loadedPlugin(pluginId))
        return existing;

    const PluginInfo *info = pluginInfo(pluginId);
    if (!info)
        return nullptr;

    auto *loader = new QPluginLoader(info->libraryPath);
    const QJsonObject meta = loader->metaData();
    if (meta.value(QStringLiteral("IID")).toString() != QLatin1String(TeakDeskPlugin_iid)) {
        qCWarning(lcCore) << "Plugin IID mismatch:" << pluginId;
        delete loader;
        return nullptr;
    }

    QObject *instance = loader->instance();
    if (!instance) {
        qCWarning(lcCore) << "Failed to load plugin" << pluginId << loader->errorString();
        delete loader;
        return nullptr;
    }

    auto *plugin = qobject_cast<TeakDeskPlugin *>(instance);
    if (!plugin || plugin->pluginId() != pluginId) {
        qCWarning(lcCore) << "Plugin interface mismatch:" << pluginId;
        delete loader;
        return nullptr;
    }

    m_loaders.insert(pluginId, loader);
    m_instances.insert(pluginId, plugin);
    return plugin;
}

TeakDeskPlugin *PluginRegistry::loadedPlugin(const QString &pluginId) const
{
    return m_instances.value(pluginId, nullptr);
}

bool PluginRegistry::isLoaded(const QString &pluginId) const
{
    return m_instances.contains(pluginId);
}

QStringList PluginRegistry::loadedPluginIds() const
{
    return m_instances.keys();
}
