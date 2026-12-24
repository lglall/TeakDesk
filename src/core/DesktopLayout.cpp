#include "DesktopLayout.h"

#include "DesktopPlacement.h"
#include "DesktopResize.h"
#include "DesktopSnap.h"
#include "plugin/TeakDeskPlugin.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

namespace {

constexpr qreal kDefaultInset = 24.0;
constexpr int kDefaultColumns = 2;
constexpr int kDefaultRows = 4;
constexpr qreal kDefaultColumnStep = 248.0;
constexpr qreal kDefaultRowStep = 176.0;

constexpr qreal kPluginHeader = 24.0;
constexpr qreal kContainerPadding = 8.0;
constexpr qreal kContainerGap = 8.0;
constexpr qreal kDefaultContainerWidth = 360.0;
constexpr qreal kDefaultContainerHeight = 120.0;

qreal clampPersistedSize(qreal value, qreal fallback, qreal minSize, qreal maxSize)
{
    if (!qIsFinite(value) || value <= 0.0)
        return fallback;
    const qreal lower = qMax<qreal>(0.0, minSize);
    if (maxSize > 0.0)
        return qBound(lower, value, qMax(lower, maxSize));
    return qMax(lower, value);
}

} // namespace

DesktopLayout *DesktopLayout::s_instance = nullptr;

DesktopLayout *DesktopLayout::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString DesktopLayout::defaultFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/desktop.json");
}

QString DesktopLayout::defaultPluginDirectory()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates{appDir + QStringLiteral("/plugins")};
#if defined(Q_OS_MACOS)
    candidates.append(appDir + QStringLiteral("/../PlugIns/plugins"));
    candidates.append(appDir + QStringLiteral("/../../../plugins"));
#elif defined(Q_OS_LINUX)
    candidates.append(appDir + QStringLiteral("/../lib/teakdesk/plugins"));
#endif
    for (const QString &candidate : candidates) {
        const QDir dir(candidate);
        if (dir.exists())
            return dir.absolutePath();
    }
    return QDir(candidates.first()).absolutePath();
}

DesktopLayout::DesktopLayout(const QString &filePath, const QString &pluginsDirectory,
                             QObject *parent)
    : QAbstractListModel(parent)
    , m_filePath(filePath)
    , m_registry(std::make_unique<PluginRegistry>(pluginsDirectory))
{
    s_instance = this;
    load();
}

DesktopLayout::~DesktopLayout()
{
    if (s_instance == this)
        s_instance = nullptr;
}

int DesktopLayout::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(m_items.size());
}

QVariant DesktopLayout::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    const Item &item = m_items.at(index.row());
    switch (role) {
    case PluginIdRole:
        return item.pluginId;
    case PluginNameRole:
        return displayNameFor(item.pluginId);
    case PosXRole:
        return item.x;
    case PosYRole:
        return item.y;
    case ItemWidthRole:
        return item.width;
    case ItemHeightRole:
        return effectiveHeight(item);
    case ResizableRole: {
        const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(item.pluginId);
        return info && info->resizable;
    }
    case WidgetSourceRole: {
        if (TeakDeskPlugin *plugin = m_registry->loadedPlugin(item.pluginId))
            return plugin->widgetSource();
        return QUrl();
    }
    case IsContainerRole:
        return isContainer(item);
    case ChildrenRole:
        return childrenData(item);
    case CollapsedRole:
        return item.collapsed;
    default:
        return {};
    }
}

QHash<int, QByteArray> DesktopLayout::roleNames() const
{
    return {
        {PluginIdRole, QByteArrayLiteral("pluginId")},
        {PluginNameRole, QByteArrayLiteral("pluginName")},
        {PosXRole, QByteArrayLiteral("posX")},
        {PosYRole, QByteArrayLiteral("posY")},
        {ItemWidthRole, QByteArrayLiteral("itemWidth")},
        {ItemHeightRole, QByteArrayLiteral("itemHeight")},
        {ResizableRole, QByteArrayLiteral("resizable")},
        {WidgetSourceRole, QByteArrayLiteral("widgetSource")},
        {IsContainerRole, QByteArrayLiteral("isContainer")},
        {ChildrenRole, QByteArrayLiteral("children")},
        {CollapsedRole, QByteArrayLiteral("collapsed")},
    };
}

QVariantList DesktopLayout::availablePlugins() const
{
    QVariantList result;
    const QList<PluginRegistry::PluginInfo> plugins = m_registry->plugins();
    for (const PluginRegistry::PluginInfo &info : plugins) {
        if (info.isContainer)
            continue;
        result.append(QVariantMap{
            {QStringLiteral("pluginId"), info.id},
            {QStringLiteral("name"), m_registry->localizedName(info.id)},
            {QStringLiteral("description"), m_registry->localizedDescription(info.id)},
            {QStringLiteral("width"), info.width},
            {QStringLiteral("height"), info.height},
            {QStringLiteral("resizable"), info.resizable},
            {QStringLiteral("minWidth"), info.minWidth},
            {QStringLiteral("minHeight"), info.minHeight},
            {QStringLiteral("maxWidth"), info.maxWidth},
            {QStringLiteral("maxHeight"), info.maxHeight},
        });
    }
    return result;
}

void DesktopLayout::addPlugin(const QString &pluginId)
{
    const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(pluginId);
    if (!info || info->isContainer || !m_registry->load(pluginId))
        return;

    const int count = static_cast<int>(m_items.size());
    const int column = count % kDefaultColumns;
    const int row = (count / kDefaultColumns) % kDefaultRows;

    Item item;
    item.pluginId = pluginId;
    item.x = kDefaultInset + column * kDefaultColumnStep;
    item.y = kDefaultInset + row * kDefaultRowStep;
    item.width = info->width;
    item.height = info->height;
    relayout(item);

    beginInsertRows(QModelIndex(), count, count);
    m_items.append(item);
    endInsertRows();

    m_dirty = false;
    save();
}

