#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

class PluginRegistry
{
public:
    enum class TitleBarRule {
        Always,
        Never,
        SizeThreshold,
    };

    struct PluginInfo {
        QString id;
        QString instanceId;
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
        bool isBuiltin = false;
        QString directory;
        QString script;
        QString scriptPath;
        // 模板/实例为入口脚本本地文件 URL；内置插件为应用 qrc 资源 URL
        QUrl sourceUrl;
        TitleBarRule titleBarRule = TitleBarRule::Always;
        qreal titleBarWidth = 0.0;
        qreal titleBarHeight = 0.0;
        bool backgroundVisible = true;
        bool usesFileIcon = false;

        QUrl widgetSource() const { return sourceUrl; }
        // 清单 titleBarVisible 规则：SizeThreshold 表示宽 > 阈值或高 > 阈值时显示
        bool titleBarVisible(qreal width, qreal height) const;
    };

    PluginRegistry(const QString &templatesDirectory, const QString &instancesDirectory);
    ~PluginRegistry();
    Q_DISABLE_COPY_MOVE(PluginRegistry)

    // 模板目录只读：打开插件市场时重新扫描，不复制任何模板
    void refreshTemplates();
    QList<PluginInfo> templates() const;
    QStringList templateIds() const;
    bool containsTemplate(const QString &templateId) const;
    const PluginInfo *templateInfo(const QString &templateId) const;
    // 名称/描述查询同时支持模板与内置插件（如 file / folder）
    QString localizedName(const QString &pluginId) const;
    QString localizedDescription(const QString &pluginId) const;

    // 内置插件（文件 / 文件夹）：随应用编译，不进入模板目录、不复制实例目录
    QStringList builtinIds() const;
    bool containsBuiltin(const QString &pluginId) const;
    const PluginInfo *builtinInfo(const QString &pluginId) const;

    // 用户插件目录中已安装的实例：目录名即 instanceId（<id>-<8位hex>）
    QStringList instanceIds() const;
    bool containsInstance(const QString &instanceId) const;
    const PluginInfo *instanceInfo(const QString &instanceId) const;
    QString installInstance(const QString &templateId);
    bool removeInstance(const QString &instanceId);
    QString localizedInstanceName(const QString &instanceId) const;
    QString localizedInstanceDescription(const QString &instanceId) const;

private:
    void buildBuiltins();
    void scanInstances();
    static bool parseManifest(const QString &directory, bool instance, PluginInfo &info);
    static bool copyDirectoryRecursively(const QString &source, const QString &destination);

    QString m_templatesDirectory;
    QString m_instancesDirectory;
    QList<PluginInfo> m_templates;
    QHash<QString, PluginInfo> m_templateIndex;
    QHash<QString, PluginInfo> m_builtinIndex;
    QHash<QString, PluginInfo> m_instanceIndex;
};
