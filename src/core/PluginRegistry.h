#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QPluginLoader;
class TeakDeskPlugin;

class PluginRegistry
{
public:
    struct PluginInfo {
        QString id;
        QString name;
        QString description;
        QString translationContext;
        qreal width = 0.0;
        qreal height = 0.0;
        bool resizable = false;
        qreal minWidth = 0.0;
        qreal minHeight = 0.0;
        qreal maxWidth = 0.0;
        qreal maxHeight = 0.0;
        bool isContainer = false;
        QString directory;
        QString libraryPath;
    };

    explicit PluginRegistry(const QString &pluginsDirectory);
    ~PluginRegistry();
    Q_DISABLE_COPY_MOVE(PluginRegistry)

    QList<PluginInfo> plugins() const;
    QStringList pluginIds() const;
    bool contains(const QString &pluginId) const;
    const PluginInfo *pluginInfo(const QString &pluginId) const;

    QString localizedName(const QString &pluginId) const;
    QString localizedDescription(const QString &pluginId) const;

    TeakDeskPlugin *load(const QString &pluginId);
    TeakDeskPlugin *loadedPlugin(const QString &pluginId) const;
    bool isLoaded(const QString &pluginId) const;
    QStringList loadedPluginIds() const;

private:
    void scan();
    static bool parseManifest(const QString &directory, const QString &directoryName,
                              PluginInfo &info);

    QString m_directory;
    QList<PluginInfo> m_plugins;
    QHash<QString, PluginInfo> m_index;
    QHash<QString, QPluginLoader *> m_loaders;
    QHash<QString, TeakDeskPlugin *> m_instances;
};
