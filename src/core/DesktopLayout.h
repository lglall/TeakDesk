#pragma once

#include "PluginRegistry.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QJSEngine;
class QQmlEngine;
class TeakDeskPlugin;

class DesktopLayout : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList availablePlugins READ availablePlugins NOTIFY availablePluginsChanged)

public:
    enum Role {
        PluginIdRole = Qt::UserRole + 1,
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
    };

    explicit DesktopLayout(const QString &filePath, const QString &pluginsDirectory,
                           QObject *parent = nullptr);
    ~DesktopLayout() override;

    static DesktopLayout *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString defaultFilePath();
    static QString defaultPluginDirectory();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QVariantList availablePlugins() const;

    Q_INVOKABLE void addPlugin(const QString &pluginId);
    Q_INVOKABLE void beginItemDrag(int row);
    Q_INVOKABLE void moveItem(int row, qreal x, qreal y, bool commit);
    Q_INVOKABLE void commitItemPosition(int row);
    Q_INVOKABLE void finishItemDrop(int row, qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void finishChildDrag(int containerRow, int childIndex, qreal dropX, qreal dropY,
                                     qreal viewportWidth, qreal viewportHeight);
    Q_INVOKABLE void setCollapsed(int row, bool collapsed);
    Q_INVOKABLE void setChildCollapsed(int containerRow, int childIndex, bool collapsed);
    Q_INVOKABLE QVariantMap snapPosition(int row, qreal x, qreal y, qreal viewportWidth,
                                         qreal viewportHeight) const;
    Q_INVOKABLE QVariantMap resizeItem(int row, qreal startX, qreal startY, qreal startWidth,
                                       qreal startHeight, qreal dx, qreal dy, const QString &handle,
                                       qreal viewportWidth, qreal viewportHeight, bool commit);
    Q_INVOKABLE QVariantMap resizeChild(int row, int childIndex, qreal startWidth,
                                        qreal startHeight, qreal dx, qreal dy,
                                        const QString &handle, qreal viewportWidth,
                                        qreal viewportHeight, bool commit);

    QStringList loadedPluginIds() const;
    void retranslate();

signals:
    void availablePluginsChanged();

private:
    struct Child {
        QString pluginId;
        qreal width = 0.0;
        qreal height = 0.0;
        bool collapsed = false;
    };

    struct Item {
        QString pluginId;
        qreal x = 0.0;
        qreal y = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        bool collapsed = false;
        QList<Child> children;
        QList<QPointF> childPositions;
    };

    const PluginRegistry::PluginInfo *containerPluginInfo() const;
    bool isContainer(const Item &item) const;
    void relayout(Item &item) const;
    Item dissolveContainer(const Item &container) const;
    QVariantList childrenData(const Item &item) const;
    QVariantMap childRectMap(const Item &item, int childIndex) const;
    void applyWorking(const QList<Item> &working, bool structural);
    void resolveDrop(QList<Item> &items, int movedRow, qreal viewportWidth, qreal viewportHeight,
                     bool &structural, const QPointF &dragOrigin, bool hasDragOrigin);
    bool tryReorderSlightOverlap(QList<Item> &items, int movedRow, const QPointF &dragOrigin,
                                 qreal viewportWidth, qreal viewportHeight) const;
    void resolveContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                  qreal viewportHeight);
    void resolveNewContainerOverlaps(QList<Item> &items, int containerRow, qreal viewportWidth,
                                     qreal viewportHeight);
    void flushCommit(bool commit);

    QString displayNameFor(const QString &pluginId) const;
    static QVariantMap rectToMap(const QRectF &rect);
    static qreal effectiveHeight(const Item &item);
    static qreal effectiveChildHeight(const Child &child);
    static QRectF itemRect(const Item &item);
    void load();
    void save() const;

    QString m_filePath;
    std::unique_ptr<PluginRegistry> m_registry;
    QList<Item> m_items;
    bool m_dirty = false;
    int m_dragRow = -1;
    QPointF m_dragOrigin;

    static DesktopLayout *s_instance;
};
