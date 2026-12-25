#pragma once

#include "PluginRegistry.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QSizeF>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QJSEngine;
class QQmlEngine;

class DesktopLayout : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList availablePlugins READ availablePlugins NOTIFY availablePluginsChanged)

public:
    enum Role {
        PluginIdRole = Qt::UserRole + 1,
        InstanceIdRole,
        PluginNameRole,
        PosXRole,
        PosYRole,
        ItemWidthRole,
        ItemHeightRole,
        ResizableRole,
        WidgetSourceRole,
        IsContainerRole,
        ChildrenRole,
        CollapsedRole,
        TitleBarVisibleRole,
        BackgroundVisibleRole,
        IconSourceRole,
        FolderEntriesRole,
    };

    // 文件夹列表过滤条件：按扩展名过滤（空=全部）并可递归遍历子文件夹
    struct FolderFilter {
        QStringList extensions;
        bool recursive = false;

        bool operator==(const FolderFilter &other) const = default;
    };

    explicit DesktopLayout(const QString &filePath, const QString &templateDirectory,
                           const QString &userPluginDirectory = QString(),
                           QObject *parent = nullptr);
    ~DesktopLayout() override;

    static DesktopLayout *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString defaultFilePath();
    static QString defaultTemplateDirectory();
    static QString defaultUserPluginDirectory();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantList availablePlugins() const;

    Q_INVOKABLE void addPlugin(const QString &pluginId);
    Q_INVOKABLE int dropUrls(const QVariantList &urls, qreal dropX, qreal dropY,
                             qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void beginItemDrag(int row);
    Q_INVOKABLE void moveItem(int row, qreal x, qreal y, bool commit);
    Q_INVOKABLE void commitItemPosition(int row);
    Q_INVOKABLE void finishItemDrop(int row, qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void finishChildDrag(int containerRow, int childIndex, qreal dropX, qreal dropY,
                                     qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void setCollapsed(int row, bool collapsed);
    Q_INVOKABLE void setChildCollapsed(int containerRow, int childIndex, bool collapsed);
    Q_INVOKABLE void removeItem(int row);
    Q_INVOKABLE void removeChild(int containerRow, int childIndex);
    Q_INVOKABLE QVariantMap snapPosition(int row, qreal x, qreal y, qreal viewportWidth,
                                         qreal viewportHeight) const;
    Q_INVOKABLE QVariantMap resizeItem(int row, qreal startX, qreal startY, qreal startWidth,
                                       qreal startHeight, qreal dx, qreal dy, const QString &handle,
                                       qreal viewportWidth, qreal viewportHeight, bool commit);
    Q_INVOKABLE QVariantMap resizeChild(int row, int childIndex, qreal startWidth,
                                        qreal startHeight, qreal dx, qreal dy,
                                        const QString &handle, qreal viewportWidth,
                                        qreal viewportHeight, bool commit);
    Q_INVOKABLE QVariantMap folderSettingsData(int row, int childIndex) const;
    Q_INVOKABLE QVariantMap applyFolderSettings(int row, int childIndex,
                                                const QVariantMap &settings);

    QStringList activePluginIds() const;
    void retranslate();

signals:
    void availablePluginsChanged();

private:
    struct Child {
        QString pluginId;
        QString instanceId;
        qreal width = 0.0;
        qreal height = 0.0;
        bool collapsed = false;
        QString path;
        // 文件夹绑定的额外目录（主目录仍为 path，决定插件名称与图标）
        QStringList extraPaths;
        FolderFilter filter;
    };

    struct Item {
        QString pluginId;
        QString instanceId;
        qreal x = 0.0;
        qreal y = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        bool collapsed = false;
        QList<Child> children;
        QList<QPointF> childPositions;
        QString path;
        QStringList extraPaths;
        FolderFilter filter;
    };

    // 模板或内置插件的基础信息（不含实例覆盖），供添加/拖入/加载解析
    const PluginRegistry::PluginInfo *baseInfoFor(const QString &pluginId) const;
    const PluginRegistry::PluginInfo *infoFor(const QString &instanceId,
                                              const QString &pluginId) const;
    const PluginRegistry::PluginInfo *containerPluginInfo() const;
    bool isContainer(const Item &item) const;
    bool titleBarVisibleFor(const QString &instanceId, const QString &pluginId, qreal width,
                            qreal height) const;
    bool backgroundVisibleFor(const QString &instanceId, const QString &pluginId) const;
    bool usesFileIconFor(const QString &instanceId, const QString &pluginId) const;
    QUrl iconSourceFor(const QString &instanceId, const QString &pluginId,
                       const QString &path) const;
    QVariantList folderEntriesFor(const QString &pluginId, const QString &path,
                                  const QStringList &extraPaths,
                                  const FolderFilter &filter) const;
    void relayout(Item &item) const;
    Item dissolveContainer(const Item &container) const;
    bool normalizeContainerAfterRemoval(QList<Item> &working, int containerRow,
                                        const QSizeF &viewport) const;
    QVariantList childrenData(const Item &item) const;
    QVariantMap childRectMap(const Item &item, int childIndex) const;
    void applyWorking(const QList<Item> &working, bool structural);
    static QSet<QString> referencedInstanceIds(const QList<Item> &items);
    void cleanupRemovedInstances(const QList<Item> &before, const QList<Item> &after);
    void resolveDrop(QList<Item> &items, int movedRow, qreal viewportWidth, qreal viewportHeight,
                     bool &structural, const QPointF &dragOrigin, bool hasDragOrigin);
    bool tryReorderSlightOverlap(QList<Item> &items, int movedRow, const QPointF &dragOrigin,
                                 qreal viewportWidth, qreal viewportHeight) const;
    void resolveContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                  qreal viewportHeight);
    void resolveNewContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                     qreal viewportHeight);
    void flushCommit(bool commit);

    QString displayNameFor(const QString &instanceId, const QString &pluginId,
                           const QString &path) const;
    static QVariantMap rectToMap(const QRectF &rect);
    qreal cardLabelExtraHeight(const QString &instanceId, const QString &pluginId,
                               const QString &path, qreal width, qreal height) const;
    qreal effectiveHeight(const Item &item) const;
    qreal effectiveChildHeight(const Child &child) const;
    QRectF itemRect(const Item &item) const;
    void load();
    void save() const;

    QString m_filePath;
    std::unique_ptr<PluginRegistry> m_registry;
    QList<Item> m_items;
    // 名称换行额外高度缓存（键：显示名称 + 卡片宽度）；拖动/缩放每帧计算有效高度时避免重复文字排版
    mutable QHash<QString, qreal> m_labelExtraCache;
    // 文件夹列表条目缓存（键：绑定路径 + 过滤条件）；仅在设置变更时清空，不轮询目录
    mutable QHash<QString, QVariantList> m_folderEntriesCache;
    bool m_dirty = false;
    int m_dragRow = -1;
    QPointF m_dragOrigin;

    static DesktopLayout *s_instance;
};