void DesktopLayout::beginItemDrag(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    m_dragRow = row;
    m_dragOrigin = QPointF(m_items.at(row).x, m_items.at(row).y);
}

void DesktopLayout::moveItem(int row, qreal x, qreal y, bool commit)
{
    if (row < 0 || row >= m_items.size() || !qIsFinite(x) || !qIsFinite(y))
        return;
    Item &item = m_items[row];
    if (!commit && m_dragRow != row) {
        m_dragRow = row;
        m_dragOrigin = QPointF(item.x, item.y);
    }
    if (item.x != x || item.y != y) {
        item.x = x;
        item.y = y;
        const QModelIndex changed = index(row, 0);
        emit dataChanged(changed, changed, {PosXRole, PosYRole});
        m_dirty = true;
    }
    if (commit && m_dragRow == row)
        m_dragRow = -1;
    flushCommit(commit);
}

void DesktopLayout::commitItemPosition(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    if (m_dragRow == row)
        m_dragRow = -1;
    flushCommit(true);
}

void DesktopLayout::setCollapsed(int row, bool collapsed)
{
    if (row < 0 || row >= m_items.size())
        return;
    Item &item = m_items[row];
    if (item.collapsed == collapsed)
        return;
    item.collapsed = collapsed;
    const QModelIndex changed = index(row, 0);
    emit dataChanged(changed, changed, {CollapsedRole, ItemHeightRole});
    save();
}

void DesktopLayout::setChildCollapsed(int containerRow, int childIndex, bool collapsed)
{
    if (containerRow < 0 || containerRow >= m_items.size()
        || !isContainer(m_items.at(containerRow)))
        return;
    Item &container = m_items[containerRow];
    if (childIndex < 0 || childIndex >= container.children.size())
        return;
    Child &child = container.children[childIndex];
    if (child.collapsed == collapsed)
        return;
    child.collapsed = collapsed;
    relayout(container);
    const QModelIndex changed = index(containerRow, 0);
    emit dataChanged(changed, changed, {ChildrenRole, ItemWidthRole, ItemHeightRole});
    save();
}

void DesktopLayout::finishItemDrop(int row, qreal viewportWidth, qreal viewportHeight)
{
    if (row < 0 || row >= m_items.size())
        return;
    const bool hasDragOrigin = (m_dragRow == row);
    const QPointF dragOrigin = m_dragOrigin;
    m_dragRow = -1;
    if (!qIsFinite(viewportWidth) || !qIsFinite(viewportHeight) || viewportWidth <= 0.0
        || viewportHeight <= 0.0) {
        commitItemPosition(row);
        return;
    }

    QList<Item> working = m_items;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const QRectF clamped = DesktopPlacement::clampToViewport(itemRect(working.at(row)), viewport,
                                                             DesktopSnap::kGap);
    working[row].x = clamped.x();
    working[row].y = clamped.y();

    bool structural = false;
    resolveDrop(working, row, viewportWidth, viewportHeight, structural, dragOrigin,
                hasDragOrigin);

    const auto sameItem = [](const Item &a, const Item &b) {
        if (a.pluginId != b.pluginId || a.x != b.x || a.y != b.y || a.width != b.width
            || a.height != b.height || a.collapsed != b.collapsed)
            return false;
        if (a.children.size() != b.children.size())
            return false;
        for (int i = 0; i < a.children.size(); ++i) {
            const Child &ca = a.children.at(i);
            const Child &cb = b.children.at(i);
            if (ca.pluginId != cb.pluginId || ca.width != cb.width || ca.height != cb.height
                || ca.collapsed != cb.collapsed)
                return false;
        }
        return true;
    };
    bool changed = structural || working.size() != m_items.size();
    if (!changed) {
        for (int i = 0; i < working.size(); ++i) {
            if (!sameItem(working.at(i), m_items.at(i))) {
                changed = true;
                break;
            }
        }
    }

    applyWorking(working, structural);
    if (changed) {
        m_dirty = true;
        save();
        m_dirty = false;
    }
}

