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
    Q_PROPERTY(int currentPage READ currentPage NOTIFY currentPageChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pageCountChanged)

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
    int currentPage() const { return m_currentPage; }
    int pageCount() const { return m_pageCount; }

    Q_INVOKABLE void setCurrentPage(int page);
    Q_INVOKABLE void addPlugin(const QString &pluginId);
    Q_INVOKABLE int dropUrls(const QVariantList &urls, qreal dropX, qreal dropY,
                             qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void beginItemDrag(int row);
    Q_INVOKABLE void moveItem(int row, qreal x, qreal y, bool commit);
    Q_INVOKABLE void commitItemPosition(int row);
    Q_INVOKABLE void finishItemDrop(int row, qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void finishChildDrag(int containerRow, int childIndex, qreal dropX, qreal dropY,
                                     qreal viewportWidth, qreal viewportHeight);
    // 文件夹列表文件条目拖到文件夹外：真实文件移动到 <数据目录>/desktop（同名自动重命名），
    // 并在落点创建 file 插件；row/childIndex 语义与 folderSettingsData 一致（childIndex < 0 为顶层）
    Q_INVOKABLE bool dropFolderEntryToDesktop(int row, int childIndex, const QString &entryPath,
                                              qreal dropX, qreal dropY, qreal viewportWidth,
                                              qreal viewportHeight);
    // 文件夹列表条目双击打开：校验目标文件夹未折叠、条目仍在当前列表且文件系统存在
    // （文件与子文件夹均可），通过后发 folderEntryOpenRequested(绝对路径)，由 AppController 调系统默认程序
    Q_INVOKABLE bool openFolderEntry(int row, int childIndex, const QString &entryPath);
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
    // 数据目录（由 AppController 从 AppSettings 注入）：用于拖出文件的 desktop 子目录；空值回退 AppDataLocation
    void setDataDirectory(const QString &dataDirectory);
    QString dataDirectory() const { return m_dataDirectory; }

signals:
    void availablePluginsChanged();
    void currentPageChanged();
    void pageCountChanged();
    // 文件夹条目双击打开请求（已通过 C++ 校验的本地绝对路径），由 AppController 调起系统默认程序
    void folderEntryOpenRequested(const QString &path);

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
    // 查找文件落点深度重叠的文件夹（顶层或未折叠容器子项，且已绑定主目录）；用于文件拖入文件夹前拦截
    bool findFolderDropTarget(const QList<Item> &items, const QRectF &dropRect,
                              QString *folderPath) const;
    // 解析目标文件夹插件绑定（顶层或未折叠容器子项；要求主目录非空）；用于列表拖出/双击打开
    bool folderBindingAt(int row, int childIndex, QString *folderPath, QStringList *extraPaths,
                         FolderFilter *filter, QRectF *folderRect) const;
    // 校验条目仍在当前文件夹列表（fileOnly=true 时拒绝子文件夹），返回规范绝对路径
    QString resolveFolderEntry(int row, int childIndex, const QString &entryPath,
                               bool fileOnly) const;
    void resolveContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                  qreal viewportHeight);
    void resolveNewContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                     qreal viewportHeight);
    void flushCommit(bool commit);
    // 当前页删除最后一个插件后压缩页序并把当前页落到新的末尾空页
    void compactAfterCurrentPageEmptied();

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
    QString m_dataDirectory;
    std::unique_ptr<PluginRegistry> m_registry;
    // m_items 始终只保存当前桌面页；其余页按页号缓存在 m_inactivePages，切页时互换并按页持久化。
    // 页序不变量：0..pageCount-2 为有插件的连续页，pageCount-1 始终是末尾空页（空桌面 1 页）
    QList<Item> m_items;
    QHash<int, QList<Item>> m_inactivePages;
    int m_currentPage = 0;
    int m_pageCount = 1;
    // 名称换行额外高度缓存（键：显示名称 + 卡片宽度）；拖动/缩放每帧计算有效高度时避免重复文字排版
    mutable QHash<QString, qreal> m_labelExtraCache;
    // 文件夹列表条目缓存（键：绑定路径 + 过滤条件）；仅在设置变更时清空，不轮询目录
    mutable QHash<QString, QVariantList> m_folderEntriesCache;
    bool m_dirty = false;
    int m_dragRow = -1;
    QPointF m_dragOrigin;

    static DesktopLayout *s_instance;
};