void DesktopLayout::finishChildDrag(int containerRow, int childIndex, qreal dropX, qreal dropY,
                                    qreal viewportWidth, qreal viewportHeight)
{
    if (containerRow < 0 || containerRow >= m_items.size())
        return;
    if (!isContainer(m_items.at(containerRow)))
        return;
    if (childIndex < 0 || childIndex >= m_items.at(containerRow).children.size())
        return;
    if (!qIsFinite(dropX) || !qIsFinite(dropY) || !qIsFinite(viewportWidth)
        || !qIsFinite(viewportHeight) || viewportWidth <= 0.0 || viewportHeight <= 0.0)
        return;

    const Item &container = m_items.at(containerRow);
    const Child child = container.children.at(childIndex);
    const PluginRegistry::PluginInfo *childInfo = m_registry->pluginInfo(child.pluginId);
    if (!childInfo || childInfo->isContainer)
        return;

    const QSizeF viewport(viewportWidth, viewportHeight);
    const QRectF containerRect = itemRect(container);
    const QPointF center(dropX + child.width * 0.5,
                         dropY + effectiveChildHeight(child) * 0.5);
    const bool insideContainer = center.x() >= containerRect.left()
                                 && center.x() <= containerRect.right()
                                 && center.y() >= containerRect.top()
                                 && center.y() <= containerRect.bottom();
    if (insideContainer) {
        int target = childIndex;
        if (container.childPositions.size() == container.children.size()) {
            qreal bestDistance = -1.0;
            for (int i = 0; i < container.children.size(); ++i) {
                const QPointF pos = container.childPositions.at(i);
                const Child &slot = container.children.at(i);
                const QPointF slotCenter(containerRect.left() + pos.x() + slot.width * 0.5,
                                         containerRect.top() + pos.y()
                                             + effectiveChildHeight(slot) * 0.5);
                const qreal dx = center.x() - slotCenter.x();
                const qreal dy = center.y() - slotCenter.y();
                const qreal distance = dx * dx + dy * dy;
                if (bestDistance < 0.0 || distance < bestDistance) {
                    bestDistance = distance;
                    target = i;
                }
            }
        }
        if (target == childIndex)
            return;

        QList<Item> working = m_items;
        const Child moved = working[containerRow].children.at(childIndex);
        working[containerRow].children.removeAt(childIndex);
        working[containerRow].children.insert(target, moved);
        relayout(working[containerRow]);
        applyWorking(working, false);
        m_dirty = true;
        save();
        m_dirty = false;
        return;
    }

    QList<Item> working = m_items;
    working[containerRow].children.removeAt(childIndex);
    const int remainingChildren = working.at(containerRow).children.size();
    const bool containerRemoved = remainingChildren == 0;
    if (containerRemoved) {
        working.removeAt(containerRow);
    } else if (remainingChildren == 1) {
        Item standalone = dissolveContainer(working.at(containerRow));
        const QRectF clampedStandalone =
            DesktopPlacement::clampToViewport(itemRect(standalone), viewport, DesktopSnap::kGap);
        standalone.x = clampedStandalone.x();
        standalone.y = clampedStandalone.y();
        working[containerRow] = standalone;
    } else {
        relayout(working[containerRow]);
    }

    Item item;
    item.pluginId = child.pluginId;
    item.width = child.width;
    item.height = child.height;
    item.collapsed = child.collapsed;
    item.x = dropX;
    item.y = dropY;
    QRectF dropped = DesktopPlacement::clampToViewport(itemRect(item), viewport,
                                                       DesktopSnap::kGap);
    if (!containerRemoved) {
        const QRectF remainingRect = itemRect(working.at(containerRow));
        if (DesktopPlacement::overlap(dropped, remainingRect).intersects()) {
            dropped = DesktopPlacement::pushApart(dropped, remainingRect, viewport,
                                                  DesktopSnap::kGap, DesktopSnap::kGap);
        }
    }
    item.x = dropped.x();
    item.y = dropped.y();

    working.append(item);
    const int newRow = static_cast<int>(working.size()) - 1;
    bool structural = true;
    resolveDrop(working, newRow, viewportWidth, viewportHeight, structural, QPointF(), false);

    applyWorking(working, true);
    m_dirty = true;
    save();
    m_dirty = false;
}

QVariantMap DesktopLayout::snapPosition(int row, qreal x, qreal y, qreal viewportWidth,
                                        qreal viewportHeight) const
{
    QVariantMap result{
        {QStringLiteral("x"), x},
        {QStringLiteral("y"), y},
    };
    if (row < 0 || row >= m_items.size())
        return result;

    const Item &item = m_items.at(row);
    QList<QRectF> others;
    others.reserve(m_items.size());
    for (int i = 0; i < m_items.size(); ++i) {
        if (i == row)
            continue;
        others.append(itemRect(m_items.at(i)));
    }

    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const DesktopSnap::Result snapped =
        DesktopSnap::snap(QRectF(x, y, item.width, effectiveHeight(item)), others, viewport);
    result.insert(QStringLiteral("x"), snapped.position.x());
    result.insert(QStringLiteral("y"), snapped.position.y());
    return result;
}

QVariantMap DesktopLayout::resizeItem(int row, qreal startX, qreal startY, qreal startWidth,
                                      qreal startHeight, qreal dx, qreal dy, const QString &handle,
                                      qreal viewportWidth, qreal viewportHeight, bool commit)
{
    const auto currentRect = [this, row]() -> QRectF {
        if (row < 0 || row >= m_items.size())
            return QRectF();
        return itemRect(m_items.at(row));
    };

    if (row < 0 || row >= m_items.size())
        return rectToMap(currentRect());

    const Item &current = m_items.at(row);
    const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(current.pluginId);
    if (!info || !info->resizable || info->isContainer || current.collapsed) {
        flushCommit(commit);
        return rectToMap(currentRect());
    }

    const bool validStart = qIsFinite(startX) && qIsFinite(startY) && qIsFinite(startWidth)
                            && qIsFinite(startHeight) && qIsFinite(dx) && qIsFinite(dy)
                            && startWidth > 0.0 && startHeight > 0.0;
    const DesktopResize::Edges edges = DesktopResize::edgesFromHandle(handle);
    const bool hasEdge = edges.left || edges.right || edges.top || edges.bottom;
    if (!validStart || !hasEdge) {
        flushCommit(commit);
        return rectToMap(currentRect());
    }

    const DesktopResize::Constraints constraints{info->minWidth, info->minHeight, info->maxWidth,
                                                 info->maxHeight};
    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const DesktopResize::Result resized = DesktopResize::resize(
        QRectF(startX, startY, startWidth, startHeight), dx, dy, edges, constraints, viewport,
        DesktopSnap::kGap);
    const QRectF &rect = resized.rect;

    Item &item = m_items[row];
    if (item.x != rect.x() || item.y != rect.y() || item.width != rect.width()
        || item.height != rect.height()) {
        item.x = rect.x();
        item.y = rect.y();
        item.width = rect.width();
        item.height = rect.height();
        const QModelIndex changed = index(row, 0);
        emit dataChanged(changed, changed,
                         {PosXRole, PosYRole, ItemWidthRole, ItemHeightRole});
        m_dirty = true;
    }
    flushCommit(commit);
    return rectToMap(rect);
}

QVariantMap DesktopLayout::resizeChild(int row, int childIndex, qreal startWidth,
                                       qreal startHeight, qreal dx, qreal dy,
                                       const QString &handle, qreal viewportWidth,
                                       qreal viewportHeight, bool commit)
{
    if (row < 0 || row >= m_items.size() || !isContainer(m_items.at(row)))
        return {};
    Item &container = m_items[row];
    if (childIndex < 0 || childIndex >= container.children.size() || container.collapsed)
        return {};

    const auto currentRect = [this, row, childIndex]() {
        if (row < 0 || row >= m_items.size())
            return QVariantMap{};
        return childRectMap(m_items.at(row), childIndex);
    };

    const Child &child = container.children.at(childIndex);
    const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(child.pluginId);
    if (!info || !info->resizable || info->isContainer || child.collapsed) {
        flushCommit(commit);
        return currentRect();
    }

    const bool validStart = qIsFinite(startWidth) && qIsFinite(startHeight) && qIsFinite(dx)
                            && qIsFinite(dy) && qIsFinite(viewportWidth)
                            && qIsFinite(viewportHeight) && startWidth > 0.0
                            && startHeight > 0.0 && viewportWidth > 0.0 && viewportHeight > 0.0;
    const DesktopResize::Edges edges = DesktopResize::edgesFromHandle(handle);
    const bool hasEdge = edges.left || edges.right || edges.top || edges.bottom;
    if (!validStart || !hasEdge) {
        flushCommit(commit);
        return currentRect();
    }

    const qreal oldWidth = child.width;
    const qreal oldHeight = child.height;
    const qreal oldContainerWidth = container.width;
    const qreal oldContainerHeight = container.height;

    qreal desiredWidth = startWidth + (edges.right ? dx : 0.0) - (edges.left ? dx : 0.0);
    qreal desiredHeight = startHeight + (edges.bottom ? dy : 0.0) - (edges.top ? dy : 0.0);

    const qreal lowerWidth = qMax<qreal>(0.0, info->minWidth);
    qreal upperWidth =
        qMax<qreal>(0.0, viewportWidth - DesktopSnap::kGap - container.x - 2.0 * kContainerPadding);
    if (info->maxWidth > 0.0)
        upperWidth = qMin(upperWidth, info->maxWidth);
    if (upperWidth < lowerWidth)
        upperWidth = lowerWidth;
    desiredWidth = qBound(lowerWidth, desiredWidth, upperWidth);

    const qreal lowerHeight = qMax<qreal>(0.0, info->minHeight);
    qreal upperHeight = qMax<qreal>(
        0.0, viewportHeight - DesktopSnap::kGap - container.y - kPluginHeader
                 - 2.0 * kContainerPadding);
    if (info->maxHeight > 0.0)
        upperHeight = qMin(upperHeight, info->maxHeight);
    if (upperHeight < lowerHeight)
        upperHeight = lowerHeight;
    desiredHeight = qBound(lowerHeight, desiredHeight, upperHeight);

    for (int pass = 0; pass < 4; ++pass) {
        container.children[childIndex].width = desiredWidth;
        container.children[childIndex].height = desiredHeight;
        relayout(container);
        const qreal availableBottom = qMax<qreal>(0.0, viewportHeight - DesktopSnap::kGap);
        const qreal overflow = container.y + effectiveHeight(container) - availableBottom;
        if (overflow <= 0.01 || desiredHeight <= lowerHeight + 0.01)
            break;
        desiredHeight = qMax(lowerHeight, desiredHeight - overflow);
    }

    const bool changed = container.children.at(childIndex).width != oldWidth
                         || container.children.at(childIndex).height != oldHeight
                         || container.width != oldContainerWidth
                         || container.height != oldContainerHeight;
    if (changed) {
        const QModelIndex changedIndex = index(row, 0);
        emit dataChanged(changedIndex, changedIndex,
                         {ChildrenRole, ItemWidthRole, ItemHeightRole});
        m_dirty = true;
    }
    flushCommit(commit);
    return childRectMap(container, childIndex);
}

QStringList DesktopLayout::loadedPluginIds() const
{
    return m_registry->loadedPluginIds();
}

void DesktopLayout::retranslate()
{
    if (!m_items.isEmpty()) {
        emit dataChanged(index(0, 0), index(static_cast<int>(m_items.size()) - 1, 0),
                         {PluginNameRole, ChildrenRole});
    }
    emit availablePluginsChanged();
}

const PluginRegistry::PluginInfo *DesktopLayout::containerPluginInfo() const
{
    if (const PluginRegistry::PluginInfo *info =
            m_registry->pluginInfo(QStringLiteral("container"));
        info && info->isContainer)
        return info;
    const QList<PluginRegistry::PluginInfo> plugins = m_registry->plugins();
    for (const PluginRegistry::PluginInfo &info : plugins) {
        if (info.isContainer)
            return m_registry->pluginInfo(info.id);
    }
    return nullptr;
}

bool DesktopLayout::isContainer(const Item &item) const
{
    const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(item.pluginId);
    return info && info->isContainer;
}

void DesktopLayout::relayout(Item &item) const
{
    if (!isContainer(item))
        return;

    const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(item.pluginId);
    const qreal defaultWidth = info && info->width > 0.0 ? info->width : kDefaultContainerWidth;
    const qreal defaultHeight =
        info && info->height > 0.0 ? info->height : kDefaultContainerHeight;

    item.childPositions.clear();
    if (item.children.isEmpty()) {
        item.width = defaultWidth;
        item.height = defaultHeight;
        return;
    }

    qreal maxChildWidth = 0.0;
    QList<QSizeF> sizes;
    sizes.reserve(item.children.size());
    for (const Child &child : item.children) {
        maxChildWidth = qMax(maxChildWidth, child.width);
        sizes.append(QSizeF(child.width, effectiveChildHeight(child)));
    }
    const qreal maxWidth = qMax(defaultWidth, maxChildWidth + 2.0 * kContainerPadding);
    const DesktopPlacement::FlowResult flow = DesktopPlacement::flowLayout(
        sizes, maxWidth, kPluginHeader + kContainerPadding, kContainerPadding,
        kContainerGap);
    qreal usedRight = kContainerPadding;
    for (int i = 0; i < sizes.size(); ++i) {
        if (i < flow.positions.size())
            usedRight = qMax(usedRight, flow.positions.at(i).x() + sizes.at(i).width());
    }
    item.width = usedRight + kContainerPadding;
    item.childPositions = flow.positions;
    item.height = flow.height;
}

DesktopLayout::Item DesktopLayout::dissolveContainer(const Item &container) const
{
    const Child &child = container.children.first();
    Item item;
    item.pluginId = child.pluginId;
    item.x = container.x;
    item.y = container.y;
    item.width = child.width;
    item.height = child.height;
    item.collapsed = child.collapsed;
    return item;
}

QVariantList DesktopLayout::childrenData(const Item &item) const
{
    QVariantList result;
    result.reserve(item.children.size());
    for (int i = 0; i < item.children.size(); ++i) {
        const Child &child = item.children.at(i);
        const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(child.pluginId);
        const QPointF pos = i < item.childPositions.size()
                                ? item.childPositions.at(i)
                                : QPointF(kContainerPadding, kPluginHeader + kContainerPadding);
        QVariantMap map{
            {QStringLiteral("pluginId"), child.pluginId},
            {QStringLiteral("pluginName"), displayNameFor(child.pluginId)},
            {QStringLiteral("x"), pos.x()},
            {QStringLiteral("y"), pos.y()},
            {QStringLiteral("width"), child.width},
            {QStringLiteral("height"), effectiveChildHeight(child)},
            {QStringLiteral("resizable"), info && info->resizable},
            {QStringLiteral("collapsed"), child.collapsed},
        };
        if (TeakDeskPlugin *plugin = m_registry->loadedPlugin(child.pluginId))
            map.insert(QStringLiteral("widgetSource"), plugin->widgetSource());
        else
            map.insert(QStringLiteral("widgetSource"), QUrl());
        result.append(map);
    }
    return result;
}

QVariantMap DesktopLayout::childRectMap(const Item &item, int childIndex) const
{
    QVariantMap map{
        {QStringLiteral("x"), 0.0},
        {QStringLiteral("y"), 0.0},
        {QStringLiteral("width"), 0.0},
        {QStringLiteral("height"), 0.0},
    };
    if (childIndex < 0 || childIndex >= item.children.size())
        return map;
    const Child &child = item.children.at(childIndex);
    const QPointF pos = childIndex < item.childPositions.size()
                            ? item.childPositions.at(childIndex)
                            : QPointF(kContainerPadding, kPluginHeader + kContainerPadding);
    map.insert(QStringLiteral("x"), pos.x());
    map.insert(QStringLiteral("y"), pos.y());
    map.insert(QStringLiteral("width"), child.width);
    map.insert(QStringLiteral("height"), effectiveChildHeight(child));
    return map;
}

void DesktopLayout::applyWorking(const QList<Item> &working, bool structural)
{
    if (structural || working.size() != m_items.size()) {
        beginResetModel();
        m_items = working;
        endResetModel();
        return;
    }

    for (int i = 0; i < working.size(); ++i) {
        const Item &oldItem = m_items.at(i);
        const Item &newItem = working.at(i);
        QList<int> roles;
        if (oldItem.pluginId != newItem.pluginId) {
            roles = {PluginIdRole,   PluginNameRole,  PosXRole,       PosYRole,
                     ItemWidthRole,  ItemHeightRole,  ResizableRole,  WidgetSourceRole,
                     IsContainerRole, ChildrenRole,   CollapsedRole};
        } else {
            if (oldItem.x != newItem.x)
                roles.append(PosXRole);
            if (oldItem.y != newItem.y)
                roles.append(PosYRole);
            if (oldItem.width != newItem.width)
                roles.append(ItemWidthRole);
            if (effectiveHeight(oldItem) != effectiveHeight(newItem))
                roles.append(ItemHeightRole);
            if (oldItem.collapsed != newItem.collapsed)
                roles.append(CollapsedRole);
            bool childrenDiffer = oldItem.children.size() != newItem.children.size();
            if (!childrenDiffer) {
                for (int j = 0; j < oldItem.children.size(); ++j) {
                    const Child &a = oldItem.children.at(j);
                    const Child &b = newItem.children.at(j);
                    if (a.pluginId != b.pluginId || a.width != b.width
                        || a.height != b.height || a.collapsed != b.collapsed) {
                        childrenDiffer = true;
                        break;
                    }
                }
            }
            if (!childrenDiffer && oldItem.childPositions.size() != newItem.childPositions.size())
                childrenDiffer = true;
            if (!childrenDiffer) {
                for (int j = 0; j < oldItem.childPositions.size(); ++j) {
                    if (oldItem.childPositions.at(j) != newItem.childPositions.at(j)) {
                        childrenDiffer = true;
                        break;
                    }
                }
            }
            if (childrenDiffer || isContainer(newItem))
                roles.append(ChildrenRole);
        }
        m_items[i] = newItem;
        if (!roles.isEmpty()) {
            const QModelIndex changed = index(i, 0);
            emit dataChanged(changed, changed, roles);
        }
    }
}

void DesktopLayout::resolveDrop(QList<Item> &items, int movedRow, qreal viewportWidth,
                                qreal viewportHeight, bool &structural,
                                const QPointF &dragOrigin, bool hasDragOrigin)
{
    if (movedRow < 0 || movedRow >= items.size())
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [](const Item &item) {
        return DesktopLayout::itemRect(item);
    };
    const qreal threshold = DesktopPlacement::kOverlapThreshold;

    const auto absorbInto = [this, &items, &structural](int absorbRow,
                                                        int containerRow) {
        if (absorbRow == containerRow || absorbRow < 0 || absorbRow >= items.size()
            || containerRow < 0 || containerRow >= items.size())
            return containerRow;
        const Item other = items.at(absorbRow);
        items[containerRow].children.append(
            Child{other.pluginId, other.width, other.height, other.collapsed});
        relayout(items[containerRow]);
        items.removeAt(absorbRow);
        int row = containerRow;
        if (absorbRow < containerRow)
            --row;
        structural = true;
        return row;
    };

    if (isContainer(items.at(movedRow))) {
        int containerRow = movedRow;
        for (int guard = 0; guard < items.size() * 2 + 2; ++guard) {
            int absorbRow = -1;
            qreal bestDepth = threshold;
            const QRectF containerRect = rectOf(items.at(containerRow));
            for (int i = 0; i < items.size(); ++i) {
                if (i == containerRow || isContainer(items.at(i)))
                    continue;
                const DesktopPlacement::Overlap o =
                    DesktopPlacement::overlap(containerRect, rectOf(items.at(i)));
                if (DesktopPlacement::isDeepOverlap(o) && o.depth() > bestDepth) {
                    bestDepth = o.depth();
                    absorbRow = i;
                }
            }
            if (absorbRow < 0)
                break;
            containerRow = absorbInto(absorbRow, containerRow);
        }
        if (hasDragOrigin
            && tryReorderSlightOverlap(items, containerRow, dragOrigin, viewportWidth,
                                       viewportHeight)) {
            return;
        }
        QList<QRectF> others;
        others.reserve(items.size());
        for (int i = 0; i < items.size(); ++i) {
            if (i != containerRow)
                others.append(rectOf(items.at(i)));
        }
        const QRectF pushed = DesktopPlacement::pushOutOfAll(
            rectOf(items.at(containerRow)), others, viewport, DesktopSnap::kGap,
            DesktopSnap::kGap);
        items[containerRow].x = pushed.x();
        items[containerRow].y = pushed.y();
        return;
    }

    const QRectF movedRect = rectOf(items.at(movedRow));
    int containerTarget = -1;
    qreal containerDepth = threshold;
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow || !isContainer(items.at(i)))
            continue;
        const DesktopPlacement::Overlap o =
            DesktopPlacement::overlap(movedRect, rectOf(items.at(i)));
        if (DesktopPlacement::isDeepOverlap(o) && o.depth() > containerDepth) {
            containerDepth = o.depth();
            containerTarget = i;
        }
    }
    if (containerTarget >= 0) {
        const Item moved = items.at(movedRow);
        items[containerTarget].children.append(
            Child{moved.pluginId, moved.width, moved.height, moved.collapsed});
        relayout(items[containerTarget]);
        items.removeAt(movedRow);
        int containerRow = movedRow < containerTarget ? containerTarget - 1 : containerTarget;
        structural = true;
        resolveContainerOverlaps(items, containerRow, viewportWidth, viewportHeight);
        return;
    }

    int standaloneTarget = -1;
    qreal standaloneDepth = threshold;
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow || isContainer(items.at(i)))
            continue;
        const DesktopPlacement::Overlap o =
            DesktopPlacement::overlap(movedRect, rectOf(items.at(i)));
        if (DesktopPlacement::isDeepOverlap(o) && o.depth() > standaloneDepth) {
            standaloneDepth = o.depth();
            standaloneTarget = i;
        }
    }
    const PluginRegistry::PluginInfo *cinfo = containerPluginInfo();
    if (standaloneTarget >= 0 && cinfo && m_registry->load(cinfo->id)) {
        const int first = qMin(movedRow, standaloneTarget);
        const int second = qMax(movedRow, standaloneTarget);
        const Item a = items.at(first);
        const Item b = items.at(second);
        Item container;
        container.pluginId = cinfo->id;
        container.children.append(Child{a.pluginId, a.width, a.height, a.collapsed});
        container.children.append(Child{b.pluginId, b.width, b.height, b.collapsed});
        const QRectF bbox = rectOf(a).united(rectOf(b));
        container.x = bbox.x();
        container.y = bbox.y();
        relayout(container);
        const QRectF clamped = DesktopPlacement::clampToViewport(
            rectOf(container), viewport, DesktopSnap::kGap);
        container.x = clamped.x();
        container.y = clamped.y();
        items.removeAt(second);
        items.removeAt(first);
        items.insert(first, container);
        const int containerRow = first;
        structural = true;
        resolveNewContainerOverlaps(items, containerRow, viewportWidth, viewportHeight);
        return;
    }

    if (hasDragOrigin
        && tryReorderSlightOverlap(items, movedRow, dragOrigin, viewportWidth, viewportHeight)) {
        return;
    }

    QList<QRectF> others;
    others.reserve(items.size());
    for (int i = 0; i < items.size(); ++i) {
        if (i != movedRow)
            others.append(rectOf(items.at(i)));
    }
    const QRectF pushed = DesktopPlacement::pushOutOfAll(
        rectOf(items.at(movedRow)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
    items[movedRow].x = pushed.x();
    items[movedRow].y = pushed.y();
}

bool DesktopLayout::tryReorderSlightOverlap(QList<Item> &items, int movedRow,
                                            const QPointF &dragOrigin, qreal viewportWidth,
                                            qreal viewportHeight) const
{
    if (movedRow < 0 || movedRow >= items.size() || !qIsFinite(dragOrigin.x())
        || !qIsFinite(dragOrigin.y()))
        return false;

    const QRectF movedRect = itemRect(items.at(movedRow));
    const QPointF originCenter = dragOrigin
                                 + QPointF(movedRect.width() * 0.5, movedRect.height() * 0.5);
    const QPointF movedCenter = movedRect.center();
    int targetRow = -1;
    qreal bestDepth = 0.0;
    bool targetHorizontal = false;
    bool targetAfter = false;
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow)
            continue;
        const QRectF otherRect = itemRect(items.at(i));
        const DesktopPlacement::Overlap overlap =
            DesktopPlacement::overlap(movedRect, otherRect);
        if (!DesktopPlacement::isSlightOverlap(overlap)
            || overlap.depth() <= DesktopPlacement::kGap + 0.01)
            continue;
        const QPointF otherCenter = otherRect.center();
        const bool crossedX =
            (originCenter.x() - otherCenter.x()) * (movedCenter.x() - otherCenter.x()) < 0.0;
        const bool crossedY =
            (originCenter.y() - otherCenter.y()) * (movedCenter.y() - otherCenter.y()) < 0.0;
        if (!crossedX && !crossedY)
            continue;
        if (targetRow < 0 || overlap.depth() > bestDepth) {
            bestDepth = overlap.depth();
            targetRow = i;
            targetHorizontal = crossedX && (!crossedY || overlap.width <= overlap.height);
            targetAfter = targetHorizontal ? originCenter.x() > otherCenter.x()
                                           : originCenter.y() > otherCenter.y();
        }
    }
    if (targetRow < 0)
        return false;

    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const QRectF targetOriginalRect = itemRect(items.at(targetRow));
    const QPointF targetPos(targetOriginalRect.x(), targetOriginalRect.y());
    items[movedRow].x = targetPos.x();
    items[movedRow].y = targetPos.y();
    const QRectF placedRect = itemRect(items.at(movedRow));
    if (targetHorizontal) {
        items[targetRow].y = placedRect.y();
        items[targetRow].x = targetAfter
                                 ? placedRect.x() + placedRect.width() + DesktopSnap::kGap
                                 : placedRect.x() - DesktopSnap::kGap - targetOriginalRect.width();
    } else {
        items[targetRow].x = placedRect.x();
        items[targetRow].y = targetAfter
                                 ? placedRect.y() + placedRect.height() + DesktopSnap::kGap
                                 : placedRect.y() - DesktopSnap::kGap - targetOriginalRect.height();
    }

    const QRectF movedClamped = DesktopPlacement::clampToViewport(
        itemRect(items.at(movedRow)), viewport, DesktopSnap::kGap);
    items[movedRow].x = movedClamped.x();
    items[movedRow].y = movedClamped.y();
    const QRectF targetClamped = DesktopPlacement::clampToViewport(
        itemRect(items.at(targetRow)), viewport, DesktopSnap::kGap);
    items[targetRow].x = targetClamped.x();
    items[targetRow].y = targetClamped.y();
    if (DesktopPlacement::overlap(itemRect(items.at(targetRow)), itemRect(items.at(movedRow)))
            .intersects()) {
        const QRectF pushed = DesktopPlacement::pushApart(
            itemRect(items.at(targetRow)), itemRect(items.at(movedRow)), viewport,
            DesktopSnap::kGap, DesktopSnap::kGap);
        items[targetRow].x = pushed.x();
        items[targetRow].y = pushed.y();
    }
    return true;
}

void DesktopLayout::resolveContainerOverlaps(QList<Item> &items, int containerRow,
                                             qreal viewportWidth, qreal viewportHeight)
{
    if (containerRow < 0 || containerRow >= items.size() || !isContainer(items.at(containerRow)))
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [](const Item &item) {
        return DesktopLayout::itemRect(item);
    };
    QList<QRectF> others;
    others.reserve(items.size());
    for (int i = 0; i < items.size(); ++i) {
        if (i != containerRow)
            others.append(rectOf(items.at(i)));
    }
    const QRectF pushed = DesktopPlacement::pushOutOfAll(
        rectOf(items.at(containerRow)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
    items[containerRow].x = pushed.x();
    items[containerRow].y = pushed.y();
}

void DesktopLayout::resolveNewContainerOverlaps(QList<Item> &items, int containerRow,
                                                qreal viewportWidth, qreal viewportHeight)
{
    if (containerRow < 0 || containerRow >= items.size() || !isContainer(items.at(containerRow)))
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [](const Item &item) {
        return DesktopLayout::itemRect(item);
    };
    const QRectF containerRect = rectOf(items.at(containerRow));
    for (int i = 0; i < items.size(); ++i) {
        if (i == containerRow
            || !DesktopPlacement::overlap(rectOf(items.at(i)), containerRect).intersects())
            continue;
        QList<QRectF> others;
        others.reserve(items.size() - 1);
        for (int j = 0; j < items.size(); ++j) {
            if (j != i)
                others.append(j == containerRow ? containerRect : rectOf(items.at(j)));
        }
        const QRectF pushed = DesktopPlacement::pushOutOfAll(
            rectOf(items.at(i)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
        items[i].x = pushed.x();
        items[i].y = pushed.y();
    }
}

void DesktopLayout::flushCommit(bool commit)
{
    if (commit && m_dirty) {
        save();
        m_dirty = false;
    }
}

QString DesktopLayout::displayNameFor(const QString &pluginId) const
{
    if (TeakDeskPlugin *plugin = m_registry->loadedPlugin(pluginId))
        return plugin->displayName();
    return m_registry->localizedName(pluginId);
}

QVariantMap DesktopLayout::rectToMap(const QRectF &rect)
{
    return {
        {QStringLiteral("x"), rect.x()},
        {QStringLiteral("y"), rect.y()},
        {QStringLiteral("width"), rect.width()},
        {QStringLiteral("height"), rect.height()},
    };
}

qreal DesktopLayout::effectiveHeight(const Item &item)
{
    return item.collapsed ? kPluginHeader : item.height;
}

qreal DesktopLayout::effectiveChildHeight(const Child &child)
{
    return child.collapsed ? kPluginHeader : child.height;
}

QRectF DesktopLayout::itemRect(const Item &item)
{
    return QRectF(item.x, item.y, item.width, effectiveHeight(item));
}

void DesktopLayout::load()
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return;

    const QJsonArray items = document.object().value(QStringLiteral("items")).toArray();
    QList<Item> loaded;
    for (const QJsonValue &value : items) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        const QString pluginId = object.value(QStringLiteral("pluginId")).toString();
        const PluginRegistry::PluginInfo *info = m_registry->pluginInfo(pluginId);
        if (!info)
            continue;
        const QJsonValue xValue = object.value(QStringLiteral("x"));
        const QJsonValue yValue = object.value(QStringLiteral("y"));
        if (!xValue.isDouble() || !yValue.isDouble())
            continue;
        const qreal x = xValue.toDouble();
        const qreal y = yValue.toDouble();
        if (!qIsFinite(x) || !qIsFinite(y))
            continue;

        if (info->isContainer) {
            Item item;
            item.pluginId = pluginId;
            item.x = x;
            item.y = y;
            item.collapsed = object.value(QStringLiteral("collapsed")).toBool(false);
            QList<Child> parsedChildren;
            const QJsonArray children = object.value(QStringLiteral("children")).toArray();
            for (const QJsonValue &childValue : children) {
                if (!childValue.isObject())
                    continue;
                const QJsonObject childObject = childValue.toObject();
                const QString childId =
                    childObject.value(QStringLiteral("pluginId")).toString();
                const PluginRegistry::PluginInfo *childInfo = m_registry->pluginInfo(childId);
                if (!childInfo || childInfo->isContainer)
                    continue;
                qreal childWidth = childInfo->width;
                qreal childHeight = childInfo->height;
                if (childInfo->resizable) {
                    const QJsonValue wValue = childObject.value(QStringLiteral("width"));
                    const QJsonValue hValue = childObject.value(QStringLiteral("height"));
                    if (wValue.isDouble())
                        childWidth = clampPersistedSize(wValue.toDouble(), childInfo->width,
                                                        childInfo->minWidth, childInfo->maxWidth);
                    if (hValue.isDouble())
                        childHeight = clampPersistedSize(hValue.toDouble(), childInfo->height,
                                                         childInfo->minHeight,
                                                         childInfo->maxHeight);
                }
                parsedChildren.append(Child{childId, childWidth, childHeight,
                                            childObject.value(QStringLiteral("collapsed"))
                                                .toBool(false)});
            }
            if (parsedChildren.isEmpty())
                continue;
            if (parsedChildren.size() == 1) {
                const Child &child = parsedChildren.first();
                if (!m_registry->load(child.pluginId))
                    continue;
                Item containerItem;
                containerItem.pluginId = pluginId;
                containerItem.x = x;
                containerItem.y = y;
                containerItem.children = parsedChildren;
                loaded.append(dissolveContainer(containerItem));
                continue;
            }
            if (!m_registry->load(pluginId))
                continue;
            for (const Child &child : parsedChildren) {
                if (!m_registry->load(child.pluginId))
                    continue;
                item.children.append(child);
            }
            if (item.children.isEmpty())
                continue;
            relayout(item);
            loaded.append(item);
            continue;
        }

        qreal width = info->width;
        qreal height = info->height;
        if (info->resizable) {
            const QJsonValue wValue = object.value(QStringLiteral("width"));
            const QJsonValue hValue = object.value(QStringLiteral("height"));
            if (wValue.isDouble())
                width = clampPersistedSize(wValue.toDouble(), info->width, info->minWidth,
                                           info->maxWidth);
            if (hValue.isDouble())
                height = clampPersistedSize(hValue.toDouble(), info->height, info->minHeight,
                                            info->maxHeight);
        }

        if (!m_registry->load(pluginId))
            continue;
        Item item;
        item.pluginId = pluginId;
        item.x = x;
        item.y = y;
        item.width = width;
        item.height = height;
        item.collapsed = object.value(QStringLiteral("collapsed")).toBool(false);
        loaded.append(item);
    }
    m_items = loaded;
}

void DesktopLayout::save() const
{
    QJsonArray items;
    for (const Item &item : m_items) {
        QJsonObject object;
        object.insert(QStringLiteral("pluginId"), item.pluginId);
        object.insert(QStringLiteral("x"), item.x);
        object.insert(QStringLiteral("y"), item.y);
        if (item.collapsed)
            object.insert(QStringLiteral("collapsed"), true);
        if (isContainer(item)) {
            if (item.children.size() < 2)
                continue;
            QJsonArray children;
            for (const Child &child : item.children) {
                QJsonObject childObject;
                childObject.insert(QStringLiteral("pluginId"), child.pluginId);
                childObject.insert(QStringLiteral("width"), child.width);
                childObject.insert(QStringLiteral("height"), child.height);
                if (child.collapsed)
                    childObject.insert(QStringLiteral("collapsed"), true);
                children.append(childObject);
            }
            object.insert(QStringLiteral("children"), children);
        } else {
            object.insert(QStringLiteral("width"), item.width);
            object.insert(QStringLiteral("height"), item.height);
        }
        items.append(object);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), items);

    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.commit();
}
