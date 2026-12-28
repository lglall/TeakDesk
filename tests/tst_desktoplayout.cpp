// 覆盖桌面布局模型：纯函数（吸附/重叠/缩放/网格）、插件增删、拖拽交换与容器建删/子项重排/持久化
#include <QAbstractItemModel>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtNumeric>
#include <QtTest>

#include "DesktopLayout.h"
#include "DesktopPlacement.h"
#include "DesktopResize.h"
#include "DesktopSnap.h"

namespace {

QString testTemplateDirectory()
{
    return QStringLiteral(TEAKDESK_TEST_TEMPLATE_DIR);
}

QJsonObject readRootObject(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QJsonObject readFirstItem(const QString &path)
{
    const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
    if (items.isEmpty())
        return {};
    return items.at(0).toObject();
}

QJsonObject readFirstChild(const QString &path)
{
    const QJsonArray children =
        readFirstItem(path).value(QStringLiteral("children")).toArray();
    if (children.isEmpty())
        return {};
    return children.at(0).toObject();
}

bool writeDesktopJson(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(data) == data.size();
}

QString expectedPathIconSource(const QString &path)
{
    const QByteArray encoded =
        path.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QStringLiteral("image://fileicon/path/") + QString::fromLatin1(encoded);
}

bool createTestFile(const QString &path, int size, const QDateTime &modified)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    if (size > 0 && file.write(QByteArray(size, 'x')) != size)
        return false;
    if (!file.setFileTime(modified, QFileDevice::FileModificationTime))
        return false;
    file.close();
    return true;
}

QStringList entryNames(const QVariantList &entries)
{
    QStringList names;
    names.reserve(entries.size());
    for (const QVariant &entry : entries)
        names.append(entry.toMap().value(QStringLiteral("name")).toString());
    return names;
}

QVariantList variantPaths(const QStringList &paths)
{
    QVariantList result;
    result.reserve(paths.size());
    for (const QString &path : paths)
        result.append(path);
    return result;
}

bool dataChangedRolesContain(const QList<QVariant> &signalArgs, int role)
{
    if (signalArgs.size() < 3)
        return false;
    return signalArgs.at(2).value<QList<int>>().contains(role);
}

QStringList instanceDirectories(const QString &root)
{
    return QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

} // namespace

class TestDesktopLayout : public QObject
{
    Q_OBJECT

private slots:
    void snapAlignsEdgesAndCenters();
    void snapLeavesGapBetweenComponents();
    void snapThresholdAndIndependentAxes();
    void snapViewportAndClamp();
    void resizePureFunction();
    void placementPureFunctions();
    void availablePluginsScanOnly();
    void addAndMoveItems();
    void dropUrlsCreatesPluginsByType();
    void dropUrlsClampsAndAvoidsOverlap();
    void dropManyUrlsLaysOutWithoutOverlap();
    void longFileNameGrowsHeightDownward();
    void fileFolderAppearanceRoles();
    void filePathsSurviveContainerLifecycle();
    void folderSettingsAndFilterEntries();
    void folderSettingsValidation();
    void folderSettingsContainerAndPersistence();
    void folderMultiPathMergingDedupeAndLimit();
    void folderSortAndDisplaySettings();
    void moveItemOnlyPersistsOnCommit();
    void resizeItemUpdatesAndPersists();
    void resizeItemRespectsFixedAndInvalid();
    void finishItemDropPushesSlightOverlap();
    void finishItemDropReordersSlightOverlapCrossing();
    void finishItemDropReordersSlightOverlapForward();
    void finishItemDropReordersSlightOverlapVertically();
    void finishItemDropReordersSlightOverlapWithContainer();
    void finishItemDropCreatesContainer();
    void createdContainerDoesNotAbsorbOtherPlugins();
    void containerAbsorbsAndChildReorder();
    void containerSingleChildDissolvesOnDetach();
    void containerBelowTwoChildrenNormalizedOnLoad();
    void containerDragAbsorbsAndNoNesting();
    void resizeChildUpdatesContainer();
    void containerPersistenceAndInvalidChildren();
    void persistsAcrossInstances();
    void persistedSizesAndCompatibility();
    void ignoresInvalidEntries();
    void snapPositionExcludesSelf();
    void titleBarVisibilityFollowsPlugin();
    void collapseTopLevelPersists();
    void collapseContainerAndChildren();
    void removePluginAndNormalizeContainer();
    void instancesUniqueAndCleanedOnRemove();
    void legacyMigrationBackfillsInstanceIds();
    void invalidInstanceEntriesSkippedWithoutOrphans();
    void instanceManifestOverridesTemplate();
    void retranslateNotifies();
    void desktopPagesSwitchAndPersist();
    void fileDropMovesIntoFolderWithoutContainer();
    void fileDropIntoFolderAutoRenamesConflict();
    void fileDropIntoFolderMissingSourceRestoresPosition();
    void fileAlreadyInTargetFolderRemovesPlugin();
    void childFileDropIntoFolderNormalizesContainer();
    void childFileDropIntoFolderInSameContainer();
    void folderEntryDragOutMovesToDataDirectory();
    void folderEntryDragOutAutoRenamesConflict();
    void folderEntryDragOutRejectsInvalidDrops();
    void containerFolderEntryDragOutCreatesTopLevelFile();
    void folderEntryOpenValidatesAndEmits();
    void folderEntryDragIntoFolderMovesFile();
    void folderEntryDragIntoFolderAutoRenamesConflict();
    void folderEntryDragIntoFolderFailureKeepsSource();
    void folderEntryDragIntoContainerFolder();
    void refreshFolderEntriesNotifiesByRole();
    void pluginContextMenuValidatesAndRemovesInvalid();
    void folderEntriesContextMenuValidatesAndFilters();
};

void TestDesktopLayout::snapAlignsEdgesAndCenters()
{
    const QSizeF viewport(1000.0, 800.0);
    const QList<QRectF> others = {QRectF(200.0, 200.0, 100.0, 100.0)};

    // 左边缘对齐：205 → 200
    const QList<QRectF> leftOthers = {QRectF(200.0, 200.0, 40.0, 100.0)};
    DesktopSnap::Result left =
        DesktopSnap::snap(QRectF(205.0, 500.0, 96.0, 96.0), leftOthers, viewport);
    QCOMPARE(left.position.x(), 200.0);
    QVERIFY(left.snappedX);

    // 中线对齐：宽 200 的组件中心 253 → 250，左移动 3
    DesktopSnap::Result center =
        DesktopSnap::snap(QRectF(153.0, 500.0, 200.0, 96.0), others, viewport);
    QCOMPARE(center.position.x(), 150.0);
    QVERIFY(center.snappedX);
}

void TestDesktopLayout::snapLeavesGapBetweenComponents()
{
    const QSizeF viewport(1000.0, 800.0);
    const QList<QRectF> others = {QRectF(200.0, 200.0, 100.0, 100.0)};

    // 相邻：moving 左边缘吸附到 other 右边缘 + 8px（其他 right=300 → 目标 308）
    DesktopSnap::Result rightOfOther =
        DesktopSnap::snap(QRectF(305.0, 500.0, 96.0, 96.0), others, viewport);
    QCOMPARE(rightOfOther.position.x(), 308.0);
    QVERIFY(rightOfOther.snappedX);

    // 相邻：moving 右边缘吸附到 other 左边缘 - 8px（目标 192 → moving x=96）
    DesktopSnap::Result leftOfOther =
        DesktopSnap::snap(QRectF(93.0, 500.0, 96.0, 96.0), others, viewport);
    QCOMPARE(leftOfOther.position.x(), 96.0);
    QVERIFY(leftOfOther.snappedX);

    // 垂直相邻：moving 底边吸附到 other 顶边 - 8px（other 顶 200 → 底 192，moving y=96）
    const QList<QRectF> belowOthers = {QRectF(200.0, 200.0, 100.0, 100.0)};
    DesktopSnap::Result aboveOther =
        DesktopSnap::snap(QRectF(600.0, 93.0, 96.0, 96.0), belowOthers, viewport);
    QCOMPARE(aboveOther.position.y(), 96.0);
    QVERIFY(aboveOther.snappedY);
}

void TestDesktopLayout::snapThresholdAndIndependentAxes()
{
    const QSizeF viewport(1000.0, 800.0);
    const QList<QRectF> others = {QRectF(200.0, 200.0, 100.0, 100.0)};

    // 最近对齐线距离 9px，超过 8px 阈值，不吸附
    DesktopSnap::Result outside =
        DesktopSnap::snap(QRectF(191.0, 500.0, 96.0, 96.0), others, viewport);
    QCOMPARE(outside.position.x(), 191.0);
    QVERIFY(!outside.snappedX);

    // 垂直方向顶边 102 → 100，水平方向保持不变
    const QList<QRectF> axisOthers = {QRectF(100.0, 100.0, 100.0, 100.0)};
    DesktopSnap::Result axis =
        DesktopSnap::snap(QRectF(20.0, 102.0, 100.0, 100.0), axisOthers, viewport);
    QCOMPARE(axis.position.x(), 20.0);
    QCOMPARE(axis.position.y(), 100.0);
    QVERIFY(!axis.snappedX);
    QVERIFY(axis.snappedY);
}

void TestDesktopLayout::snapViewportAndClamp()
{
    const QSizeF viewport(800.0, 600.0);

    // 左边缘吸附到 8px，垂直中心 303 吸附到视口中心 300 → 顶部 250
    DesktopSnap::Result viewportSnap =
        DesktopSnap::snap(QRectF(4.0, 253.0, 100.0, 100.0), {}, viewport);
    QCOMPARE(viewportSnap.position.x(), 8.0);
    QCOMPARE(viewportSnap.position.y(), 250.0);
    QVERIFY(viewportSnap.snappedX);
    QVERIFY(viewportSnap.snappedY);

    // 超出视口时夹取到边界并保留 8px 边距
    DesktopSnap::Result clamped =
        DesktopSnap::snap(QRectF(-20.0, 700.0, 100.0, 100.0), {}, viewport);
    QCOMPARE(clamped.position.x(), 8.0);
    QCOMPARE(clamped.position.y(), 492.0);
}

void TestDesktopLayout::resizePureFunction()
{
    const DesktopResize::Edges left = DesktopResize::edgesFromHandle(QStringLiteral("left"));
    QVERIFY(left.left && !left.right && !left.top && !left.bottom);
    const DesktopResize::Edges topRight =
        DesktopResize::edgesFromHandle(QStringLiteral("topRight"));
    QVERIFY(!topRight.left && topRight.right && topRight.top && !topRight.bottom);
    const DesktopResize::Edges bottomLeft =
        DesktopResize::edgesFromHandle(QStringLiteral("bottomLeft"));
    QVERIFY(bottomLeft.left && !bottomLeft.right && !bottomLeft.top && bottomLeft.bottom);
    const DesktopResize::Edges unknown = DesktopResize::edgesFromHandle(QStringLiteral("bogus"));
    QVERIFY(!unknown.left && !unknown.right && !unknown.top && !unknown.bottom);

    const QRectF start(100.0, 100.0, 220.0, 144.0);
    const DesktopResize::Constraints constraints{180.0, 120.0, 260.0, 200.0};
    const QSizeF viewport(1000.0, 800.0);

    // 右边增长受最大宽度约束
    DesktopResize::Result right =
        DesktopResize::resize(start, 100.0, 0.0, DesktopResize::edgesFromHandle(QStringLiteral("right")),
                              constraints, viewport, 8.0);
    QCOMPARE(right.rect, QRectF(100.0, 100.0, 260.0, 144.0));

    // 下边增长受最大高度约束
    DesktopResize::Result bottom =
        DesktopResize::resize(start, 0.0, 100.0, DesktopResize::edgesFromHandle(QStringLiteral("bottom")),
                              constraints, viewport, 8.0);
    QCOMPARE(bottom.rect, QRectF(100.0, 100.0, 220.0, 200.0));

    // 左边缩放保持右边固定（right=320）；宽度受限到 260 后 x=60
    DesktopResize::Result leftEdge =
        DesktopResize::resize(start, -100.0, 0.0, left, constraints, viewport, 8.0);
    QCOMPARE(leftEdge.rect, QRectF(60.0, 100.0, 260.0, 144.0));

    // 上边缩放保持底边固定（bottom=244）；高度受限到 200 后 y=44
    DesktopResize::Result topEdge =
        DesktopResize::resize(start, 0.0, -100.0, DesktopResize::edgesFromHandle(QStringLiteral("top")),
                              constraints, viewport, 8.0);
    QCOMPARE(topEdge.rect, QRectF(100.0, 44.0, 220.0, 200.0));

    // 缩小到最小宽度
    DesktopResize::Result minWidth =
        DesktopResize::resize(start, -100.0, 0.0, DesktopResize::edgesFromHandle(QStringLiteral("right")),
                              constraints, viewport, 8.0);
    QCOMPARE(minWidth.rect, QRectF(100.0, 100.0, 180.0, 144.0));

    // 视口边界约束（保留 8px 边距），不设插件内上限
    const DesktopResize::Constraints noMax{180.0, 120.0, 0.0, 0.0};
    DesktopResize::Result viewportLimited = DesktopResize::resize(
        QRectF(700.0, 500.0, 220.0, 144.0), 500.0, 500.0,
        DesktopResize::edgesFromHandle(QStringLiteral("bottomRight")), noMax, viewport, 8.0);
    QCOMPARE(viewportLimited.rect, QRectF(700.0, 500.0, 292.0, 292.0));

    // 左边缩放贴到 8px 边距（right=320 → 宽 312，x=8）
    DesktopResize::Result leftMargin =
        DesktopResize::resize(start, -200.0, 0.0, left, noMax, viewport, 8.0);
    QCOMPARE(leftMargin.rect, QRectF(8.0, 100.0, 312.0, 144.0));

    // 未知手柄不改变矩形
    DesktopResize::Result untouched = DesktopResize::resize(start, 50.0, 50.0, unknown, constraints,
                                                            viewport, 8.0);
    QCOMPARE(untouched.rect, start);
}

void TestDesktopLayout::placementPureFunctions()
{
    const DesktopPlacement::Overlap slight =
        DesktopPlacement::overlap(QRectF(0.0, 0.0, 100.0, 100.0), QRectF(80.0, 0.0, 100.0, 100.0));
    QVERIFY(slight.intersects());
    QCOMPARE(slight.width, 20.0);
    QCOMPARE(slight.height, 100.0);
    QCOMPARE(slight.depth(), 20.0);
    QVERIFY(DesktopPlacement::isSlightOverlap(slight));
    QVERIFY(!DesktopPlacement::isDeepOverlap(slight));

    const DesktopPlacement::Overlap deep =
        DesktopPlacement::overlap(QRectF(0.0, 0.0, 100.0, 100.0), QRectF(60.0, 60.0, 100.0, 100.0));
    QCOMPARE(deep.width, 40.0);
    QCOMPARE(deep.height, 40.0);
    QCOMPARE(deep.depth(), 40.0);
    QVERIFY(DesktopPlacement::isDeepOverlap(deep));
    QVERIFY(!DesktopPlacement::isSlightOverlap(deep));

    QVERIFY(!DesktopPlacement::overlap(QRectF(0.0, 0.0, 100.0, 100.0),
                                       QRectF(100.0, 0.0, 100.0, 100.0))
                 .intersects());

    const QRectF clamped = DesktopPlacement::clampToViewport(
        QRectF(-20.0, 700.0, 100.0, 100.0), QSizeF(800.0, 600.0), 8.0);
    QCOMPARE(clamped, QRectF(8.0, 492.0, 100.0, 100.0));

    const QSizeF viewport(1000.0, 800.0);
    const QRectF pushed = DesktopPlacement::pushApart(QRectF(150.0, 150.0, 100.0, 100.0),
                                                      QRectF(200.0, 200.0, 100.0, 100.0),
                                                      viewport, 8.0, 8.0);
    QCOMPARE(pushed, QRectF(92.0, 150.0, 100.0, 100.0));
    QVERIFY(pushed.right() + 8.0 <= 200.0 + 0.01);

    const QRectF pushedOut = DesktopPlacement::pushOutOfAll(
        QRectF(150.0, 150.0, 100.0, 100.0),
        {QRectF(200.0, 200.0, 100.0, 100.0), QRectF(600.0, 600.0, 100.0, 100.0)}, viewport, 8.0,
        8.0);
    QCOMPARE(pushedOut, QRectF(92.0, 150.0, 100.0, 100.0));

    const DesktopPlacement::FlowResult flow = DesktopPlacement::flowLayout(
        {QSizeF(188.0, 120.0), QSizeF(96.0, 96.0), QSizeF(220.0, 144.0)}, 360.0, 32.0, 8.0, 8.0);
    QCOMPARE(flow.positions.size(), 3);
    QCOMPARE(flow.positions.at(0), QPointF(8.0, 32.0));
    QCOMPARE(flow.positions.at(1), QPointF(204.0, 32.0));
    QCOMPARE(flow.positions.at(2), QPointF(8.0, 160.0));
    QCOMPARE(flow.height, 312.0);

    const DesktopPlacement::FlowResult empty = DesktopPlacement::flowLayout({}, 360.0, 32.0, 8.0, 8.0);
    QVERIFY(empty.positions.isEmpty());
    QCOMPARE(empty.height, 40.0);
}

void TestDesktopLayout::availablePluginsScanOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    const QVariantList plugins = layout.availablePlugins();
    // 市场仅展示时钟/天气：文件与文件夹仅由外部拖入创建，容器仅自动创建
    QCOMPARE(plugins.size(), 2);

    const QVariantMap clock = plugins.at(0).toMap();
    QCOMPARE(clock.value(QStringLiteral("pluginId")).toString(), QStringLiteral("clock"));
    QCOMPARE(clock.value(QStringLiteral("name")).toString(), QStringLiteral("Clock"));
    QCOMPARE(clock.value(QStringLiteral("description")).toString(),
             QStringLiteral("Shows the time and date for selected time zones."));
    QCOMPARE(clock.value(QStringLiteral("width")).toReal(), 188.0);
    QCOMPARE(clock.value(QStringLiteral("height")).toReal(), 120.0);
    QVERIFY(clock.value(QStringLiteral("resizable")).toBool());
    QCOMPARE(clock.value(QStringLiteral("minWidth")).toReal(), 160.0);
    QCOMPARE(clock.value(QStringLiteral("minHeight")).toReal(), 100.0);
    QCOMPARE(clock.value(QStringLiteral("maxWidth")).toReal(), 0.0);
    QCOMPARE(clock.value(QStringLiteral("maxHeight")).toReal(), 0.0);

    const QVariantMap weather = plugins.at(1).toMap();
    QCOMPARE(weather.value(QStringLiteral("pluginId")).toString(), QStringLiteral("weather"));
    QCOMPARE(weather.value(QStringLiteral("width")).toReal(), 220.0);
    QCOMPARE(weather.value(QStringLiteral("height")).toReal(), 144.0);
    QVERIFY(weather.value(QStringLiteral("resizable")).toBool());
    QCOMPARE(weather.value(QStringLiteral("minWidth")).toReal(), 180.0);
    QCOMPARE(weather.value(QStringLiteral("minHeight")).toReal(), 120.0);

    for (const QVariant &entry : plugins) {
        const QString id = entry.toMap().value(QStringLiteral("pluginId")).toString();
        QVERIFY(id != QStringLiteral("container"));
        QVERIFY(id != QStringLiteral("file"));
        QVERIFY(id != QStringLiteral("folder"));
    }

    // 仅扫描清单不应加载任何动态库；文件/文件夹为内置插件，addPlugin("file") 不复制实例目录
    QVERIFY(layout.activePluginIds().isEmpty());
    layout.addPlugin(QStringLiteral("container"));
    QCOMPARE(layout.rowCount(), 0);
    QVERIFY(layout.activePluginIds().isEmpty());
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("desktop.json"))));
    layout.addPlugin(QStringLiteral("file"));
    QCOMPARE(layout.rowCount(), 1);
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("file")));
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString().isEmpty());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::WidgetSourceRole).toUrl(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml")));
    QVERIFY(instanceDirectories(dir.filePath(QStringLiteral("plugins"))).isEmpty());
}

void TestDesktopLayout::addAndMoveItems()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 0);

    layout.addPlugin(QStringLiteral("clock"));
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("bogus"));
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.activePluginIds().size(), 2);
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("clock")));
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("file")));
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("weather")));

    const QModelIndex first = layout.index(0, 0);
    QCOMPARE(layout.data(first, DesktopLayout::PluginIdRole).toString(), QStringLiteral("clock"));
    QCOMPARE(layout.data(first, DesktopLayout::PluginNameRole).toString(), QStringLiteral("Clock"));
    QCOMPARE(layout.data(first, DesktopLayout::ItemWidthRole).toReal(), 188.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemHeightRole).toReal(), 120.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(first, DesktopLayout::ResizableRole).toBool(), true);
    const QUrl firstWidget = layout.data(first, DesktopLayout::WidgetSourceRole).toUrl();
    QVERIFY(firstWidget.isLocalFile());
    QVERIFY(firstWidget.toLocalFile().endsWith(QStringLiteral("/ClockWidget.qml")));
    QVERIFY(QFileInfo::exists(firstWidget.toLocalFile()));
    const QString firstInstanceId =
        layout.data(first, DesktopLayout::InstanceIdRole).toString();
    QVERIFY(firstInstanceId.startsWith(QStringLiteral("clock-")));

    const QModelIndex second = layout.index(1, 0);
    QCOMPARE(layout.data(second, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(layout.data(second, DesktopLayout::PosXRole).toReal(), 272.0);
    QCOMPARE(layout.data(second, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(second, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(second, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    QCOMPARE(layout.data(second, DesktopLayout::ResizableRole).toBool(), false);
    QVERIFY(layout.data(second, DesktopLayout::InstanceIdRole).toString().isEmpty());
    QCOMPARE(layout.data(second, DesktopLayout::WidgetSourceRole).toUrl(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml")));

    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.moveItem(0, 120.0, 180.5, false);
    QCOMPARE(layout.data(first, DesktopLayout::PosXRole).toReal(), 120.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosYRole).toReal(), 180.5);
    QCOMPARE(dataSpy.count(), 1);

    layout.moveItem(99, 10.0, 10.0, false);
    QCOMPARE(dataSpy.count(), 1);
}

void TestDesktopLayout::moveItemOnlyPersistsOnCommit()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testTemplateDirectory());
    layout.addPlugin(QStringLiteral("file"));

    layout.moveItem(0, 100.0, 120.0, false);
    QCOMPARE(readFirstItem(path).value(QStringLiteral("x")).toDouble(), 24.0);

    layout.commitItemPosition(0);
    QCOMPARE(readFirstItem(path).value(QStringLiteral("x")).toDouble(), 100.0);
}

void TestDesktopLayout::resizeItemUpdatesAndPersists()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testTemplateDirectory());
    layout.addPlugin(QStringLiteral("weather"));
    const QModelIndex index = layout.index(0, 0);

    // 右下角缩放：保持左上角不动
    const QVariantMap resized = layout.resizeItem(0, 24.0, 24.0, 220.0, 144.0, 30.0, 20.0,
                                                  QStringLiteral("bottomRight"), 1000.0, 800.0,
                                                  false);
    QCOMPARE(resized.value(QStringLiteral("x")).toReal(), 24.0);
    QCOMPARE(resized.value(QStringLiteral("y")).toReal(), 24.0);
    QCOMPARE(resized.value(QStringLiteral("width")).toReal(), 250.0);
    QCOMPARE(resized.value(QStringLiteral("height")).toReal(), 164.0);
    QCOMPARE(layout.data(index, DesktopLayout::ItemWidthRole).toReal(), 250.0);
    QCOMPARE(layout.data(index, DesktopLayout::ItemHeightRole).toReal(), 164.0);

    // 未松手不写盘
    QCOMPARE(readFirstItem(path).value(QStringLiteral("width")).toDouble(), 220.0);

    layout.commitItemPosition(0);
    const QJsonObject persisted = readFirstItem(path);
    QCOMPARE(persisted.value(QStringLiteral("width")).toDouble(), 250.0);
    QCOMPARE(persisted.value(QStringLiteral("height")).toDouble(), 164.0);

    // 左上角缩放：保持右下角固定；低于最小值时夹取到最小尺寸
    const QVariantMap topLeft = layout.resizeItem(0, 100.0, 100.0, 220.0, 144.0, 20.0, 10.0,
                                                  QStringLiteral("topLeft"), 1000.0, 800.0, false);
    QCOMPARE(topLeft.value(QStringLiteral("x")).toReal(), 120.0);
    QCOMPARE(topLeft.value(QStringLiteral("y")).toReal(), 110.0);
    QCOMPARE(topLeft.value(QStringLiteral("width")).toReal(), 200.0);
    QCOMPARE(topLeft.value(QStringLiteral("height")).toReal(), 134.0);

    const QVariantMap minimum = layout.resizeItem(0, 100.0, 100.0, 220.0, 144.0, -100.0, -100.0,
                                                  QStringLiteral("bottomRight"), 1000.0, 800.0,
                                                  true);
    QCOMPARE(minimum.value(QStringLiteral("width")).toReal(), 180.0);
    QCOMPARE(minimum.value(QStringLiteral("height")).toReal(), 120.0);
    QCOMPARE(readFirstItem(path).value(QStringLiteral("width")).toDouble(), 180.0);
    QCOMPARE(readFirstItem(path).value(QStringLiteral("height")).toDouble(), 120.0);
}

void TestDesktopLayout::resizeItemRespectsFixedAndInvalid()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("weather"));

    const QVariantMap fixed = layout.resizeItem(0, 24.0, 24.0, 96.0, 96.0, 30.0, 30.0,
                                                QStringLiteral("bottomRight"), 1000.0, 800.0,
                                                false);
    QCOMPARE(fixed.value(QStringLiteral("x")).toReal(), 24.0);
    QCOMPARE(fixed.value(QStringLiteral("y")).toReal(), 24.0);
    QCOMPARE(fixed.value(QStringLiteral("width")).toReal(), 96.0);
    QCOMPARE(fixed.value(QStringLiteral("height")).toReal(), 96.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 96.0);

    const QVariantMap invalidStart = layout.resizeItem(1, 272.0, 24.0, 0.0, 144.0, 10.0, 10.0,
                                                       QStringLiteral("right"), 1000.0, 800.0,
                                                       false);
    QCOMPARE(invalidStart.value(QStringLiteral("x")).toReal(), 272.0);
    QCOMPARE(invalidStart.value(QStringLiteral("width")).toReal(), 220.0);

    const QVariantMap invalidHandle = layout.resizeItem(1, 272.0, 24.0, 220.0, 144.0, 10.0, 10.0,
                                                        QStringLiteral("bogus"), 1000.0, 800.0,
                                                        false);
    QCOMPARE(invalidHandle.value(QStringLiteral("width")).toReal(), 220.0);
    QCOMPARE(invalidHandle.value(QStringLiteral("height")).toReal(), 144.0);

    const QVariantMap invalidDx = layout.resizeItem(1, 272.0, 24.0, 220.0, 144.0, qQNaN(), 10.0,
                                                    QStringLiteral("right"), 1000.0, 800.0, false);
    QCOMPARE(invalidDx.value(QStringLiteral("width")).toReal(), 220.0);

    const QVariantMap invalidRow = layout.resizeItem(99, 0.0, 0.0, 10.0, 10.0, 10.0, 10.0,
                                                     QStringLiteral("right"), 1000.0, 800.0,
                                                     false);
    QCOMPARE(invalidRow.value(QStringLiteral("width")).toReal(), 0.0);
}

void TestDesktopLayout::finishItemDropPushesSlightOverlap()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testTemplateDirectory());
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("file"));

    layout.moveItem(1, 100.0, 24.0, false);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.finishItemDrop(1, 1000.0, 800.0);

    // 与其它组件横向重叠 20px（深度 ≤24px）：沿水平方向弹开到 8px 间距
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 128.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(dataSpy.count() >= 1);
    QCOMPARE(readFirstItem(path).value(QStringLiteral("x")).toDouble(), 24.0);
    const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("x")).toDouble(), 128.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("y")).toDouble(), 24.0);
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::finishItemDropReordersSlightOverlapCrossing()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"file","x":272,"y":24},
            {"pluginId":"file","x":520,"y":24}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 从右侧拖动越过左侧组件并在其左缘重叠 16px（深度 8~24px）松手：
    // 被拖项占据对方原位置，非拖动项紧邻排在其右侧 8px 并对齐上边
    layout.beginItemDrag(1);
    layout.moveItem(1, 192.0, 24.0, false);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishItemDrop(1, 1000.0, 800.0);

    QCOMPARE(resetSpy.count(), 0);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 376.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 272.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::ItemWidthRole).toReal(), 96.0);

    const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("x")).toDouble(), 376.0);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("y")).toDouble(), 24.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("x")).toDouble(), 272.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("y")).toDouble(), 24.0);
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::finishItemDropReordersSlightOverlapForward()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"file","x":272,"y":24},
            {"pluginId":"file","x":520,"y":24}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 从左侧拖动越过右侧组件并在其右缘重叠 16px 松手：
    // 被拖项占据右侧原位置，非拖动项紧邻排在其来向一侧（左方 8px），形成 [非拖动, 被拖] 顺序
    layout.beginItemDrag(0);
    layout.moveItem(0, 600.0, 24.0, false);
    layout.finishItemDrop(0, 1000.0, 800.0);

    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 520.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 416.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 24.0);

    const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("x")).toDouble(), 520.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("x")).toDouble(), 416.0);
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::finishItemDropReordersSlightOverlapVertically()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"file","x":24,"y":272},
            {"pluginId":"file","x":24,"y":520}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 从下方拖动越过上方组件并在其上缘重叠 16px（深度 8~24px）松手：
    // 被拖项占据对方原位置，非拖动项紧邻排在其下方 8px 并对齐左边
    layout.beginItemDrag(1);
    layout.moveItem(1, 24.0, 192.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);

    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), 376.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 272.0);
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::finishItemDropReordersSlightOverlapWithContainer()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"file","x":600,"y":140}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 容器与普通插件小重叠（深度 20px）且水平穿越：
    // 被拖文件占据容器原位置，容器紧邻排在其右侧 8px，容器内容保留
    layout.beginItemDrag(1);
    layout.moveItem(1, 8.0, 140.0, false);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishItemDrop(1, 1000.0, 800.0);

    QCOMPARE(resetSpy.count(), 0);
    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 128.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QCOMPARE(layout.data(container, DesktopLayout::ChildrenRole).toList().size(), 2);
    const QModelIndex file = layout.index(1, 0);
    QCOMPARE(layout.data(file, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(layout.data(file, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(file, DesktopLayout::PosYRole).toReal(), 24.0);

    const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("x")).toDouble(), 128.0);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("y")).toDouble(), 24.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("x")).toDouble(), 24.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("y")).toDouble(), 24.0);
}

void TestDesktopLayout::finishItemDropCreatesContainer()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(path, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.moveItem(1, 80.0, 24.0, false);

        QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
        layout.finishItemDrop(1, 1000.0, 800.0);
        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(layout.rowCount(), 1);

        const QModelIndex container = layout.index(0, 0);
        QCOMPARE(layout.data(container, DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("container"));
        QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
        QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 24.0);
        QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 24.0);
        QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 340.0);
        QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 184.0);
        QCOMPARE(layout.data(container, DesktopLayout::ResizableRole).toBool(), false);
        const QUrl containerWidget =
            layout.data(container, DesktopLayout::WidgetSourceRole).toUrl();
        QVERIFY(containerWidget.isLocalFile());
        QVERIFY(containerWidget.toLocalFile().endsWith(
            QStringLiteral("/ContainerWidget.qml")));
        QVERIFY(QFileInfo::exists(containerWidget.toLocalFile()));

        const QVariantList children =
            layout.data(container, DesktopLayout::ChildrenRole).toList();
        QCOMPARE(children.size(), 2);
        const QVariantMap firstChild = children.at(0).toMap();
        QCOMPARE(firstChild.value(QStringLiteral("pluginId")).toString(), QStringLiteral("file"));
        QCOMPARE(firstChild.value(QStringLiteral("pluginName")).toString(), QStringLiteral("File"));
        QCOMPARE(firstChild.value(QStringLiteral("x")).toReal(), 8.0);
        QCOMPARE(firstChild.value(QStringLiteral("y")).toReal(), 32.0);
        QCOMPARE(firstChild.value(QStringLiteral("width")).toReal(), 96.0);
        QCOMPARE(firstChild.value(QStringLiteral("height")).toReal(), 96.0);
        QCOMPARE(firstChild.value(QStringLiteral("resizable")).toBool(), false);
        const QVariantMap secondChild = children.at(1).toMap();
        QCOMPARE(secondChild.value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("weather"));
        QCOMPARE(secondChild.value(QStringLiteral("x")).toReal(), 112.0);
        QCOMPARE(secondChild.value(QStringLiteral("y")).toReal(), 32.0);
        QCOMPARE(secondChild.value(QStringLiteral("width")).toReal(), 220.0);
        QCOMPARE(secondChild.value(QStringLiteral("height")).toReal(), 144.0);
        QCOMPARE(secondChild.value(QStringLiteral("resizable")).toBool(), true);

        const QList<QString> loaded = layout.activePluginIds();
        QCOMPARE(loaded.size(), 3);
        QVERIFY(loaded.contains(QStringLiteral("container")));
        QVERIFY(loaded.contains(QStringLiteral("file")));
        QVERIFY(loaded.contains(QStringLiteral("weather")));

        const QJsonObject root = readRootObject(path);
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 2);
        const QJsonObject persisted = readFirstItem(path);
        QCOMPARE(persisted.value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("container"));
        QVERIFY(!persisted.contains(QStringLiteral("width")));
        QVERIFY(!persisted.contains(QStringLiteral("height")));
        const QJsonArray persistedChildren = persisted.value(QStringLiteral("children")).toArray();
        QCOMPARE(persistedChildren.size(), 2);
        QCOMPARE(persistedChildren.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("file"));
        QCOMPARE(persistedChildren.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("weather"));
    }

    DesktopLayout reloaded(path, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 1);
    const QModelIndex container = reloaded.index(0, 0);
    QCOMPARE(reloaded.data(container, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("container"));
    QCOMPARE(reloaded.data(container, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(container, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(container, DesktopLayout::ItemWidthRole).toReal(), 340.0);
    QCOMPARE(reloaded.data(container, DesktopLayout::ItemHeightRole).toReal(), 184.0);
    const QVariantList children = reloaded.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    QVERIFY(reloaded.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::createdContainerDoesNotAbsorbOtherPlugins()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testTemplateDirectory());
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("weather"));
    layout.addPlugin(QStringLiteral("clock"));
    layout.moveItem(1, 80.0, 24.0, false);
    layout.moveItem(2, 320.0, 100.0, false);

    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 2);

    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 340.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 184.0);
    const QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));

    const QModelIndex clock = layout.index(1, 0);
    QCOMPARE(layout.data(clock, DesktopLayout::PluginIdRole).toString(), QStringLiteral("clock"));
    QVERIFY(!layout.data(clock, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(clock, DesktopLayout::PosXRole).toReal(), 372.0);
    QCOMPARE(layout.data(clock, DesktopLayout::PosYRole).toReal(), 100.0);

    const QRectF containerRect(layout.data(container, DesktopLayout::PosXRole).toReal(),
                               layout.data(container, DesktopLayout::PosYRole).toReal(),
                               layout.data(container, DesktopLayout::ItemWidthRole).toReal(),
                               layout.data(container, DesktopLayout::ItemHeightRole).toReal());
    const QRectF clockRect(layout.data(clock, DesktopLayout::PosXRole).toReal(),
                           layout.data(clock, DesktopLayout::PosYRole).toReal(),
                           layout.data(clock, DesktopLayout::ItemWidthRole).toReal(),
                           layout.data(clock, DesktopLayout::ItemHeightRole).toReal());
    QVERIFY(!DesktopPlacement::overlap(containerRect, clockRect).intersects());
}

void TestDesktopLayout::containerAbsorbsAndChildReorder()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"clock","x":600,"y":400}
        ]})"));

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);

    // 拖动时钟与容器明显重叠（深度 >24px）松手：被容器吸收
    layout.moveItem(1, 100.0, 40.0, false);
    QSignalSpy absorbResetSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(absorbResetSpy.count(), 1);
    QCOMPARE(layout.rowCount(), 1);
    QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 264.0);
    QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 3);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("x")).toReal(), 112.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("clock"));
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("y")).toReal(), 136.0);

    // 固定尺寸子项不可缩放
    const QVariantMap fixed = layout.resizeChild(0, 0, 96.0, 96.0, 30.0, 30.0,
                                                 QStringLiteral("bottomRight"), 1000.0,
                                                 800.0, false);
    QCOMPARE(fixed.value(QStringLiteral("width")).toReal(), 96.0);
    QCOMPARE(fixed.value(QStringLiteral("height")).toReal(), 96.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 264.0);

    // 子项在自身槽位松手：不改变顺序
    QSignalSpy noopDataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.finishChildDrag(0, 0, 32.0, 56.0, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(noopDataSpy.count(), 0);
    QCOMPARE(layout.data(container, DesktopLayout::ChildrenRole)
                 .toList()
                 .at(0)
                 .toMap()
                 .value(QStringLiteral("pluginId"))
                 .toString(),
             QStringLiteral("file"));

    // 把文件拖到文件夹槽位中心松手：顺序变为 文件夹、文件、时钟
    QSignalSpy reorderResetSpy(&layout, &QAbstractItemModel::modelReset);
    QSignalSpy reorderDataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.finishChildDrag(0, 0, 136.0, 56.0, 1000.0, 800.0);
    QCOMPARE(reorderResetSpy.count(), 0);
    QCOMPARE(reorderDataSpy.count(), 1);
    QCOMPARE(layout.rowCount(), 1);
    container = layout.index(0, 0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 264.0);
    children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 3);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("x")).toReal(), 112.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("clock"));
    const QJsonArray persisted =
        readFirstItem(path).value(QStringLiteral("children")).toArray();
    QCOMPARE(persisted.size(), 3);
    QCOMPARE(persisted.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(persisted.at(2).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("clock"));

    // 再把文件夹拖回文件槽位中心松手：顺序恢复为 文件、文件夹、时钟
    layout.finishChildDrag(0, 0, 136.0, 56.0, 1000.0, 800.0);
    container = layout.index(0, 0);
    children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("x")).toReal(), 112.0);
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("clock"));
    const QJsonArray restored =
        readFirstItem(path).value(QStringLiteral("children")).toArray();
    QCOMPARE(restored.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(restored.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(restored.at(2).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("clock"));
}

void TestDesktopLayout::containerSingleChildDissolvesOnDetach()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"file","x":600,"y":400}
        ]})"));

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 从两子项容器拖出一个子项：容器仅剩一个子项，容器删除，剩余子项回到容器原位置
    QSignalSpy detachSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishChildDrag(0, 1, 680.0, 440.0, 1000.0, 800.0);
    QCOMPARE(detachSpy.count(), 1);
    QCOMPARE(layout.rowCount(), 3);
    for (int row = 0; row < layout.rowCount(); ++row)
        QVERIFY(!layout.data(layout.index(row, 0), DesktopLayout::IsContainerRole).toBool());

    const QModelIndex remaining = layout.index(0, 0);
    QCOMPARE(layout.data(remaining, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(remaining, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(remaining, DesktopLayout::PosYRole).toReal(), 24.0);

    const QModelIndex other = layout.index(1, 0);
    QCOMPARE(layout.data(other, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(other, DesktopLayout::PosXRole).toReal(), 600.0);
    QCOMPARE(layout.data(other, DesktopLayout::PosYRole).toReal(), 400.0);

    const QModelIndex detached = layout.index(2, 0);
    QCOMPARE(layout.data(detached, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(detached, DesktopLayout::PosXRole).toReal(), 704.0);
    QCOMPARE(layout.data(detached, DesktopLayout::PosYRole).toReal(), 440.0);

    const QJsonArray persisted = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 3);
    for (const QJsonValue &value : persisted)
        QVERIFY(value.toObject().value(QStringLiteral("pluginId")).toString()
                != QStringLiteral("container"));

    DesktopLayout reloaded(path, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 3);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(reloaded.index(2, 0), DesktopLayout::PosXRole).toReal(), 704.0);
    QCOMPARE(reloaded.data(reloaded.index(2, 0), DesktopLayout::PosYRole).toReal(), 440.0);
    QVERIFY(!reloaded.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::containerBelowTwoChildrenNormalizedOnLoad()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":10,"y":20,"children":[]},
            {"pluginId":"container","x":30,"y":40,"children":[{"pluginId":"unknown"}]},
            {"pluginId":"container","x":100,"y":120,"children":[{"pluginId":"file"}]},
            {"pluginId":"file","x":500,"y":400}
        ]})"));

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex dissolved = layout.index(0, 0);
    QCOMPARE(layout.data(dissolved, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QVERIFY(!layout.data(dissolved, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(dissolved, DesktopLayout::PosXRole).toReal(), 100.0);
    QCOMPARE(layout.data(dissolved, DesktopLayout::PosYRole).toReal(), 120.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 500.0);
    QVERIFY(!layout.activePluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::containerDragAbsorbsAndNoNesting()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":580,"y":380,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"file","x":600,"y":400}
        ]})"));

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);

    // 容器拖动到普通组件上明显重叠松手：吸收该组件
    layout.finishItemDrop(0, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 580.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 380.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 136.0);
    const QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 3);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(children.at(2).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));

    // 两个非空容器明显重叠松手：只弹开，不嵌套
    const QString nestedPath = dir.filePath(QStringLiteral("nested.json"));
    QVERIFY(writeDesktopJson(
        nestedPath,
        R"({"version":2,"items":[
            {"pluginId":"container","x":580,"y":380,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"container","x":600,"y":400,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]}
        ]})"));
    DesktopLayout nested(nestedPath, testTemplateDirectory());
    QCOMPARE(nested.rowCount(), 2);
    nested.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(nested.rowCount(), 2);
    const QModelIndex first = nested.index(0, 0);
    const QModelIndex second = nested.index(1, 0);
    QVERIFY(nested.data(first, DesktopLayout::IsContainerRole).toBool());
    QVERIFY(nested.data(second, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(nested.data(second, DesktopLayout::PosXRole).toReal(), 600.0);
    QCOMPARE(nested.data(second, DesktopLayout::PosYRole).toReal(), 524.0);
    QCOMPARE(nested.data(first, DesktopLayout::ChildrenRole).toList().size(), 2);
    QCOMPARE(nested.data(second, DesktopLayout::ChildrenRole).toList().size(), 2);

    const QRectF firstRect(nested.data(first, DesktopLayout::PosXRole).toReal(),
                           nested.data(first, DesktopLayout::PosYRole).toReal(),
                           nested.data(first, DesktopLayout::ItemWidthRole).toReal(),
                           nested.data(first, DesktopLayout::ItemHeightRole).toReal());
    const QRectF secondRect(nested.data(second, DesktopLayout::PosXRole).toReal(),
                            nested.data(second, DesktopLayout::PosYRole).toReal(),
                            nested.data(second, DesktopLayout::ItemWidthRole).toReal(),
                            nested.data(second, DesktopLayout::ItemHeightRole).toReal());
    QVERIFY(!DesktopPlacement::overlap(firstRect, secondRect).intersects());
}

void TestDesktopLayout::resizeChildUpdatesContainer()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":272,"y":24,"children":[
                {"pluginId":"weather","width":220,"height":144},
                {"pluginId":"file","width":96,"height":96}
            ]}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 272.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 340.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 184.0);

    // 右下角缩放子项：变宽后固定文件子项换行，容器高度随内容增长，未松手不写盘
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    const QVariantMap resized = layout.resizeChild(0, 0, 220.0, 144.0, 40.0, 20.0,
                                                   QStringLiteral("bottomRight"), 1000.0, 800.0,
                                                   false);
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(resized.value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(resized.value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(resized.value(QStringLiteral("width")).toReal(), 260.0);
    QCOMPARE(resized.value(QStringLiteral("height")).toReal(), 164.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 276.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 308.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 220.0);

    layout.commitItemPosition(0);
    QCOMPARE(readRootObject(path).value(QStringLiteral("version")).toInt(), 2);
    QVERIFY(!readFirstItem(path).contains(QStringLiteral("width")));
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 260.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("height")).toDouble(), 164.0);

    // 宽度超过容器默认宽度后容器变宽
    const QVariantMap widened = layout.resizeChild(0, 0, 260.0, 164.0, 200.0, 0.0,
                                                   QStringLiteral("right"), 1000.0, 800.0, true);
    QCOMPARE(widened.value(QStringLiteral("width")).toReal(), 460.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 476.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 308.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 460.0);

    // 低于插件最小宽度时夹取到最小宽度
    const QVariantMap minimum = layout.resizeChild(0, 0, 460.0, 164.0, -500.0, 0.0,
                                                   QStringLiteral("right"), 1000.0, 800.0, true);
    QCOMPARE(minimum.value(QStringLiteral("width")).toReal(), 180.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 300.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 204.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 180.0);

    // 宽度受视口剩余空间约束：容器右边贴到 viewport - 8
    const QVariantMap bounded = layout.resizeChild(0, 0, 180.0, 164.0, 10000.0, 0.0,
                                                   QStringLiteral("right"), 1000.0, 800.0, true);
    QCOMPARE(bounded.value(QStringLiteral("width")).toReal(), 704.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 720.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 308.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal()
                 + layout.data(container, DesktopLayout::ItemWidthRole).toReal(),
             992.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 704.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("height")).toDouble(), 164.0);
}

void TestDesktopLayout::containerPersistenceAndInvalidChildren()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"version\":2,\"items\":["
               "{\"pluginId\":\"container\",\"x\":10,\"y\":20,\"children\":["
               "{\"pluginId\":\"weather\",\"width\":260,\"height\":180},"
               "{\"pluginId\":\"unknown\",\"width\":50,\"height\":50},"
               "{\"pluginId\":\"container\",\"width\":100,\"height\":100},"
               "{\"pluginId\":\"file\",\"width\":500,\"height\":500},"
               "{\"pluginId\":\"clock\",\"width\":\"bad\",\"height\":-1}]},"
               "{\"pluginId\":\"folder\",\"x\":500,\"y\":400}]}");
    file.close();

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex container = layout.index(0, 0);
    QCOMPARE(layout.data(container, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("container"));
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(container, DesktopLayout::PosXRole).toReal(), 10.0);
    QCOMPARE(layout.data(container, DesktopLayout::PosYRole).toReal(), 20.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemWidthRole).toReal(), 308.0);
    QCOMPARE(layout.data(container, DesktopLayout::ItemHeightRole).toReal(), 348.0);

    const QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 3);
    const QVariantMap weather = children.at(0).toMap();
    QCOMPARE(weather.value(QStringLiteral("pluginId")).toString(), QStringLiteral("weather"));
    QCOMPARE(weather.value(QStringLiteral("width")).toReal(), 260.0);
    QCOMPARE(weather.value(QStringLiteral("height")).toReal(), 180.0);
    QCOMPARE(weather.value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(weather.value(QStringLiteral("y")).toReal(), 32.0);
    QCOMPARE(weather.value(QStringLiteral("resizable")).toBool(), true);
    const QVariantMap fixedFile = children.at(1).toMap();
    QCOMPARE(fixedFile.value(QStringLiteral("pluginId")).toString(), QStringLiteral("file"));
    QCOMPARE(fixedFile.value(QStringLiteral("width")).toReal(), 96.0);
    QCOMPARE(fixedFile.value(QStringLiteral("height")).toReal(), 96.0);
    QCOMPARE(fixedFile.value(QStringLiteral("x")).toReal(), 8.0);
    QCOMPARE(fixedFile.value(QStringLiteral("y")).toReal(), 220.0);
    QVERIFY(!fixedFile.value(QStringLiteral("titleBarVisible")).toBool());
    const QVariantMap clock = children.at(2).toMap();
    QCOMPARE(clock.value(QStringLiteral("pluginId")).toString(), QStringLiteral("clock"));
    QCOMPARE(clock.value(QStringLiteral("width")).toReal(), 188.0);
    QCOMPARE(clock.value(QStringLiteral("height")).toReal(), 120.0);
    QCOMPARE(clock.value(QStringLiteral("x")).toReal(), 112.0);
    QCOMPARE(clock.value(QStringLiteral("y")).toReal(), 220.0);

    const QModelIndex folder = layout.index(1, 0);
    QCOMPARE(layout.data(folder, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(folder, DesktopLayout::PosXRole).toReal(), 500.0);
    QCOMPARE(layout.data(folder, DesktopLayout::PosYRole).toReal(), 400.0);

    const QList<QString> loaded = layout.activePluginIds();
    QCOMPARE(loaded.size(), 5);
    QVERIFY(loaded.contains(QStringLiteral("container")));
    QVERIFY(loaded.contains(QStringLiteral("weather")));
    QVERIFY(loaded.contains(QStringLiteral("file")));
    QVERIFY(loaded.contains(QStringLiteral("clock")));
    QVERIFY(loaded.contains(QStringLiteral("folder")));
}

void TestDesktopLayout::persistsAcrossInstances()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(path, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.moveItem(1, 300.0, 200.0, true);
    }

    DesktopLayout reloaded(path, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    const QModelIndex first = reloaded.index(0, 0);
    QCOMPARE(reloaded.data(first, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(reloaded.data(first, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(first, DesktopLayout::PosYRole).toReal(), 24.0);

    const QModelIndex second = reloaded.index(1, 0);
    QCOMPARE(reloaded.data(second, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));
    QCOMPARE(reloaded.data(second, DesktopLayout::PosXRole).toReal(), 300.0);
    QCOMPARE(reloaded.data(second, DesktopLayout::PosYRole).toReal(), 200.0);
    QCOMPARE(reloaded.data(second, DesktopLayout::ItemWidthRole).toReal(), 220.0);
    QCOMPARE(reloaded.data(second, DesktopLayout::ItemHeightRole).toReal(), 144.0);
    QCOMPARE(reloaded.data(second, DesktopLayout::ResizableRole).toBool(), true);
    QCOMPARE(reloaded.activePluginIds().size(), 2);
}

void TestDesktopLayout::persistedSizesAndCompatibility()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"version\":1,\"items\":["
               "{\"pluginId\":\"weather\",\"x\":10,\"y\":20,\"width\":260,\"height\":180},"
               "{\"pluginId\":\"clock\",\"x\":30,\"y\":40,\"width\":10,\"height\":9999},"
               "{\"pluginId\":\"clock\",\"x\":50,\"y\":60},"
               "{\"pluginId\":\"file\",\"x\":70,\"y\":80,\"width\":500,\"height\":500},"
               "{\"pluginId\":\"folder\",\"x\":90,\"y\":100,\"width\":\"bad\",\"height\":-1}]}");
    file.close();

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 5);

    const QModelIndex weather = layout.index(0, 0);
    QCOMPARE(layout.data(weather, DesktopLayout::ItemWidthRole).toReal(), 260.0);
    QCOMPARE(layout.data(weather, DesktopLayout::ItemHeightRole).toReal(), 180.0);

    // 小于最小尺寸时夹取到最小值；缺失 max 表示不设上限
    const QModelIndex clamped = layout.index(1, 0);
    QCOMPARE(layout.data(clamped, DesktopLayout::ItemWidthRole).toReal(), 160.0);
    QCOMPARE(layout.data(clamped, DesktopLayout::ItemHeightRole).toReal(), 9999.0);

    // 旧文件缺省尺寸回退默认
    const QModelIndex defaults = layout.index(2, 0);
    QCOMPARE(layout.data(defaults, DesktopLayout::ItemWidthRole).toReal(), 188.0);
    QCOMPARE(layout.data(defaults, DesktopLayout::ItemHeightRole).toReal(), 120.0);

    // 固定插件忽略持久化尺寸；文件夹非法尺寸回退默认 96×96
    const QModelIndex fixedFile = layout.index(3, 0);
    QCOMPARE(layout.data(fixedFile, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(fixedFile, DesktopLayout::ItemHeightRole).toReal(), 96.0);

    const QModelIndex invalidFolder = layout.index(4, 0);
    QCOMPARE(layout.data(invalidFolder, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(invalidFolder, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    QVERIFY(!layout.data(invalidFolder, DesktopLayout::TitleBarVisibleRole).toBool());

    QCOMPARE(layout.activePluginIds().size(), 4);
}

void TestDesktopLayout::ignoresInvalidEntries()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\"version\":1,\"items\":["
               "{\"pluginId\":\"file\",\"x\":50,\"y\":60},"
               "{\"pluginId\":\"unknown\",\"x\":10,\"y\":10},"
               "{\"pluginId\":\"clock\",\"x\":\"bad\",\"y\":20},"
               "{\"pluginId\":\"weather\",\"y\":20},"
               "42]}");
    file.close();

    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex first = layout.index(0, 0);
    QCOMPARE(layout.data(first, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(layout.data(first, DesktopLayout::PosXRole).toReal(), 50.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosYRole).toReal(), 60.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    QCOMPARE(layout.activePluginIds().size(), 1);
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("file")));

    const QString brokenPath = dir.filePath(QStringLiteral("broken.json"));
    QFile broken(brokenPath);
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not json");
    broken.close();
    DesktopLayout brokenLayout(brokenPath, testTemplateDirectory());
    QCOMPARE(brokenLayout.rowCount(), 0);
    QVERIFY(brokenLayout.activePluginIds().isEmpty());
}

void TestDesktopLayout::snapPositionExcludesSelf()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("file"));
    layout.moveItem(0, 24.0, 24.0, false);
    layout.moveItem(1, 200.0, 200.0, false);

    // 若把自身算作吸附目标，x=199 会吸附到自身 200；结果应保持 199
    const QVariantMap result = layout.snapPosition(1, 199.0, 100.0, 1000.0, 800.0);
    QCOMPARE(result.value(QStringLiteral("x")).toReal(), 199.0);
    QCOMPARE(result.value(QStringLiteral("y")).toReal(), 100.0);

    // 靠近另一组件左边缘 24：20 → 24
    layout.moveItem(0, 24.0, 24.0, false);
    const QVariantMap snapped = layout.snapPosition(1, 20.0, 100.0, 1000.0, 800.0);
    QCOMPARE(snapped.value(QStringLiteral("x")).toReal(), 24.0);

    // 与另一组件相邻时保留 8px 间距：other right=120 → 目标 128
    layout.moveItem(0, 24.0, 24.0, false);
    layout.moveItem(1, 125.0, 450.0, false);
    const QVariantMap gapped = layout.snapPosition(1, 125.0, 450.0, 1000.0, 800.0);
    QCOMPARE(gapped.value(QStringLiteral("x")).toReal(), 128.0);
    QCOMPARE(gapped.value(QStringLiteral("y")).toReal(), 450.0);

    const QVariantMap invalid = layout.snapPosition(99, 10.0, 20.0, 1000.0, 800.0);
    QCOMPARE(invalid.value(QStringLiteral("x")).toReal(), 10.0);
    QCOMPARE(invalid.value(QStringLiteral("y")).toReal(), 20.0);
}

void TestDesktopLayout::titleBarVisibilityFollowsPlugin()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(path, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("folder"));
        const QModelIndex file = layout.index(0, 0);
        const QModelIndex folder = layout.index(1, 0);
        QVERIFY(!layout.data(file, DesktopLayout::TitleBarVisibleRole).toBool());
        QVERIFY(!layout.data(folder, DesktopLayout::TitleBarVisibleRole).toBool());
        QCOMPARE(layout.data(folder, DesktopLayout::ItemWidthRole).toReal(), 96.0);
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 96.0);

        // 图标态文件夹与文件不显示标题栏，拒绝折叠
        QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(0, true);
        layout.setCollapsed(1, true);
        QCOMPARE(dataSpy.count(), 0);
        QVERIFY(!layout.data(file, DesktopLayout::CollapsedRole).toBool());
        QVERIFY(!layout.data(folder, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 96.0);

        // 拉宽进入列表态：显示标题栏
        const QVariantMap expanded = layout.resizeItem(
            1, 272.0, 24.0, 96.0, 96.0, 104.0, 0.0, QStringLiteral("right"), 1000.0, 800.0,
            true);
        QCOMPARE(expanded.value(QStringLiteral("width")).toReal(), 200.0);
        QCOMPARE(expanded.value(QStringLiteral("height")).toReal(), 96.0);
        QVERIFY(layout.data(folder, DesktopLayout::TitleBarVisibleRole).toBool());
        QCOMPARE(layout.data(folder, DesktopLayout::ItemWidthRole).toReal(), 200.0);
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 96.0);
        QCOMPARE(readRootObject(path)
                     .value(QStringLiteral("items"))
                     .toArray()
                     .at(1)
                     .toObject()
                     .value(QStringLiteral("width"))
                     .toDouble(),
                 200.0);

        // 列表态文件夹可折叠：有效高度 24px，折叠中拒绝缩放
        dataSpy.clear();
        layout.setCollapsed(1, true);
        QCOMPARE(dataSpy.count(), 1);
        QVERIFY(layout.data(folder, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 24.0);
        const QJsonObject persistedCollapsed =
            readRootObject(path).value(QStringLiteral("items")).toArray().at(1).toObject();
        QVERIFY(persistedCollapsed.value(QStringLiteral("collapsed")).toBool());
        QCOMPARE(persistedCollapsed.value(QStringLiteral("width")).toDouble(), 200.0);
        QCOMPARE(persistedCollapsed.value(QStringLiteral("height")).toDouble(), 96.0);
        const QVariantMap blocked = layout.resizeItem(
            1, 272.0, 24.0, 200.0, 96.0, 40.0, 40.0, QStringLiteral("bottomRight"), 1000.0, 800.0,
            false);
        QCOMPARE(blocked.value(QStringLiteral("width")).toReal(), 200.0);
        QCOMPARE(blocked.value(QStringLiteral("height")).toReal(), 24.0);

        layout.setCollapsed(1, false);
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 96.0);
        QVERIFY(!layout.data(folder, DesktopLayout::CollapsedRole).toBool());
        QVERIFY(!readRootObject(path)
                     .value(QStringLiteral("items"))
                     .toArray()
                     .at(1)
                     .toObject()
                     .contains(QStringLiteral("collapsed")));

        // 仅高度拉大也进入列表态
        const QVariantMap tall = layout.resizeItem(
            1, 272.0, 24.0, 200.0, 96.0, 0.0, 4.0, QStringLiteral("bottom"), 1000.0, 800.0, true);
        QCOMPARE(tall.value(QStringLiteral("width")).toReal(), 200.0);
        QCOMPARE(tall.value(QStringLiteral("height")).toReal(), 100.0);
        QVERIFY(layout.data(folder, DesktopLayout::TitleBarVisibleRole).toBool());

        // 缩回 96×96 图标态：隐藏标题栏并拒绝折叠
        const QVariantMap compact = layout.resizeItem(
            1, 272.0, 24.0, 200.0, 100.0, -104.0, -4.0, QStringLiteral("bottomRight"), 1000.0,
            800.0, true);
        QCOMPARE(compact.value(QStringLiteral("width")).toReal(), 96.0);
        QCOMPARE(compact.value(QStringLiteral("height")).toReal(), 96.0);
        QVERIFY(!layout.data(folder, DesktopLayout::TitleBarVisibleRole).toBool());
        dataSpy.clear();
        layout.setCollapsed(1, true);
        QCOMPARE(dataSpy.count(), 0);
        QVERIFY(!layout.data(folder, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(folder, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    }

    // 容器子项：文件/图标态文件夹无标题栏，拉大文件夹后子项标题栏出现且可折叠
    const QString containerPath = dir.filePath(QStringLiteral("container.json"));
    QVERIFY(writeDesktopJson(
        containerPath,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]}
        ]})"));
    DesktopLayout containerLayout(containerPath, testTemplateDirectory());
    QModelIndex container = containerLayout.index(0, 0);
    QCOMPARE(containerLayout.data(container, DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QCOMPARE(containerLayout.data(container, DesktopLayout::ItemHeightRole).toReal(), 136.0);
    QVariantList children =
        containerLayout.data(container, DesktopLayout::ChildrenRole).toList();
    QVERIFY(!children.at(0).toMap().value(QStringLiteral("titleBarVisible")).toBool());
    QVERIFY(!children.at(1).toMap().value(QStringLiteral("titleBarVisible")).toBool());

    const QVariantMap resizedChild = containerLayout.resizeChild(
        0, 1, 96.0, 96.0, 104.0, 0.0, QStringLiteral("right"), 1000.0, 800.0, true);
    QCOMPARE(resizedChild.value(QStringLiteral("width")).toReal(), 200.0);
    QCOMPARE(resizedChild.value(QStringLiteral("height")).toReal(), 96.0);
    children = containerLayout.data(container, DesktopLayout::ChildrenRole).toList();
    QVERIFY(!children.at(0).toMap().value(QStringLiteral("titleBarVisible")).toBool());
    QVERIFY(children.at(1).toMap().value(QStringLiteral("titleBarVisible")).toBool());
    QCOMPARE(containerLayout.data(container, DesktopLayout::ItemWidthRole).toReal(), 320.0);
    QCOMPARE(containerLayout.data(container, DesktopLayout::ItemHeightRole).toReal(), 136.0);

    containerLayout.setChildCollapsed(0, 1, true);
    children = containerLayout.data(container, DesktopLayout::ChildrenRole).toList();
    QVERIFY(children.at(1).toMap().value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("height")).toReal(), 24.0);
    QCOMPARE(containerLayout.data(container, DesktopLayout::ItemHeightRole).toReal(), 136.0);

    QSignalSpy childDataSpy(&containerLayout, &QAbstractItemModel::dataChanged);
    containerLayout.setChildCollapsed(0, 0, true);
    QCOMPARE(childDataSpy.count(), 0);
    QVERIFY(!containerLayout.data(container, DesktopLayout::ChildrenRole)
                 .toList()
                 .at(0)
                 .toMap()
                 .value(QStringLiteral("collapsed"))
                 .toBool());
}

void TestDesktopLayout::collapseTopLevelPersists()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(path, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.moveItem(0, 24.0, 24.0, false);
        layout.moveItem(1, 300.0, 24.0, false);
        layout.commitItemPosition(1);

        const QModelIndex file = layout.index(0, 0);
        const QModelIndex weather = layout.index(1, 0);
        QVERIFY(!layout.data(file, DesktopLayout::TitleBarVisibleRole).toBool());
        QVERIFY(layout.data(weather, DesktopLayout::TitleBarVisibleRole).toBool());

        // 文件不显示标题栏：拒绝折叠，不写 collapsed
        QSignalSpy fileSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(0, true);
        QCOMPARE(fileSpy.count(), 0);
        QVERIFY(!layout.data(file, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(file, DesktopLayout::ItemHeightRole).toReal(), 96.0);
        QVERIFY(!readFirstItem(path).contains(QStringLiteral("collapsed")));

        // 天气显示标题栏：折叠有效高度 24px 并写盘
        QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(1, true);
        QCOMPARE(dataSpy.count(), 1);
        QVERIFY(layout.data(weather, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(weather, DesktopLayout::ItemWidthRole).toReal(), 220.0);
        QCOMPARE(layout.data(weather, DesktopLayout::ItemHeightRole).toReal(), 24.0);
        QJsonObject persistedWeather =
            readRootObject(path).value(QStringLiteral("items")).toArray().at(1).toObject();
        QVERIFY(persistedWeather.value(QStringLiteral("collapsed")).toBool());
        QCOMPARE(persistedWeather.value(QStringLiteral("width")).toDouble(), 220.0);
        QCOMPARE(persistedWeather.value(QStringLiteral("height")).toDouble(), 144.0);

        QSignalSpy noopSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(1, true);
        QCOMPARE(noopSpy.count(), 0);

        const QVariantMap blocked = layout.resizeItem(
            1, 300.0, 24.0, 220.0, 144.0, 40.0, 40.0, QStringLiteral("bottomRight"), 1000.0, 800.0,
            false);
        QCOMPARE(blocked.value(QStringLiteral("width")).toReal(), 220.0);
        QCOMPARE(blocked.value(QStringLiteral("height")).toReal(), 24.0);

        layout.setCollapsed(1, false);
        QCOMPARE(layout.data(weather, DesktopLayout::ItemHeightRole).toReal(), 144.0);
        QVERIFY(!layout.data(weather, DesktopLayout::CollapsedRole).toBool());
        QVERIFY(!readRootObject(path)
                     .value(QStringLiteral("items"))
                     .toArray()
                     .at(1)
                     .toObject()
                     .contains(QStringLiteral("collapsed")));

        layout.setCollapsed(1, true);
        QVERIFY(readRootObject(path)
                    .value(QStringLiteral("items"))
                    .toArray()
                    .at(1)
                    .toObject()
                    .value(QStringLiteral("collapsed"))
                    .toBool());
    }

    DesktopLayout reloaded(path, testTemplateDirectory());
    const QModelIndex reloadedFile = reloaded.index(0, 0);
    QVERIFY(!reloaded.data(reloadedFile, DesktopLayout::CollapsedRole).toBool());
    QCOMPARE(reloaded.data(reloadedFile, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    const QModelIndex reloadedWeather = reloaded.index(1, 0);
    QVERIFY(reloaded.data(reloadedWeather, DesktopLayout::CollapsedRole).toBool());
    QCOMPARE(reloaded.data(reloadedWeather, DesktopLayout::ItemHeightRole).toReal(), 24.0);
    const QJsonObject persistedWeather =
        readRootObject(path).value(QStringLiteral("items")).toArray().at(1).toObject();
    QVERIFY(persistedWeather.value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(persistedWeather.value(QStringLiteral("width")).toDouble(), 220.0);
    QCOMPARE(persistedWeather.value(QStringLiteral("height")).toDouble(), 144.0);
}

void TestDesktopLayout::collapseContainerAndChildren()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"clock"},{"pluginId":"file"}
            ]}
        ]})"));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 308.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 160.0);

    QVariantList children = layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(children.at(0).toMap().value(QStringLiteral("titleBarVisible")).toBool());
    QVERIFY(!children.at(1).toMap().value(QStringLiteral("titleBarVisible")).toBool());

    QSignalSpy childSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.setChildCollapsed(0, 0, true);
    QCOMPARE(childSpy.count(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);
    children = layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(children.at(0).toMap().value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("height")).toReal(), 24.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("height")).toReal(), 96.0);
    QVERIFY(readFirstChild(path).value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(readFirstChild(path).value(QStringLiteral("height")).toDouble(), 120.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 188.0);

    // 文件子项不显示标题栏：拒绝折叠
    childSpy.clear();
    layout.setChildCollapsed(0, 1, true);
    QCOMPARE(childSpy.count(), 0);
    children = layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(!children.at(1).toMap().value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);

    layout.setCollapsed(0, true);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 308.0);
    QVERIFY(readFirstItem(path).value(QStringLiteral("collapsed")).toBool());

    // 折叠容器有效高度仅 24px：放在其下 8px 间隔处的插件不被吸收
    layout.addPlugin(QStringLiteral("file"));
    layout.moveItem(1, 24.0, 56.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));

    layout.setCollapsed(0, false);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);
    layout.setChildCollapsed(0, 0, false);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 160.0);
}

void TestDesktopLayout::removePluginAndNormalizeContainer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // 顶层删除：非法索引忽略；删除后模型与写盘结果同步，重载保持
    const QString topPath = dir.filePath(QStringLiteral("top.json"));
    {
        DesktopLayout layout(topPath, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("weather"));
        layout.addPlugin(QStringLiteral("clock"));
        layout.removeItem(-1);
        layout.removeItem(2);
        QCOMPARE(layout.rowCount(), 2);

        layout.removeItem(0);
        QCOMPARE(layout.rowCount(), 1);
        QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("clock"));
        const QJsonArray items = readRootObject(topPath).value(QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("clock"));
    }
    DesktopLayout reloadedTop(topPath, testTemplateDirectory());
    QCOMPARE(reloadedTop.rowCount(), 1);
    QCOMPARE(reloadedTop.data(reloadedTop.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("clock"));

    // 容器子项删除：三子项删到二仍保留容器并重排；删到一只剩一个时容器析构为顶层并移到原左上角
    const QString childPath = dir.filePath(QStringLiteral("children.json"));
    QVERIFY(writeDesktopJson(
        childPath,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"},{"pluginId":"clock"}
            ]}
        ]})"));
    {
        DesktopLayout layout(childPath, testTemplateDirectory());
        QCOMPARE(layout.rowCount(), 1);
        QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::IsContainerRole).toBool());

        layout.removeChild(0, -1);
        layout.removeChild(5, 0);
        layout.removeChild(0, 3);
        QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList().size(), 3);

        layout.removeChild(0, 2);
        QCOMPARE(layout.rowCount(), 1);
        QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::IsContainerRole).toBool());
        QVariantList children =
            layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
        QCOMPARE(children.size(), 2);
        QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("file"));
        QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("folder"));
        QJsonObject persistedContainer = readFirstItem(childPath);
        QCOMPARE(persistedContainer.value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("container"));
        QCOMPARE(persistedContainer.value(QStringLiteral("children")).toArray().size(), 2);

        layout.removeChild(0, 1);
        QCOMPARE(layout.rowCount(), 1);
        const QModelIndex standalone = layout.index(0, 0);
        QVERIFY(!layout.data(standalone, DesktopLayout::IsContainerRole).toBool());
        QCOMPARE(layout.data(standalone, DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("file"));
        QCOMPARE(layout.data(standalone, DesktopLayout::PosXRole).toReal(), 24.0);
        QCOMPARE(layout.data(standalone, DesktopLayout::PosYRole).toReal(), 24.0);
        const QJsonObject persistedStandalone = readFirstItem(childPath);
        QCOMPARE(persistedStandalone.value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("file"));
        QVERIFY(!persistedStandalone.contains(QStringLiteral("children")));
        QCOMPARE(persistedStandalone.value(QStringLiteral("x")).toDouble(), 24.0);
        QCOMPARE(persistedStandalone.value(QStringLiteral("y")).toDouble(), 24.0);
    }
    DesktopLayout reloadedChild(childPath, testTemplateDirectory());
    QCOMPARE(reloadedChild.rowCount(), 1);
    QCOMPARE(reloadedChild.data(reloadedChild.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QVERIFY(!reloadedChild.data(reloadedChild.index(0, 0), DesktopLayout::IsContainerRole).toBool());

    // 容器整体删除：连同子项一起移除并写盘
    const QString containerPath = dir.filePath(QStringLiteral("container.json"));
    QVERIFY(writeDesktopJson(
        containerPath,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"folder"}
            ]},
            {"pluginId":"clock","x":500,"y":300}
        ]})"));
    {
        DesktopLayout layout(containerPath, testTemplateDirectory());
        QCOMPARE(layout.rowCount(), 2);
        layout.removeItem(0);
        QCOMPARE(layout.rowCount(), 1);
        QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("clock"));
        const QJsonArray items =
            readRootObject(containerPath).value(QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("clock"));
    }
    DesktopLayout reloadedContainer(containerPath, testTemplateDirectory());
    QCOMPARE(reloadedContainer.rowCount(), 1);
    QCOMPARE(reloadedContainer.data(reloadedContainer.index(0, 0), DesktopLayout::PluginIdRole)
                 .toString(),
             QStringLiteral("clock"));
}

void TestDesktopLayout::retranslateNotifies()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    layout.addPlugin(QStringLiteral("clock"));

    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    QSignalSpy pluginsSpy(&layout, &DesktopLayout::availablePluginsChanged);
    layout.retranslate();
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(pluginsSpy.count(), 1);

    DesktopLayout emptyLayout(dir.filePath(QStringLiteral("empty.json")), testTemplateDirectory());
    QSignalSpy emptyDataSpy(&emptyLayout, &QAbstractItemModel::dataChanged);
    emptyLayout.retranslate();
    QCOMPARE(emptyDataSpy.count(), 0);
    QCOMPARE(pluginsSpy.count(), 1);
}

void TestDesktopLayout::dropUrlsCreatesPluginsByType()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(configPath, testTemplateDirectory());

    const QString filePath = dir.filePath(QStringLiteral("note.txt"));
    {
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("placeholder");
    }
    const QString folderPath = dir.filePath(QStringLiteral("projects"));
    QVERIFY(QDir().mkpath(folderPath));

    // 非本地 URL、不存在路径与非法视口不创建插件、不加载库、不写盘
    QCOMPARE(layout.dropUrls({QUrl(QStringLiteral("https://example.com/a")),
                              QUrl::fromLocalFile(dir.filePath(QStringLiteral("missing")))},
                             120.0, 120.0, 1000.0, 800.0),
             0);
    QCOMPARE(layout.rowCount(), 0);
    QVERIFY(layout.activePluginIds().isEmpty());
    QVERIFY(!QFile::exists(configPath));
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filePath)}, 0.0, 0.0, 0.0, 800.0), 0);
    QCOMPARE(layout.rowCount(), 0);
    QVERIFY(layout.activePluginIds().isEmpty());

    // 文件夹 → folder、文件 → file；二者为内置插件，不复制模板实例，仅写盘绑定路径
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(filePath)},
                             300.0, 260.0, 1000.0, 800.0),
             2);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::WidgetSourceRole).toUrl(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FolderWidget.qml")));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::WidgetSourceRole).toUrl(),
             QUrl(QStringLiteral("qrc:/qt/qml/TeakDesk/src/ui/components/FileWidget.qml")));
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString().isEmpty());
    QVERIFY(layout.data(layout.index(1, 0), DesktopLayout::InstanceIdRole).toString().isEmpty());
    QVERIFY(instanceDirectories(dir.filePath(QStringLiteral("plugins"))).isEmpty());
    QCOMPARE(layout.activePluginIds().size(), 2);
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("folder")));
    QVERIFY(layout.activePluginIds().contains(QStringLiteral("file")));

    // 真实名称/系统图标/无背景由 path 与插件能力推导
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString fileAbsolute = QFileInfo(filePath).absoluteFilePath();
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("projects"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note.txt"));
    QVERIFY(!layout.data(layout.index(0, 0), DesktopLayout::BackgroundVisibleRole).toBool());
    QVERIFY(!layout.data(layout.index(1, 0), DesktopLayout::BackgroundVisibleRole).toBool());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(folderAbsolute));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(fileAbsolute));

    // 首个插件（文件夹 96×96）中心对齐落点 (300,260) → (252,212)
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 252.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), 212.0);
    // 第二个文件插件落点相同，被弹开到右侧保留 8px 间距
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 356.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 212.0);
    const QRectF folderRect(252.0, 212.0, 96.0, 96.0);
    const QRectF fileRect(356.0, 212.0, 96.0, 96.0);
    QVERIFY(!DesktopPlacement::overlap(folderRect, fileRect).intersects());

    // 写盘记录本地绝对 path，不写插件 url 字段
    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    const QJsonObject first = items.at(0).toObject();
    QCOMPARE(first.value(QStringLiteral("pluginId")).toString(), QStringLiteral("folder"));
    QCOMPARE(first.value(QStringLiteral("path")).toString(), folderAbsolute);
    QVERIFY(!first.contains(QStringLiteral("url")));
    const QJsonObject second = items.at(1).toObject();
    QCOMPARE(second.value(QStringLiteral("path")).toString(), fileAbsolute);

    // 重启恢复类型、坐标、路径、真实名称与图标
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PosXRole).toReal(), 252.0);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("projects"));
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note.txt"));
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(folderAbsolute));
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(fileAbsolute));
}

void TestDesktopLayout::dropUrlsClampsAndAvoidsOverlap()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filePath = dir.filePath(QStringLiteral("item.txt"));
    {
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("placeholder");
    }

    // 拖放到视口左上/右下之外：夹取 8px 边距（右下 max = viewport - 96 - 8）
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filePath)}, -50.0, -50.0, 1000.0, 800.0), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 8.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), 8.0);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filePath)}, 1100.0, 900.0, 1000.0, 800.0), 1);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), 896.0);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), 696.0);

    // 落在已有顶层项中心：已有项位置不变，新插件被弹开保留 8px 间距
    DesktopLayout second(dir.filePath(QStringLiteral("second.json")), testTemplateDirectory());
    second.addPlugin(QStringLiteral("clock"));
    second.addPlugin(QStringLiteral("file"));
    second.moveItem(1, 500.0, 500.0, false);
    second.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(second.data(second.index(1, 0), DesktopLayout::PosXRole).toReal(), 500.0);
    QCOMPARE(second.data(second.index(1, 0), DesktopLayout::PosYRole).toReal(), 500.0);
    // 时钟位于 (24,24) 尺寸 188×120，中心 (118,84)；拖放文件 96×96 落到该中心
    QCOMPARE(second.dropUrls({QUrl::fromLocalFile(filePath)}, 118.0, 84.0, 1000.0, 800.0), 1);
    QCOMPARE(second.rowCount(), 3);
    QCOMPARE(second.data(second.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("clock"));
    QCOMPARE(second.data(second.index(0, 0), DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(second.data(second.index(0, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(second.data(second.index(2, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(second.data(second.index(2, 0), DesktopLayout::PosXRole).toReal(), 220.0);
    QCOMPARE(second.data(second.index(2, 0), DesktopLayout::PosYRole).toReal(), 36.0);
}

void TestDesktopLayout::dropManyUrlsLaysOutWithoutOverlap()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    QVariantList urls;
    for (int i = 0; i < 12; ++i) {
        const QString filePath = dir.filePath(QStringLiteral("item-%1.txt").arg(i));
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("placeholder");
        urls.append(QUrl::fromLocalFile(filePath));
    }

    DesktopLayout layout(configPath, testTemplateDirectory());
    // 靠近右下角一次拖入 12 个文件：应自动换行/转向空网格位，全部留在视口内且两两保持 8px 间距
    QCOMPARE(layout.dropUrls(urls, 900.0, 700.0, 1000.0, 800.0), 12);
    QCOMPARE(layout.rowCount(), 12);

    QList<QRectF> rects;
    for (int i = 0; i < layout.rowCount(); ++i) {
        const QModelIndex index = layout.index(i, 0);
        QCOMPARE(layout.data(index, DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("file"));
        const qreal x = layout.data(index, DesktopLayout::PosXRole).toReal();
        const qreal y = layout.data(index, DesktopLayout::PosYRole).toReal();
        const qreal width = layout.data(index, DesktopLayout::ItemWidthRole).toReal();
        const qreal height = layout.data(index, DesktopLayout::ItemHeightRole).toReal();
        QCOMPARE(width, 96.0);
        QCOMPARE(height, 96.0);
        QVERIFY(x >= 8.0);
        QVERIFY(y >= 8.0);
        QVERIFY(x + width <= 1000.0 - 8.0 + 0.01);
        QVERIFY(y + height <= 800.0 - 8.0 + 0.01);
        rects.append(QRectF(x, y, width, height));
    }
    for (int i = 0; i < rects.size(); ++i) {
        for (int j = i + 1; j < rects.size(); ++j) {
            const QRectF &a = rects.at(i);
            const QRectF &b = rects.at(j);
            const bool separated = a.right() + 8.0 <= b.left() + 0.01
                                   || b.right() + 8.0 <= a.left() + 0.01
                                   || a.bottom() + 8.0 <= b.top() + 0.01
                                   || b.bottom() + 8.0 <= a.top() + 0.01;
            QVERIFY2(separated, qPrintable(QStringLiteral("rect %1 overlaps %2").arg(i).arg(j)));
        }
    }

    const QJsonArray persisted =
        readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 12);
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 12);
}

void TestDesktopLayout::longFileNameGrowsHeightDownward()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString longFilePath =
        dir.filePath(QStringLiteral("a-very-long-file-name-that-wraps-downward.txt"));
    const QString longFolderPath =
        dir.filePath(QStringLiteral("a-very-long-folder-name-that-wraps-downward"));
    {
        QFile file(longFilePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("placeholder");
    }
    QVERIFY(QDir().mkpath(longFolderPath));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(longFilePath)}, 200.0, 250.0, 1000.0, 800.0),
             1);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(longFolderPath)}, 500.0, 250.0, 1000.0, 800.0),
             1);
    QCOMPARE(layout.rowCount(), 2);

    const QModelIndex fileIndex = layout.index(0, 0);
    const QModelIndex folderIndex = layout.index(1, 0);
    const qreal fileHeight = layout.data(fileIndex, DesktopLayout::ItemHeightRole).toReal();
    const qreal folderHeight = layout.data(folderIndex, DesktopLayout::ItemHeightRole).toReal();
    // 名称换行后有效高度向下增长，图标卡片宽度与文件夹图标态（无标题栏）保持不变
    QVERIFY(fileHeight > 96.0);
    QVERIFY(folderHeight > 96.0);
    QVERIFY(!layout.data(fileIndex, DesktopLayout::TitleBarVisibleRole).toBool());
    QVERIFY(!layout.data(folderIndex, DesktopLayout::TitleBarVisibleRole).toBool());
    QCOMPARE(layout.data(fileIndex, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::ItemWidthRole).toReal(), 96.0);

    // 额外行高不写入原始持久化尺寸；重启后按名称重新计算得到相同高度
    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("height")).toDouble(), 96.0);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("height")).toDouble(), 96.0);

    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::ItemHeightRole).toReal(),
             fileHeight);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::ItemHeightRole).toReal(),
             folderHeight);
    QVERIFY(!reloaded.data(reloaded.index(1, 0), DesktopLayout::TitleBarVisibleRole).toBool());

    // 容器内长名称子项同样按增高后的高度参与自动换行，容器随之向下增高
    DesktopLayout containerLayout(dir.filePath(QStringLiteral("container.json")),
                                  testTemplateDirectory());
    QCOMPARE(containerLayout.dropUrls(
                 {QUrl::fromLocalFile(longFilePath), QUrl::fromLocalFile(longFolderPath)}, 200.0,
                 250.0, 1000.0, 800.0),
             2);
    const qreal x0 = containerLayout.data(containerLayout.index(0, 0),
                                         DesktopLayout::PosXRole).toReal();
    const qreal y0 = containerLayout.data(containerLayout.index(0, 0),
                                         DesktopLayout::PosYRole).toReal();
    containerLayout.moveItem(1, x0 + 30.0, y0 + 30.0, false);
    containerLayout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(containerLayout.rowCount(), 1);
    const QModelIndex container = containerLayout.index(0, 0);
    QVERIFY(containerLayout.data(container, DesktopLayout::IsContainerRole).toBool());
    QVERIFY(containerLayout.data(container, DesktopLayout::ItemHeightRole).toReal() > 136.0);
    const QVariantList children =
        containerLayout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QVERIFY(children.at(0).toMap().value(QStringLiteral("height")).toReal() > 96.0);
    QVERIFY(children.at(1).toMap().value(QStringLiteral("height")).toReal() > 96.0);
    const QJsonArray persistedChildren =
        readFirstItem(dir.filePath(QStringLiteral("container.json")))
            .value(QStringLiteral("children"))
            .toArray();
    QCOMPARE(persistedChildren.at(0).toObject().value(QStringLiteral("height")).toDouble(), 96.0);
}

void TestDesktopLayout::fileFolderAppearanceRoles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(configPath, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("folder"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.addPlugin(QStringLiteral("clock"));

        // 市场添加的无路径文件/文件夹：使用本地化插件名 + 通用系统图标，仍无卡片背景
        const QModelIndex fileIndex = layout.index(0, 0);
        QCOMPARE(layout.data(fileIndex, DesktopLayout::PluginNameRole).toString(),
                 QStringLiteral("File"));
        QVERIFY(!layout.data(fileIndex, DesktopLayout::BackgroundVisibleRole).toBool());
        QCOMPARE(layout.data(fileIndex, DesktopLayout::IconSourceRole).toUrl().toString(),
                 QStringLiteral("image://fileicon/generic/file"));

        const QModelIndex folderIndex = layout.index(1, 0);
        QCOMPARE(layout.data(folderIndex, DesktopLayout::PluginNameRole).toString(),
                 QStringLiteral("Folder"));
        QVERIFY(!layout.data(folderIndex, DesktopLayout::BackgroundVisibleRole).toBool());
        QCOMPARE(layout.data(folderIndex, DesktopLayout::IconSourceRole).toUrl().toString(),
                 QStringLiteral("image://fileicon/generic/folder"));

        // 天气/时钟保持卡片背景与占位图元
        const QModelIndex weatherIndex = layout.index(2, 0);
        QCOMPARE(layout.data(weatherIndex, DesktopLayout::PluginNameRole).toString(),
                 QStringLiteral("Weather"));
        QVERIFY(layout.data(weatherIndex, DesktopLayout::BackgroundVisibleRole).toBool());
        QVERIFY(layout.data(weatherIndex, DesktopLayout::IconSourceRole).toUrl().isEmpty());
        const QModelIndex clockIndex = layout.index(3, 0);
        QVERIFY(layout.data(clockIndex, DesktopLayout::BackgroundVisibleRole).toBool());
        QVERIFY(layout.data(clockIndex, DesktopLayout::IconSourceRole).toUrl().isEmpty());

        const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 4);
        QVERIFY(!items.at(0).toObject().contains(QStringLiteral("path")));
        QVERIFY(!items.at(1).toObject().contains(QStringLiteral("path")));
    }

    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("File"));
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             QStringLiteral("image://fileicon/generic/file"));
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
             QStringLiteral("image://fileicon/generic/folder"));
    QVERIFY(reloaded.data(reloaded.index(2, 0), DesktopLayout::BackgroundVisibleRole).toBool());
    QVERIFY(reloaded.data(reloaded.index(2, 0), DesktopLayout::IconSourceRole).toUrl().isEmpty());
}

void TestDesktopLayout::filePathsSurviveContainerLifecycle()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString pathA = dir.filePath(QStringLiteral("alpha.txt"));
    const QString pathB = dir.filePath(QStringLiteral("beta.txt"));
    for (const QString &path : {pathA, pathB}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("placeholder");
    }
    const QString absoluteA = QFileInfo(pathA).absoluteFilePath();
    const QString absoluteB = QFileInfo(pathB).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(pathA)}, 100.0, 100.0, 1000.0, 800.0), 1);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(pathB)}, 500.0, 100.0, 1000.0, 800.0), 1);
    // 把 beta 深度重叠到 alpha 上：自动建容器，仅收纳这两个带路径的文件插件
    layout.moveItem(1, 70.0, 40.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginName")).toString(),
             QStringLiteral("alpha.txt"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginName")).toString(),
             QStringLiteral("beta.txt"));
    QVERIFY(!children.at(0).toMap().value(QStringLiteral("backgroundVisible")).toBool());
    QVERIFY(!children.at(1).toMap().value(QStringLiteral("backgroundVisible")).toBool());
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("iconSource")).toUrl().toString(),
             expectedPathIconSource(absoluteA));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("iconSource")).toUrl().toString(),
             expectedPathIconSource(absoluteB));

    const QJsonArray persistedChildren =
        readFirstItem(configPath).value(QStringLiteral("children")).toArray();
    QCOMPARE(persistedChildren.size(), 2);
    QCOMPARE(persistedChildren.at(0).toObject().value(QStringLiteral("path")).toString(),
             absoluteA);
    QCOMPARE(persistedChildren.at(1).toObject().value(QStringLiteral("path")).toString(),
             absoluteB);

    // 重新加载后容器子项仍保留真实名称与图标
    {
        DesktopLayout reloaded(configPath, testTemplateDirectory());
        QCOMPARE(reloaded.rowCount(), 1);
        const QVariantList reloadedChildren =
            reloaded.data(reloaded.index(0, 0), DesktopLayout::ChildrenRole).toList();
        QCOMPARE(reloadedChildren.size(), 2);
        QCOMPARE(reloadedChildren.at(0).toMap().value(QStringLiteral("pluginName")).toString(),
                 QStringLiteral("alpha.txt"));
        QCOMPARE(
            reloadedChildren.at(1).toMap().value(QStringLiteral("iconSource")).toUrl().toString(),
            expectedPathIconSource(absoluteB));

        // 把 beta 拖出容器：容器只剩 alpha → 析构为顶层，两者都应保留 path 与外观
        reloaded.finishChildDrag(0, 1, 700.0, 500.0, 1000.0, 800.0);
        QCOMPARE(reloaded.rowCount(), 2);
        QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginNameRole).toString(),
                 QStringLiteral("alpha.txt"));
        QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginNameRole).toString(),
                 QStringLiteral("beta.txt"));
        QVERIFY(!reloaded.data(reloaded.index(0, 0), DesktopLayout::BackgroundVisibleRole).toBool());
        QVERIFY(!reloaded.data(reloaded.index(1, 0), DesktopLayout::BackgroundVisibleRole).toBool());
        QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
                 expectedPathIconSource(absoluteA));
        QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::IconSourceRole).toUrl().toString(),
                 expectedPathIconSource(absoluteB));
    }

    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("path")).toString(), absoluteA);
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("path")).toString(), absoluteB);
}

void TestDesktopLayout::folderSettingsAndFilterEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filesDir = dir.filePath(QStringLiteral("files"));
    const QDir files(filesDir);
    QVERIFY(QDir().mkpath(files.filePath(QStringLiteral("nested"))));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("alpha.txt")), 2048,
                           QDateTime(QDate(2025, 1, 10), QTime(12, 0))));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("beta.PNG")), 4096,
                           QDateTime(QDate(2025, 2, 15), QTime(12, 0))));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("gamma.log")), 512,
                           QDateTime(QDate(2025, 3, 1), QTime(12, 0))));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("nested/nested.txt")), 64,
                           QDateTime(QDate(2025, 2, 15), QTime(12, 0))));

    const QString absoluteFiles = QFileInfo(filesDir).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(configPath, testTemplateDirectory());

    // 外部拖入文件夹：自动绑定路径、默认不过滤且不递归，列表态显示全部直接子文件与子文件夹
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filesDir)}, 120.0, 120.0, 1000.0, 800.0), 1);
    const QModelIndex folderIndex = layout.index(0, 0);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("files"));
    const QVariantMap initial = layout.folderSettingsData(0, -1);
    QCOMPARE(initial.value(QStringLiteral("path")).toString(), absoluteFiles);
    QCOMPARE(initial.value(QStringLiteral("paths")).toList().size(), 1);
    QCOMPARE(initial.value(QStringLiteral("paths")).toList().at(0).toString(), absoluteFiles);
    QVERIFY(initial.value(QStringLiteral("extensions")).toString().isEmpty());
    QVERIFY(!initial.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(initial.value(QStringLiteral("sort")).toString(), QStringLiteral("name"));
    QCOMPARE(initial.value(QStringLiteral("display")).toString(), QStringLiteral("grid"));
    QVERIFY(!initial.contains(QStringLiteral("dateField")));
    QVERIFY(!initial.contains(QStringLiteral("minSizeKB")));
    QVERIFY(!initial.contains(QStringLiteral("maxSizeKB")));

    QVariantList entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entryNames(entries),
             (QStringList{QStringLiteral("alpha.txt"), QStringLiteral("beta.PNG"),
                          QStringLiteral("gamma.log"), QStringLiteral("nested")}));
    QCOMPARE(entries.at(1).toMap().value(QStringLiteral("iconSource")).toString(),
             expectedPathIconSource(QFileInfo(files.filePath(QStringLiteral("beta.PNG")))
                                        .absoluteFilePath()));
    QCOMPARE(entries.at(3).toMap().value(QStringLiteral("iconSource")).toString(),
             expectedPathIconSource(QFileInfo(files.filePath(QStringLiteral("nested")))
                                        .absoluteFilePath()));
    // 条目元数据供悬停提示：文件大小/修改时间与目录标记，子文件夹大小固定 -1
    const QVariantMap alphaEntry = entries.at(0).toMap();
    QVERIFY(!alphaEntry.value(QStringLiteral("isDir")).toBool());
    QCOMPARE(alphaEntry.value(QStringLiteral("sizeBytes")).toLongLong(), qint64(2048));
    QCOMPARE(alphaEntry.value(QStringLiteral("modifiedMs")).toLongLong(),
             QFileInfo(files.filePath(QStringLiteral("alpha.txt")))
                 .lastModified()
                 .toMSecsSinceEpoch());
    const QVariantMap nestedEntry = entries.at(3).toMap();
    QVERIFY(nestedEntry.value(QStringLiteral("isDir")).toBool());
    QCOMPARE(nestedEntry.value(QStringLiteral("sizeBytes")).toLongLong(), qint64(-1));
    QVERIFY(nestedEntry.value(QStringLiteral("modifiedMs")).toLongLong() > 0);

    // 扩展名过滤：支持逗号分隔、前导点与大小写归一化，子文件夹始终显示不受过滤影响
    QVariantMap result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("path"), absoluteFiles},
                {QStringLiteral("extensions"), QStringLiteral("PNG, .txt")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entryNames(entries),
             (QStringList{QStringLiteral("alpha.txt"), QStringLiteral("beta.PNG"),
                          QStringLiteral("nested")}));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("extensions")).toString(),
             QStringLiteral("png, txt"));
    QJsonObject filterObject =
        readFirstItem(configPath).value(QStringLiteral("filter")).toObject();
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().size(), 2);
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().at(0).toString(),
             QStringLiteral("png"));
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().at(1).toString(),
             QStringLiteral("txt"));
    QVERIFY(!filterObject.contains(QStringLiteral("recursive")));
    QVERIFY(!filterObject.contains(QStringLiteral("sort")));
    QVERIFY(!filterObject.contains(QStringLiteral("display")));
    QVERIFY(!filterObject.contains(QStringLiteral("dateField")));
    QVERIFY(!filterObject.contains(QStringLiteral("minSize")));

    // 支持 *.txt 写法；* 表示全部并按默认过滤省略写入
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("path"), absoluteFiles},
                {QStringLiteral("extensions"), QStringLiteral("*.txt")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entryNames(entries),
             (QStringList{QStringLiteral("alpha.txt"), QStringLiteral("nested")}));
    filterObject = readFirstItem(configPath).value(QStringLiteral("filter")).toObject();
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().size(), 1);
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().at(0).toString(),
             QStringLiteral("txt"));

    // 勾选递归：按深度优先显示子文件夹内容，子文件夹条目仍始终显示
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("path"), absoluteFiles},
                {QStringLiteral("extensions"), QStringLiteral("*.txt")},
                {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entryNames(entries),
             (QStringList{QStringLiteral("alpha.txt"), QStringLiteral("nested"),
                          QStringLiteral("nested.txt")}));
    QVERIFY(layout.folderSettingsData(0, -1).value(QStringLiteral("recursive")).toBool());
    filterObject = readFirstItem(configPath).value(QStringLiteral("filter")).toObject();
    QCOMPARE(filterObject.value(QStringLiteral("recursive")).toBool(), true);

    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("path"), absoluteFiles},
                {QStringLiteral("extensions"), QStringLiteral("*")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("alpha.txt"), QStringLiteral("beta.PNG"),
                          QStringLiteral("gamma.log"), QStringLiteral("nested")}));
    QVERIFY(!readFirstItem(configPath).contains(QStringLiteral("filter")));
    QVERIFY(!layout.folderSettingsData(0, -1).value(QStringLiteral("recursive")).toBool());
}

void TestDesktopLayout::folderSettingsValidation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filesDir = dir.filePath(QStringLiteral("files"));
    QVERIFY(QDir().mkpath(filesDir));
    const QString filePath = dir.filePath(QStringLiteral("single.txt"));
    QVERIFY(createTestFile(filePath, 16, QDateTime(QDate(2025, 1, 1), QTime(0, 0))));
    const QString absoluteFiles = QFileInfo(filesDir).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(configPath, testTemplateDirectory());

    // 外部拖入文件夹作为编辑目标，再添加时钟用于非法目标校验
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filesDir)}, 120.0, 120.0, 1000.0, 800.0), 1);
    layout.addPlugin(QStringLiteral("clock"));
    QCOMPARE(layout.rowCount(), 2);

    const auto expectError = [&layout](int row, int childIndex, const QVariantMap &settings) {
        const QVariantMap result = layout.applyFolderSettings(row, childIndex, settings);
        QVERIFY(!result.value(QStringLiteral("ok")).toBool());
        QVERIFY(!result.value(QStringLiteral("error")).toString().isEmpty());
        QCOMPARE(layout.rowCount(), 2);
    };

    expectError(0, -1, {});
    expectError(0, -1, {{QStringLiteral("paths"), QVariantList{}}});
    expectError(0, -1, {{QStringLiteral("paths"), QVariantList{QStringLiteral("   ")}}});
    expectError(0, -1, {{QStringLiteral("path"), dir.filePath(QStringLiteral("missing"))}});
    expectError(0, -1, {{QStringLiteral("path"), filePath}});
    expectError(0, -1,
                {{QStringLiteral("paths"),
                  QVariantList{absoluteFiles, dir.filePath(QStringLiteral("missing"))}}});
    expectError(0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles, filePath}}});
    // 仅允许编辑已有文件夹：新增模式、非法行、非文件夹行或给顶层文件夹传子项索引均拒绝
    expectError(-1, -1, {{QStringLiteral("path"), absoluteFiles}});
    expectError(5, -1, {{QStringLiteral("path"), absoluteFiles}});
    expectError(1, -1, {{QStringLiteral("path"), absoluteFiles}});
    expectError(0, 0, {{QStringLiteral("path"), absoluteFiles}});
    // 校验失败不得改变已有绑定路径、目录列表与过滤
    const QVariantMap unchanged = layout.folderSettingsData(0, -1);
    QCOMPARE(unchanged.value(QStringLiteral("path")).toString(), absoluteFiles);
    QCOMPARE(unchanged.value(QStringLiteral("paths")).toList().size(), 1);
    QCOMPARE(unchanged.value(QStringLiteral("extensions")).toString(), QString());
    QVERIFY(!unchanged.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(unchanged.value(QStringLiteral("sort")).toString(), QStringLiteral("name"));
    QCOMPARE(unchanged.value(QStringLiteral("display")).toString(), QStringLiteral("grid"));
    QVERIFY(!readFirstItem(configPath).contains(QStringLiteral("filter")));

    // paths 列表支持 file:// URL 转换与去重；编辑成功不新增条目
    const QVariantMap result = layout.applyFolderSettings(
        0, -1,
        {{QStringLiteral("paths"),
          QVariantList{QUrl::fromLocalFile(filesDir).toString(), absoluteFiles, absoluteFiles}},
         {QStringLiteral("extensions"), QStringLiteral("txt")},
         {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(layout.rowCount(), 2);
    const QVariantMap saved = layout.folderSettingsData(0, -1);
    QCOMPARE(saved.value(QStringLiteral("path")).toString(), absoluteFiles);
    QCOMPARE(saved.value(QStringLiteral("paths")).toList().size(), 1);
    QCOMPARE(saved.value(QStringLiteral("paths")).toList().at(0).toString(), absoluteFiles);
    QCOMPARE(saved.value(QStringLiteral("extensions")).toString(), QStringLiteral("txt"));
    QVERIFY(saved.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(saved.value(QStringLiteral("sort")).toString(), QStringLiteral("name"));
    QCOMPARE(saved.value(QStringLiteral("display")).toString(), QStringLiteral("grid"));
}

void TestDesktopLayout::folderSettingsContainerAndPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filesDir = dir.filePath(QStringLiteral("files"));
    const QDir files(filesDir);
    QVERIFY(QDir().mkpath(filesDir));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("alpha.txt")), 1024,
                           QDateTime(QDate(2025, 1, 10), QTime(12, 0))));
    QVERIFY(createTestFile(files.filePath(QStringLiteral("beta.PNG")), 2048,
                           QDateTime(QDate(2025, 2, 15), QTime(12, 0))));
    const QString secondDir = dir.filePath(QStringLiteral("second"));
    QVERIFY(QDir().mkpath(QDir(secondDir).filePath(QStringLiteral("sub"))));
    QVERIFY(createTestFile(QDir(secondDir).filePath(QStringLiteral("gamma.txt")), 256,
                           QDateTime(QDate(2025, 2, 15), QTime(12, 0))));
    QVERIFY(createTestFile(QDir(secondDir).filePath(QStringLiteral("sub/extra.png")), 512,
                           QDateTime(QDate(2025, 2, 15), QTime(12, 0))));
    const QString absoluteFiles = QFileInfo(filesDir).absoluteFilePath();
    const QString absoluteSecond = QFileInfo(secondDir).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    // 外部拖入文件夹创建并绑定路径（落点 72,72 使 96×96 图标左上角为 24,24），再设置扩展名过滤
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filesDir)}, 72.0, 72.0, 1000.0, 800.0), 1);
    QVERIFY(layout.applyFolderSettings(
                0, -1, {{QStringLiteral("path"), absoluteFiles},
                        {QStringLiteral("extensions"), QStringLiteral("txt")}})
                .value(QStringLiteral("ok"))
                .toBool());
    layout.addPlugin(QStringLiteral("clock"));
    // 拖动 clock 与 folder 深度重叠 → 自动建容器，收纳这两个插件
    layout.moveItem(1, 40.0, 40.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 1);
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::IsContainerRole).toBool());
    QVariantList children =
        layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("folderEntries")).toList().size(), 1);

    // 修改容器内文件夹设置：多目录 + 递归 + 过滤，子项列表与持久化立即更新
    QVariantMap result = layout.applyFolderSettings(
        0, 0, {{QStringLiteral("paths"), QVariantList{absoluteFiles, absoluteSecond}},
               {QStringLiteral("extensions"), QStringLiteral("png")},
               {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    children = layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    const QVariantList childEntries =
        children.at(0).toMap().value(QStringLiteral("folderEntries")).toList();
    QCOMPARE(entryNames(childEntries),
             (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("extra.png"),
                          QStringLiteral("sub")}));
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("folderDisplay")).toString(),
             QStringLiteral("grid"));
    QCOMPARE(layout.folderSettingsData(0, 0).value(QStringLiteral("extensions")).toString(),
             QStringLiteral("png"));
    QVERIFY(layout.folderSettingsData(0, 0).value(QStringLiteral("recursive")).toBool());
    QCOMPARE(layout.folderSettingsData(0, 0).value(QStringLiteral("sort")).toString(),
             QStringLiteral("name"));
    QCOMPARE(layout.folderSettingsData(0, 0).value(QStringLiteral("display")).toString(),
             QStringLiteral("grid"));
    QCOMPARE(layout.folderSettingsData(0, 0).value(QStringLiteral("paths")).toList().size(), 2);
    const QJsonObject persistedFolder =
        readFirstItem(configPath).value(QStringLiteral("children")).toArray().at(0).toObject();
    QCOMPARE(persistedFolder.value(QStringLiteral("path")).toString(), absoluteFiles);
    QCOMPARE(persistedFolder.value(QStringLiteral("paths")).toArray().size(), 2);
    QCOMPARE(persistedFolder.value(QStringLiteral("paths")).toArray().at(0).toString(),
             absoluteFiles);
    QCOMPARE(persistedFolder.value(QStringLiteral("paths")).toArray().at(1).toString(),
             absoluteSecond);
    QCOMPARE(persistedFolder.value(QStringLiteral("filter"))
                 .toObject()
                 .value(QStringLiteral("extensions"))
                 .toArray()
                 .at(0)
                 .toString(),
             QStringLiteral("png"));
    QVERIFY(persistedFolder.value(QStringLiteral("filter"))
                .toObject()
                .value(QStringLiteral("recursive"))
                .toBool());
    QVERIFY(!persistedFolder.value(QStringLiteral("filter"))
                 .toObject()
                 .contains(QStringLiteral("sort")));
    QVERIFY(!persistedFolder.value(QStringLiteral("filter"))
                 .toObject()
                 .contains(QStringLiteral("display")));

    {
        DesktopLayout reloaded(configPath, testTemplateDirectory());
        QCOMPARE(reloaded.rowCount(), 1);
        const QVariantMap settings = reloaded.folderSettingsData(0, 0);
        QCOMPARE(settings.value(QStringLiteral("path")).toString(), absoluteFiles);
        QCOMPARE(settings.value(QStringLiteral("paths")).toList().size(), 2);
        QCOMPARE(settings.value(QStringLiteral("paths")).toList().at(1).toString(),
                 absoluteSecond);
        QCOMPARE(settings.value(QStringLiteral("extensions")).toString(), QStringLiteral("png"));
        QVERIFY(settings.value(QStringLiteral("recursive")).toBool());
        QCOMPARE(settings.value(QStringLiteral("sort")).toString(), QStringLiteral("name"));
        QCOMPARE(settings.value(QStringLiteral("display")).toString(), QStringLiteral("grid"));

        // 把文件夹子项拖出容器：容器只剩 clock 析构为顶层，文件夹恢复顶层且保留目录列表与过滤
        reloaded.finishChildDrag(0, 0, 700.0, 500.0, 1000.0, 800.0);
        QCOMPARE(reloaded.rowCount(), 2);
        int folderRow = -1;
        for (int i = 0; i < reloaded.rowCount(); ++i) {
            if (reloaded.data(reloaded.index(i, 0), DesktopLayout::PluginIdRole).toString()
                == QStringLiteral("folder")) {
                folderRow = i;
            }
        }
        QVERIFY(folderRow >= 0);
        const QVariantMap detached = reloaded.folderSettingsData(folderRow, -1);
        QCOMPARE(detached.value(QStringLiteral("extensions")).toString(), QStringLiteral("png"));
        QVERIFY(detached.value(QStringLiteral("recursive")).toBool());
        QCOMPARE(detached.value(QStringLiteral("paths")).toList().size(), 2);
        const QVariantList detachedEntries =
            reloaded.data(reloaded.index(folderRow, 0), DesktopLayout::FolderEntriesRole).toList();
        QCOMPARE(entryNames(detachedEntries),
                 (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("extra.png"),
                              QStringLiteral("sub")}));
    }

    DesktopLayout again(configPath, testTemplateDirectory());
    QCOMPARE(again.rowCount(), 2);
    int folderRow = -1;
    for (int i = 0; i < again.rowCount(); ++i) {
        if (again.data(again.index(i, 0), DesktopLayout::PluginIdRole).toString()
            == QStringLiteral("folder")) {
            folderRow = i;
        }
    }
    QVERIFY(folderRow >= 0);
    const QVariantMap reloadedSettings = again.folderSettingsData(folderRow, -1);
    QCOMPARE(reloadedSettings.value(QStringLiteral("extensions")).toString(),
             QStringLiteral("png"));
    QVERIFY(reloadedSettings.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(reloadedSettings.value(QStringLiteral("paths")).toList().size(), 2);
    const QVariantList reloadedEntries =
        again.data(again.index(folderRow, 0), DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entryNames(reloadedEntries),
             (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("extra.png"),
                          QStringLiteral("sub")}));
}

void TestDesktopLayout::folderMultiPathMergingDedupeAndLimit()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime modified(QDate(2025, 4, 1), QTime(12, 0));

    const QString rootADir = dir.filePath(QStringLiteral("rootA"));
    const QDir rootA(rootADir);
    QVERIFY(QDir().mkpath(rootA.filePath(QStringLiteral("sub/deep"))));
    QVERIFY(createTestFile(rootA.filePath(QStringLiteral("a.txt")), 16, modified));
    QVERIFY(createTestFile(rootA.filePath(QStringLiteral("sub/note.txt")), 16, modified));
    QVERIFY(createTestFile(rootA.filePath(QStringLiteral("sub/skip.log")), 16, modified));
    QVERIFY(createTestFile(rootA.filePath(QStringLiteral("sub/deep/deep.txt")), 16, modified));
    QVERIFY(createTestFile(rootA.filePath(QStringLiteral("z.txt")), 16, modified));

    const QString rootBDir = dir.filePath(QStringLiteral("rootB"));
    const QDir rootB(rootBDir);
    QVERIFY(QDir().mkpath(rootBDir));
    QVERIFY(createTestFile(rootB.filePath(QStringLiteral("b.png")), 16, modified));
    QVERIFY(createTestFile(rootB.filePath(QStringLiteral("c.txt")), 16, modified));

    const QString absoluteA = QFileInfo(rootADir).absoluteFilePath();
    const QString absoluteB = QFileInfo(rootBDir).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(rootADir)}, 72.0, 72.0, 1000.0, 800.0), 1);

    // 多目录合并去重后按默认排序（文件名忽略大小写升序）全局排列：子文件夹条目始终显示，非递归不展示子目录内容
    QVariantMap result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteA, absoluteB}},
                {QStringLiteral("extensions"), QStringLiteral("txt")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QVariantMap settings = layout.folderSettingsData(0, -1);
    QCOMPARE(settings.value(QStringLiteral("path")).toString(), absoluteA);
    QCOMPARE(settings.value(QStringLiteral("paths")).toList().size(), 2);
    QCOMPARE(settings.value(QStringLiteral("paths")).toList().at(1).toString(), absoluteB);
    QVERIFY(!settings.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("c.txt"), QStringLiteral("sub"),
                          QStringLiteral("z.txt")}));
    QJsonObject persisted = readFirstItem(configPath);
    QCOMPARE(persisted.value(QStringLiteral("path")).toString(), absoluteA);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().size(), 2);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().at(0).toString(), absoluteA);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().at(1).toString(), absoluteB);
    QCOMPARE(persisted.value(QStringLiteral("filter"))
                 .toObject()
                 .value(QStringLiteral("extensions"))
                 .toArray()
                 .size(),
             1);
    QVERIFY(!persisted.value(QStringLiteral("filter"))
                 .toObject()
                 .contains(QStringLiteral("recursive")));

    // 勾选递归：遍历各目录子目录后仍按文件名升序全局排序
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteA, absoluteB}},
                {QStringLiteral("extensions"), QStringLiteral("txt")},
                {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("deep"), QStringLiteral("deep.txt"),
                          QStringLiteral("note.txt"), QStringLiteral("sub"), QStringLiteral("z.txt")}));
    persisted = readFirstItem(configPath);
    QVERIFY(persisted.value(QStringLiteral("filter"))
                .toObject()
                .value(QStringLiteral("recursive"))
                .toBool());

    // 目录互为父子（rootA 与 rootA/sub）时按规范路径防重复遍历，条目不重复
    result = layout.applyFolderSettings(
        0, -1,
        {{QStringLiteral("paths"), QVariantList{absoluteA, QFileInfo(rootA.filePath(
                                                           QStringLiteral("sub"))).absoluteFilePath()}},
         {QStringLiteral("extensions"), QStringLiteral("txt")},
         {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("deep"),
                          QStringLiteral("deep.txt"), QStringLiteral("note.txt"),
                          QStringLiteral("sub"), QStringLiteral("z.txt")}));

    // 调整目录顺序切换主目录：名称与图标随主目录更新，条目仍全局按文件名排序
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteB, absoluteA}},
                {QStringLiteral("extensions"), QStringLiteral("png, txt")},
                {QStringLiteral("recursive"), false}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("rootB"));
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.png"),
                          QStringLiteral("c.txt"), QStringLiteral("sub"),
                          QStringLiteral("z.txt")}));
    persisted = readFirstItem(configPath);
    QCOMPARE(persisted.value(QStringLiteral("path")).toString(), absoluteB);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().size(), 2);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().at(0).toString(), absoluteB);
    QCOMPARE(persisted.value(QStringLiteral("paths")).toArray().at(1).toString(), absoluteA);

    // 条目总量上限 100：每个目录内按名称忽略大小写排序，超出部分截断
    const QString manyDir = dir.filePath(QStringLiteral("many"));
    QVERIFY(QDir().mkpath(manyDir));
    for (int i = 0; i < 105; ++i) {
        QVERIFY(createTestFile(QDir(manyDir).filePath(
                                   QStringLiteral("f%1.txt").arg(i, 3, 10, QLatin1Char('0'))),
                               16, modified));
    }
    const QString absoluteMany = QFileInfo(manyDir).absoluteFilePath();
    result = layout.applyFolderSettings(0, -1, {{QStringLiteral("paths"),
                                                 QVariantList{absoluteMany}},
                                                {QStringLiteral("extensions"), QString()}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    const QVariantList limited =
        layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(limited.size(), 100);
    QCOMPARE(limited.first().toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("f000.txt"));
    QCOMPARE(limited.last().toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("f099.txt"));
    // 单目录时仅写 path，不写 paths 数组
    persisted = readFirstItem(configPath);
    QCOMPARE(persisted.value(QStringLiteral("path")).toString(), absoluteMany);
    QVERIFY(!persisted.contains(QStringLiteral("paths")));

    // 旧版配置仅含单 path 与旧 filter 字段：加载后 paths 回退单元素、recursive 默认关闭
    const QString legacyPath = dir.filePath(QStringLiteral("legacy.json"));
    QJsonObject legacyFilter;
    QJsonArray legacyExtensions;
    legacyExtensions.append(QStringLiteral("txt"));
    legacyFilter.insert(QStringLiteral("extensions"), legacyExtensions);
    QJsonObject legacyItem;
    legacyItem.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    legacyItem.insert(QStringLiteral("x"), 24.0);
    legacyItem.insert(QStringLiteral("y"), 24.0);
    legacyItem.insert(QStringLiteral("width"), 96.0);
    legacyItem.insert(QStringLiteral("height"), 96.0);
    legacyItem.insert(QStringLiteral("path"), absoluteA);
    legacyItem.insert(QStringLiteral("filter"), legacyFilter);
    QJsonArray legacyItems;
    legacyItems.append(legacyItem);
    QJsonObject legacyRoot;
    legacyRoot.insert(QStringLiteral("version"), 1);
    legacyRoot.insert(QStringLiteral("items"), legacyItems);
    QVERIFY(writeDesktopJson(legacyPath, QJsonDocument(legacyRoot).toJson()));
    DesktopLayout legacyLayout(legacyPath, testTemplateDirectory());
    QCOMPARE(legacyLayout.rowCount(), 1);
    const QVariantMap legacySettings = legacyLayout.folderSettingsData(0, -1);
    QCOMPARE(legacySettings.value(QStringLiteral("path")).toString(), absoluteA);
    QCOMPARE(legacySettings.value(QStringLiteral("paths")).toList().size(), 1);
    QCOMPARE(legacySettings.value(QStringLiteral("paths")).toList().at(0).toString(), absoluteA);
    QCOMPARE(legacySettings.value(QStringLiteral("extensions")).toString(),
             QStringLiteral("txt"));
    QVERIFY(!legacySettings.value(QStringLiteral("recursive")).toBool());
    QCOMPARE(legacySettings.value(QStringLiteral("sort")).toString(), QStringLiteral("name"));
    QCOMPARE(legacySettings.value(QStringLiteral("display")).toString(), QStringLiteral("grid"));
    QCOMPARE(entryNames(
                 legacyLayout.data(legacyLayout.index(0, 0), DesktopLayout::FolderEntriesRole)
                     .toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("sub"),
                          QStringLiteral("z.txt")}));
}

void TestDesktopLayout::folderSortAndDisplaySettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filesDir = dir.filePath(QStringLiteral("sortfiles"));
    QVERIFY(QDir().mkpath(filesDir));
    QVERIFY(createTestFile(QDir(filesDir).filePath(QStringLiteral("b.txt")), 16,
                           QDateTime(QDate(2025, 1, 1), QTime(12, 0))));
    QVERIFY(createTestFile(QDir(filesDir).filePath(QStringLiteral("a.txt")), 16,
                           QDateTime(QDate(2025, 3, 1), QTime(12, 0))));
    QVERIFY(createTestFile(QDir(filesDir).filePath(QStringLiteral("c.txt")), 16,
                           QDateTime(QDate(2025, 3, 1), QTime(12, 0))));
    QVERIFY(createTestFile(QDir(filesDir).filePath(QStringLiteral("d.txt")), 16,
                           QDateTime(QDate(2025, 2, 1), QTime(12, 0))));
    const QString absoluteFiles = QFileInfo(filesDir).absoluteFilePath();
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(filesDir)}, 72.0, 72.0, 1000.0, 800.0), 1);
    const QModelIndex folderIndex = layout.index(0, 0);
    QHash<int, QByteArray> roles = layout.roleNames();
    QCOMPARE(roles.value(DesktopLayout::FolderDisplayRole), QByteArrayLiteral("folderDisplay"));
    QCOMPARE(layout.data(folderIndex, DesktopLayout::FolderDisplayRole).toString(),
             QStringLiteral("grid"));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("sort")).toString(),
             QStringLiteral("name"));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("display")).toString(),
             QStringLiteral("grid"));
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("d.txt")}));

    // 先写入扩展名过滤并读取条目使缓存生效，再外部新增文件；仅切换显示方式必须复用缓存不重读目录
    QVariantMap result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles}},
                {QStringLiteral("extensions"), QStringLiteral("txt")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("d.txt")}));
    QVERIFY(createTestFile(QDir(filesDir).filePath(QStringLiteral("e.txt")), 16,
                           QDateTime(QDate(2025, 4, 1), QTime(12, 0))));
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles}},
                {QStringLiteral("extensions"), QStringLiteral("txt")},
                {QStringLiteral("sort"), QStringLiteral("name")},
                {QStringLiteral("display"), QStringLiteral("list")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(layout.data(folderIndex, DesktopLayout::FolderDisplayRole).toString(),
             QStringLiteral("list"));
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("d.txt")}));
    bool displayRoleNotified = false;
    for (const QList<QVariant> &args : dataSpy) {
        if (dataChangedRolesContain(args, DesktopLayout::FolderDisplayRole))
            displayRoleNotified = true;
    }
    QVERIFY(displayRoleNotified);
    QJsonObject filterObject = readFirstItem(configPath).value(QStringLiteral("filter")).toObject();
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().size(), 1);
    QCOMPARE(filterObject.value(QStringLiteral("extensions")).toArray().at(0).toString(),
             QStringLiteral("txt"));
    QVERIFY(!filterObject.contains(QStringLiteral("sort")));
    QVERIFY(!filterObject.contains(QStringLiteral("recursive")));
    QCOMPARE(filterObject.value(QStringLiteral("display")).toString(), QStringLiteral("list"));

    // 切换为按修改日期降序：清理缓存重新读取，新增文件参与排序；同修改时间按文件名升序
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles}},
                {QStringLiteral("extensions"), QStringLiteral("txt")},
                {QStringLiteral("sort"), QStringLiteral("modified")},
                {QStringLiteral("display"), QStringLiteral("list")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("e.txt"), QStringLiteral("a.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("d.txt"), QStringLiteral("b.txt")}));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("sort")).toString(),
             QStringLiteral("modified"));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("display")).toString(),
             QStringLiteral("list"));
    filterObject = readFirstItem(configPath).value(QStringLiteral("filter")).toObject();
    QCOMPARE(filterObject.value(QStringLiteral("sort")).toString(), QStringLiteral("modified"));
    QCOMPARE(filterObject.value(QStringLiteral("display")).toString(), QStringLiteral("list"));

    // 非法 sort/display 回退默认并按默认过滤省略整个 filter 对象
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles}},
                {QStringLiteral("extensions"), QStringLiteral("*")},
                {QStringLiteral("sort"), QStringLiteral("newest")},
                {QStringLiteral("display"), QStringLiteral("cards")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("sort")).toString(),
             QStringLiteral("name"));
    QCOMPARE(layout.folderSettingsData(0, -1).value(QStringLiteral("display")).toString(),
             QStringLiteral("grid"));
    QCOMPARE(layout.data(folderIndex, DesktopLayout::FolderDisplayRole).toString(),
             QStringLiteral("grid"));
    QVERIFY(!readFirstItem(configPath).contains(QStringLiteral("filter")));
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.txt"), QStringLiteral("c.txt"),
                          QStringLiteral("d.txt"), QStringLiteral("e.txt")}));

    // 重启后恢复排序与显示方式
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteFiles}},
                {QStringLiteral("extensions"), QStringLiteral("txt")},
                {QStringLiteral("sort"), QStringLiteral("modified")},
                {QStringLiteral("display"), QStringLiteral("list")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    {
        DesktopLayout reloaded(configPath, testTemplateDirectory());
        QCOMPARE(reloaded.rowCount(), 1);
        const QVariantMap settings = reloaded.folderSettingsData(0, -1);
        QCOMPARE(settings.value(QStringLiteral("extensions")).toString(), QStringLiteral("txt"));
        QCOMPARE(settings.value(QStringLiteral("sort")).toString(), QStringLiteral("modified"));
        QCOMPARE(settings.value(QStringLiteral("display")).toString(), QStringLiteral("list"));
        const QModelIndex reloadedIndex = reloaded.index(0, 0);
        QCOMPARE(reloaded.data(reloadedIndex, DesktopLayout::FolderDisplayRole).toString(),
                 QStringLiteral("list"));
        QCOMPARE(entryNames(reloaded.data(reloadedIndex, DesktopLayout::FolderEntriesRole).toList()),
                 (QStringList{QStringLiteral("e.txt"), QStringLiteral("a.txt"),
                              QStringLiteral("c.txt"), QStringLiteral("d.txt"),
                              QStringLiteral("b.txt")}));
    }

    // 容器子项文件夹：folderDisplay 透传、排序/显示修改即时刷新子项数据并持久化
    const QString childDir = dir.filePath(QStringLiteral("container-files"));
    QVERIFY(QDir().mkpath(childDir));
    QVERIFY(createTestFile(QDir(childDir).filePath(QStringLiteral("a.txt")), 16,
                           QDateTime(QDate(2025, 1, 1), QTime(12, 0))));
    QVERIFY(createTestFile(QDir(childDir).filePath(QStringLiteral("z.txt")), 16,
                           QDateTime(QDate(2025, 3, 1), QTime(12, 0))));
    const QString childAbsolute = QFileInfo(childDir).absoluteFilePath();
    const QString containerConfig = dir.filePath(QStringLiteral("container.json"));
    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 180.0);
    folderChild.insert(QStringLiteral("height"), 160.0);
    folderChild.insert(QStringLiteral("path"), childAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray childrenArray;
    childrenArray.append(folderChild);
    childrenArray.append(weatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), childrenArray);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(containerConfig, QJsonDocument(root).toJson()));

    DesktopLayout containerLayout(containerConfig, testTemplateDirectory());
    QCOMPARE(containerLayout.rowCount(), 1);
    QVariantList children = containerLayout.data(containerLayout.index(0, 0),
                                                 DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("folderDisplay")).toString(),
             QStringLiteral("grid"));
    QCOMPARE(entryNames(children.at(0).toMap().value(QStringLiteral("folderEntries")).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("z.txt")}));
    result = containerLayout.applyFolderSettings(
        0, 0, {{QStringLiteral("paths"), QVariantList{childAbsolute}},
               {QStringLiteral("extensions"), QStringLiteral("txt")},
               {QStringLiteral("sort"), QStringLiteral("modified")},
               {QStringLiteral("display"), QStringLiteral("list")}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    children = containerLayout.data(containerLayout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("folderDisplay")).toString(),
             QStringLiteral("list"));
    QCOMPARE(entryNames(children.at(0).toMap().value(QStringLiteral("folderEntries")).toList()),
             (QStringList{QStringLiteral("z.txt"), QStringLiteral("a.txt")}));
    QJsonObject persistedChild =
        readFirstChild(containerConfig).value(QStringLiteral("filter")).toObject();
    QCOMPARE(persistedChild.value(QStringLiteral("sort")).toString(), QStringLiteral("modified"));
    QCOMPARE(persistedChild.value(QStringLiteral("display")).toString(), QStringLiteral("list"));

    DesktopLayout reloadedContainer(containerConfig, testTemplateDirectory());
    children = reloadedContainer.data(reloadedContainer.index(0, 0),
                                      DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("folderDisplay")).toString(),
             QStringLiteral("list"));
    QCOMPARE(entryNames(children.at(0).toMap().value(QStringLiteral("folderEntries")).toList()),
             (QStringList{QStringLiteral("z.txt"), QStringLiteral("a.txt")}));
    // 容器子项拖出为顶层后排序与显示方式仍保留
    reloadedContainer.finishChildDrag(0, 0, 700.0, 500.0, 1000.0, 800.0);
    int folderRow = -1;
    for (int i = 0; i < reloadedContainer.rowCount(); ++i) {
        if (reloadedContainer.data(reloadedContainer.index(i, 0), DesktopLayout::PluginIdRole)
                .toString()
            == QStringLiteral("folder")) {
            folderRow = i;
        }
    }
    QVERIFY(folderRow >= 0);
    const QVariantMap detachedSettings = reloadedContainer.folderSettingsData(folderRow, -1);
    QCOMPARE(detachedSettings.value(QStringLiteral("sort")).toString(),
             QStringLiteral("modified"));
    QCOMPARE(detachedSettings.value(QStringLiteral("display")).toString(), QStringLiteral("list"));
    QCOMPARE(reloadedContainer.data(reloadedContainer.index(folderRow, 0),
                                    DesktopLayout::FolderDisplayRole).toString(),
             QStringLiteral("list"));
}

void TestDesktopLayout::instancesUniqueAndCleanedOnRemove()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    const QString pluginRoot = dir.filePath(QStringLiteral("plugins"));
    QString firstId;
    QString secondId;
    {
        DesktopLayout layout(path, testTemplateDirectory());
        layout.addPlugin(QStringLiteral("weather"));
        layout.addPlugin(QStringLiteral("weather"));
        QCOMPARE(layout.rowCount(), 2);

        // 同一模板可添加多次：各自生成唯一 instanceId 与独立实例目录
        firstId = layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString();
        secondId = layout.data(layout.index(1, 0), DesktopLayout::InstanceIdRole).toString();
        QVERIFY(firstId.startsWith(QStringLiteral("weather-")));
        QVERIFY(secondId.startsWith(QStringLiteral("weather-")));
        QVERIFY(firstId != secondId);
        QStringList expectedIds{firstId, secondId};
        expectedIds.sort();
        QCOMPARE(instanceDirectories(pluginRoot), expectedIds);
        QVERIFY(QFileInfo::exists(
            QDir(pluginRoot).filePath(firstId + QStringLiteral("/WeatherWidget.qml"))));
        QVERIFY(QFileInfo::exists(
            QDir(pluginRoot).filePath(secondId + QStringLiteral("/WeatherWidget.qml"))));
        const QUrl firstSource =
            layout.data(layout.index(0, 0), DesktopLayout::WidgetSourceRole).toUrl();
        const QUrl secondSource =
            layout.data(layout.index(1, 0), DesktopLayout::WidgetSourceRole).toUrl();
        QVERIFY(firstSource.isLocalFile());
        QVERIFY(secondSource.isLocalFile());
        QVERIFY(firstSource != secondSource);

        const QJsonArray items = readRootObject(path).value(QStringLiteral("items")).toArray();
        QCOMPARE(items.at(0).toObject().value(QStringLiteral("instanceId")).toString(), firstId);
        QCOMPARE(items.at(1).toObject().value(QStringLiteral("instanceId")).toString(), secondId);
    }

    // 重载读取已持久化的实例，不再重复复制模板
    DesktopLayout reloaded(path, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
             firstId);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::InstanceIdRole).toString(),
             secondId);
    QStringList expectedIds{firstId, secondId};
    expectedIds.sort();
    QCOMPARE(instanceDirectories(pluginRoot), expectedIds);

    // 删除顶层插件只清理它自己的实例目录，其余实例保持不变
    reloaded.removeItem(0);
    QCOMPARE(reloaded.rowCount(), 1);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
             secondId);
    QCOMPARE(instanceDirectories(pluginRoot), QStringList({secondId}));
    const QJsonArray remaining = readRootObject(path).value(QStringLiteral("items")).toArray();
    QCOMPARE(remaining.size(), 1);
    QCOMPARE(remaining.at(0).toObject().value(QStringLiteral("instanceId")).toString(),
             secondId);

    reloaded.removeItem(0);
    QCOMPARE(reloaded.rowCount(), 0);
    QVERIFY(instanceDirectories(pluginRoot).isEmpty());
}

void TestDesktopLayout::legacyMigrationBackfillsInstanceIds()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    const QString pluginRoot = dir.filePath(QStringLiteral("plugins"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":1,"items":[
            {"pluginId":"weather","x":24,"y":24},
            {"pluginId":"container","x":300,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"clock"}
            ]}
        ]})"));

    // 旧版数据缺 instanceId：加载时模板插件自动复制模板生成实例并回写 version=2；
    // 文件为内置插件，不生成实例目录也不持久化 instanceId
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.activePluginIds(),
             QStringList({QStringLiteral("clock"), QStringLiteral("container"),
                          QStringLiteral("file"), QStringLiteral("weather")}));
    const QString weatherId =
        layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString();
    const QString containerId =
        layout.data(layout.index(1, 0), DesktopLayout::InstanceIdRole).toString();
    QVERIFY(weatherId.startsWith(QStringLiteral("weather-")));
    QVERIFY(containerId.startsWith(QStringLiteral("container-")));
    const QVariantList children =
        layout.data(layout.index(1, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    const QString fileChildId = children.at(0).toMap().value(QStringLiteral("instanceId")).toString();
    const QString clockChildId = children.at(1).toMap().value(QStringLiteral("instanceId")).toString();
    QVERIFY(fileChildId.isEmpty());
    QVERIFY(clockChildId.startsWith(QStringLiteral("clock-")));
    QCOMPARE(instanceDirectories(pluginRoot).size(), 3);
    QVERIFY(instanceDirectories(pluginRoot).contains(weatherId));
    QVERIFY(instanceDirectories(pluginRoot).contains(containerId));
    QVERIFY(instanceDirectories(pluginRoot).contains(clockChildId));

    const QJsonObject persistedRoot = readRootObject(path);
    QCOMPARE(persistedRoot.value(QStringLiteral("version")).toInt(), 2);
    const QJsonArray persistedItems = persistedRoot.value(QStringLiteral("items")).toArray();
    QCOMPARE(persistedItems.size(), 2);
    QCOMPARE(persistedItems.at(0).toObject().value(QStringLiteral("instanceId")).toString(),
             weatherId);
    const QJsonObject persistedContainer = persistedItems.at(1).toObject();
    QCOMPARE(persistedContainer.value(QStringLiteral("instanceId")).toString(), containerId);
    const QJsonArray persistedChildren =
        persistedContainer.value(QStringLiteral("children")).toArray();
    QVERIFY(!persistedChildren.at(0).toObject().contains(QStringLiteral("instanceId")));
    QCOMPARE(persistedChildren.at(1).toObject().value(QStringLiteral("instanceId")).toString(),
             clockChildId);

    // 重载保持原实例 id 与目录引用，不产生新副本
    DesktopLayout reloaded(path, testTemplateDirectory());
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
             weatherId);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::InstanceIdRole).toString(),
             containerId);
    QCOMPARE(instanceDirectories(pluginRoot).size(), 3);

    // 容器删到只剩一个子项：容器实例与已删除子项实例清理，剩余内置文件恢复为顶层且无实例
    reloaded.removeChild(1, 1);
    QCOMPARE(reloaded.rowCount(), 2);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QVERIFY(reloaded.data(reloaded.index(1, 0), DesktopLayout::InstanceIdRole).toString().isEmpty());
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PosXRole).toReal(), 300.0);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(instanceDirectories(pluginRoot), QStringList({weatherId}));

    // 删除全部顶层项后实例目录清空
    reloaded.removeItem(0);
    reloaded.removeItem(0);
    QCOMPARE(reloaded.rowCount(), 0);
    QVERIFY(instanceDirectories(pluginRoot).isEmpty());
}

void TestDesktopLayout::invalidInstanceEntriesSkippedWithoutOrphans()
{
    QTemporaryDir dir;
    const QString seedPath = dir.filePath(QStringLiteral("seed.json"));
    const QString pluginRoot = dir.filePath(QStringLiteral("plugins"));
    QString validWeatherId;
    QString validClockId;
    {
        DesktopLayout seed(seedPath, testTemplateDirectory());
        seed.addPlugin(QStringLiteral("weather"));
        seed.addPlugin(QStringLiteral("clock"));
        validWeatherId = seed.data(seed.index(0, 0), DesktopLayout::InstanceIdRole).toString();
        validClockId = seed.data(seed.index(1, 0), DesktopLayout::InstanceIdRole).toString();
    }
    QCOMPARE(instanceDirectories(pluginRoot), QStringList({validClockId, validWeatherId}));

    // 实例不存在、实例目录后缀非法、插件 id 与实例清单不匹配均跳过，仅保留合法条目
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        QStringLiteral(
            R"({"version":2,"items":[
                {"pluginId":"weather","instanceId":"weather-00000000","x":24,"y":24},
                {"pluginId":"file","instanceId":"file-bad", "x":60,"y":60},
                {"pluginId":"clock","instanceId":"%1","x":80,"y":80},
                {"pluginId":"weather","instanceId":"%2","x":200,"y":200}
            ]})")
            .arg(validWeatherId, validWeatherId)
            .toUtf8()));
    DesktopLayout layout(path, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
             validWeatherId);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), 200.0);
    QCOMPARE(instanceDirectories(pluginRoot), QStringList({validClockId, validWeatherId}));

    // 容器自身实例无效时回滚为旧子项新安装的实例，不遗留孤儿目录
    const QString containerPath = dir.filePath(QStringLiteral("bad-container.json"));
    QVERIFY(writeDesktopJson(
        containerPath,
        R"({"version":2,"items":[
            {"pluginId":"container","instanceId":"container-deadbeef","x":10,"y":10,"children":[
                {"pluginId":"file"},{"pluginId":"clock"}
            ]}
        ]})"));
    DesktopLayout broken(containerPath, testTemplateDirectory());
    QCOMPARE(broken.rowCount(), 0);
    QVERIFY(broken.activePluginIds().isEmpty());
    QCOMPARE(instanceDirectories(pluginRoot), QStringList({validClockId, validWeatherId}));
}

void TestDesktopLayout::instanceManifestOverridesTemplate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString templates = dir.filePath(QStringLiteral("templates"));
    const QString templateDir = QDir(templates).filePath(QStringLiteral("weather"));
    QVERIFY(QDir().mkpath(templateDir));
    QVERIFY(QFile::copy(
        QDir(testTemplateDirectory()).filePath(QStringLiteral("weather/WeatherWidget.qml")),
        QDir(templateDir).filePath(QStringLiteral("WeatherWidget.qml"))));
    QVERIFY(QFile::copy(
        QDir(testTemplateDirectory()).filePath(QStringLiteral("weather/plugin.json")),
        QDir(templateDir).filePath(QStringLiteral("plugin.json"))));

    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    const QString pluginRoot = dir.filePath(QStringLiteral("plugins"));
    QString instanceId;
    {
        DesktopLayout layout(path, templates);
        layout.addPlugin(QStringLiteral("weather"));
        QCOMPARE(layout.rowCount(), 1);
        instanceId = layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString();
        QVERIFY(!instanceId.isEmpty());
        QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::TitleBarVisibleRole).toBool());
        QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::BackgroundVisibleRole).toBool());
    }

    // 实例清单独立于只读模板：调整实例能力后重载立即生效，模板保持原样
    const QString instanceDir = QDir(pluginRoot).filePath(instanceId);
    QVERIFY(QFileInfo::exists(QDir(instanceDir).filePath(QStringLiteral("WeatherWidget.qml"))));
    QVERIFY(writeDesktopJson(
        QDir(instanceDir).filePath(QStringLiteral("plugin.json")),
        R"({"id":"weather","name":"Weather","description":"Placeholder for a weather widget.",
            "translationContext":"WeatherPlugin","script":"WeatherWidget.qml",
            "width":220,"height":144,"resizable":true,"minWidth":180,"minHeight":120,
            "titleBarVisible":"never","backgroundVisible":false,"usesFileIcon":false})"));

    DesktopLayout reloaded(path, templates);
    QCOMPARE(reloaded.rowCount(), 1);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
             instanceId);
    QVERIFY(!reloaded.data(reloaded.index(0, 0), DesktopLayout::TitleBarVisibleRole).toBool());
    QVERIFY(!reloaded.data(reloaded.index(0, 0), DesktopLayout::BackgroundVisibleRole).toBool());
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 220.0);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 144.0);

    QJsonObject templateManifest;
    {
        QFile file(QDir(templateDir).filePath(QStringLiteral("plugin.json")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        templateManifest = QJsonDocument::fromJson(file.readAll()).object();
    }
    QCOMPARE(templateManifest.value(QStringLiteral("titleBarVisible")).toString(),
             QStringLiteral("always"));
    QVERIFY(templateManifest.value(QStringLiteral("backgroundVisible")).toBool());
}

void TestDesktopLayout::desktopPagesSwitchAndPersist()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testTemplateDirectory());
    // 空桌面：0 个有插件页 + 末尾空页 = 1 页
    QCOMPARE(layout.currentPage(), 0);
    QCOMPARE(layout.pageCount(), 1);
    QCOMPARE(layout.rowCount(), 0);

    QSignalSpy countSpy(&layout, &DesktopLayout::pageCountChanged);
    QSignalSpy pageSpy(&layout, &DesktopLayout::currentPageChanged);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);

    // 第 0 页添加内置文件：末尾空页保留，页数 1 → 2
    layout.addPlugin("file");
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.currentPage(), 0);
    QCOMPARE(layout.pageCount(), 2);
    QCOMPARE(countSpy.count(), 1);
    QCOMPARE(pageSpy.count(), 0);
    QCOMPARE(resetSpy.count(), 0);

    // 切到末尾空页：重置模型为空并发出 currentPageChanged/modelReset；同页重复无信号
    countSpy.clear();
    pageSpy.clear();
    resetSpy.clear();
    layout.setCurrentPage(1);
    QCOMPARE(layout.currentPage(), 1);
    QCOMPARE(layout.rowCount(), 0);
    QCOMPARE(layout.pageCount(), 2);
    QCOMPARE(pageSpy.count(), 1);
    QCOMPARE(resetSpy.count(), 1);
    QCOMPARE(countSpy.count(), 0);
    layout.setCurrentPage(1);
    QCOMPARE(pageSpy.count(), 1);
    QCOMPARE(resetSpy.count(), 1);

    // 在末尾空页添加模板时钟：该页变为有插件页并自动追加新的末尾空页，页数 2 → 3
    layout.addPlugin("clock");
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.currentPage(), 1);
    QCOMPARE(layout.pageCount(), 3);
    QCOMPARE(countSpy.count(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("clock"));
    const QString clockInstanceId =
        layout.data(layout.index(0, 0), DesktopLayout::InstanceIdRole).toString();
    QVERIFY(!clockInstanceId.isEmpty());
    QCOMPARE(layout.activePluginIds(),
             QStringList({QStringLiteral("clock"), QStringLiteral("file")}));

    // 写盘：根含派生 pageCount/currentPage；第 0 页省略 page，第 1 页条目写 page=1
    QJsonObject root = readRootObject(path);
    QVERIFY(root.contains(QStringLiteral("pageCount")));
    QVERIFY(root.contains(QStringLiteral("currentPage")));
    QCOMPARE(root.value(QStringLiteral("pageCount")).toInt(), 3);
    QCOMPARE(root.value(QStringLiteral("currentPage")).toInt(), 1);
    QJsonArray items = root.value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    int pageZeroCount = 0;
    int pageOneCount = 0;
    for (const QJsonValue &value : items) {
        const QJsonObject object = value.toObject();
        if (object.value(QStringLiteral("pluginId")).toString() == QStringLiteral("clock")) {
            QVERIFY(object.contains(QStringLiteral("page")));
            QCOMPARE(object.value(QStringLiteral("page")).toInt(), 1);
            ++pageOneCount;
        } else {
            QVERIFY(!object.contains(QStringLiteral("page")));
            ++pageZeroCount;
        }
    }
    QCOMPARE(pageZeroCount, 1);
    QCOMPARE(pageOneCount, 1);

    // 双向循环切页：第 1 页下一页 → 末尾空页；末尾空页下一页 → 回首页；首页上一页 → 回末页
    pageSpy.clear();
    resetSpy.clear();
    layout.setCurrentPage(2);
    QCOMPARE(layout.currentPage(), 2);
    QCOMPARE(layout.rowCount(), 0);
    QCOMPARE(pageSpy.count(), 1);
    QCOMPARE(resetSpy.count(), 1);
    layout.setCurrentPage(3); // 越界取模 → 0
    QCOMPARE(layout.currentPage(), 0);
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(pageSpy.count(), 2);
    QCOMPARE(resetSpy.count(), 2);
    layout.setCurrentPage(-1); // 负值取模 → 末页 2
    QCOMPARE(layout.currentPage(), 2);
    QCOMPARE(layout.rowCount(), 0);
    QCOMPARE(pageSpy.count(), 3);
    QCOMPARE(resetSpy.count(), 3);
    layout.setCurrentPage(2); // 同页无动作
    QCOMPARE(pageSpy.count(), 3);
    QCOMPARE(resetSpy.count(), 3);

    // 重新加载恢复页数、当前页与各页条目/实例
    layout.setCurrentPage(1);
    QCOMPARE(layout.currentPage(), 1);
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("clock"));
    root = readRootObject(path);
    QCOMPARE(root.value(QStringLiteral("currentPage")).toInt(), 1);
    QCOMPARE(root.value(QStringLiteral("pageCount")).toInt(), 3);
    {
        DesktopLayout reloaded(path, testTemplateDirectory());
        QCOMPARE(reloaded.currentPage(), 1);
        QCOMPARE(reloaded.pageCount(), 3);
        QCOMPARE(reloaded.rowCount(), 1);
        QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("clock"));
        QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
                 clockInstanceId);
        reloaded.setCurrentPage(2);
        QCOMPARE(reloaded.rowCount(), 0);
        reloaded.setCurrentPage(0);
        QCOMPARE(reloaded.rowCount(), 1);
        QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginIdRole).toString(),
                 QStringLiteral("file"));
    }

    // 删除某页最后一个插件：该空页移除、后续页前移、当前页落到新的末尾空页
    const QString compactPath = dir.filePath(QStringLiteral("desktop-compact.json"));
    {
        DesktopLayout compact(compactPath, testTemplateDirectory());
        compact.addPlugin("file");
        compact.setCurrentPage(1);
        compact.addPlugin("clock");
        QCOMPARE(compact.pageCount(), 3);
        const QString compactClockId =
            compact.data(compact.index(0, 0), DesktopLayout::InstanceIdRole).toString();
        QVERIFY(!compactClockId.isEmpty());
        compact.setCurrentPage(0);
        QCOMPARE(compact.rowCount(), 1);

        QSignalSpy compactCountSpy(&compact, &DesktopLayout::pageCountChanged);
        QSignalSpy compactPageSpy(&compact, &DesktopLayout::currentPageChanged);
        compact.removeItem(0);
        QCOMPARE(compact.rowCount(), 0);
        QCOMPARE(compact.pageCount(), 2);
        QCOMPARE(compact.currentPage(), 1);
        QCOMPARE(compactCountSpy.count(), 1);
        QCOMPARE(compactPageSpy.count(), 1);
        QCOMPARE(compact.activePluginIds(), QStringList({QStringLiteral("clock")}));
        root = readRootObject(compactPath);
        QCOMPARE(root.value(QStringLiteral("pageCount")).toInt(), 2);
        QCOMPARE(root.value(QStringLiteral("currentPage")).toInt(), 1);
        items = root.value(QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
                 QStringLiteral("clock"));
        QVERIFY(!items.at(0).toObject().contains(QStringLiteral("page")));

        compact.setCurrentPage(0);
        QCOMPARE(compact.rowCount(), 1);
        QCOMPARE(compact.data(compact.index(0, 0), DesktopLayout::InstanceIdRole).toString(),
                 compactClockId);

        // 删除最后一个插件：末尾空页保留，页数 2 → 1，当前页保持 0
        compactCountSpy.clear();
        compactPageSpy.clear();
        compact.removeItem(0);
        QCOMPARE(compact.rowCount(), 0);
        QCOMPARE(compact.pageCount(), 1);
        QCOMPARE(compact.currentPage(), 0);
        QCOMPARE(compactCountSpy.count(), 1);
        QCOMPARE(compactPageSpy.count(), 0);
        root = readRootObject(compactPath);
        QCOMPARE(root.value(QStringLiteral("pageCount")).toInt(), 1);
        QCOMPARE(root.value(QStringLiteral("currentPage")).toInt(), 0);
        QVERIFY(root.value(QStringLiteral("items")).toArray().isEmpty());
    }

    // 外部拖入到末尾空页同样让该页成为有插件页并追加新的末尾空页
    const QString dropPath = dir.filePath(QStringLiteral("desktop-drop.json"));
    const QString dropFilePath = dir.filePath(QStringLiteral("sample.txt"));
    QVERIFY(createTestFile(dropFilePath, 1, QDateTime::currentDateTime()));
    DesktopLayout dropLayout(dropPath, testTemplateDirectory());
    QCOMPARE(dropLayout.pageCount(), 1);
    QCOMPARE(dropLayout.dropUrls({QUrl::fromLocalFile(dropFilePath)}, 100.0, 100.0, 800.0, 600.0),
             1);
    QCOMPARE(dropLayout.pageCount(), 2);
    dropLayout.setCurrentPage(1);
    QCOMPARE(dropLayout.rowCount(), 0);
    QCOMPARE(dropLayout.dropUrls({QUrl::fromLocalFile(dropFilePath)}, 100.0, 100.0, 800.0, 600.0),
             1);
    QCOMPARE(dropLayout.currentPage(), 1);
    QCOMPARE(dropLayout.pageCount(), 3);
    QCOMPARE(dropLayout.rowCount(), 1);

    // 旧版无页面字段（有插件）：全部归入第 0 页，1 个有插件页 + 末尾空页 = 2 页
    const QString legacyPath = dir.filePath(QStringLiteral("desktop-legacy.json"));
    QVERIFY(writeDesktopJson(
        legacyPath,
        R"({"version":2,"items":[{"pluginId":"file","x":24,"y":24,"width":96,"height":96}]})"));
    DesktopLayout legacy(legacyPath, testTemplateDirectory());
    QCOMPARE(legacy.currentPage(), 0);
    QCOMPARE(legacy.pageCount(), 2);
    QCOMPARE(legacy.rowCount(), 1);
    QCOMPARE(legacy.data(legacy.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    legacy.setCurrentPage(1);
    QCOMPARE(legacy.currentPage(), 1);
    QCOMPARE(legacy.rowCount(), 0);

    // 旧版空文件：0 个有插件页 + 末尾空页 = 1 页
    const QString legacyEmptyPath = dir.filePath(QStringLiteral("desktop-empty.json"));
    QVERIFY(writeDesktopJson(legacyEmptyPath, R"({"version":2,"items":[]})"));
    DesktopLayout legacyEmpty(legacyEmptyPath, testTemplateDirectory());
    QCOMPARE(legacyEmpty.pageCount(), 1);
    QCOMPARE(legacyEmpty.currentPage(), 0);
    QCOMPARE(legacyEmpty.rowCount(), 0);

    // 旧版两页均有插件：加载后自动追加末尾空页（页数 3），currentPage=1 映射到原第 1 页
    const QString twoPagesPath = dir.filePath(QStringLiteral("desktop-two-pages.json"));
    QVERIFY(writeDesktopJson(
        twoPagesPath,
        R"({"version":2,"pageCount":2,"currentPage":1,"items":[{"pluginId":"file","x":24,"y":24,"width":96,"height":96},{"pluginId":"folder","page":1,"x":24,"y":24,"width":96,"height":96}]})"));
    DesktopLayout twoPages(twoPagesPath, testTemplateDirectory());
    QCOMPARE(twoPages.pageCount(), 3);
    QCOMPARE(twoPages.currentPage(), 1);
    QCOMPARE(twoPages.rowCount(), 1);
    QCOMPARE(twoPages.data(twoPages.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    twoPages.setCurrentPage(2);
    QCOMPARE(twoPages.currentPage(), 2);
    QCOMPARE(twoPages.rowCount(), 0);

    // 稀疏/越界页号：压缩为连续页并追加末尾空页；currentPage 指向空页时打开末尾空页
    const QString sparsePath = dir.filePath(QStringLiteral("desktop-sparse.json"));
    QVERIFY(writeDesktopJson(
        sparsePath,
        R"({"version":2,"pageCount":99,"currentPage":99,"items":[{"pluginId":"file","page":20,"x":24,"y":24,"width":96,"height":96}]})"));
    DesktopLayout sparse(sparsePath, testTemplateDirectory());
    QCOMPARE(sparse.pageCount(), 2);
    QCOMPARE(sparse.currentPage(), 1);
    QCOMPARE(sparse.rowCount(), 0);
    sparse.setCurrentPage(0);
    QCOMPARE(sparse.currentPage(), 0);
    QCOMPARE(sparse.rowCount(), 1);
    QCOMPARE(sparse.data(sparse.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    root = readRootObject(sparsePath);
    QCOMPARE(root.value(QStringLiteral("pageCount")).toInt(), 2);
    QCOMPARE(root.value(QStringLiteral("currentPage")).toInt(), 0);
    items = root.value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 1);
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("page")));

    // currentPage=0 但唯一条目在旧页 3：原当前页为空，打开末尾空页；切回第 0 页显示压缩后的条目
    const QString emptyCurrentPath = dir.filePath(QStringLiteral("desktop-empty-current.json"));
    QVERIFY(writeDesktopJson(
        emptyCurrentPath,
        R"({"version":2,"currentPage":0,"items":[{"pluginId":"folder","page":3,"x":24,"y":24,"width":96,"height":96}]})"));
    DesktopLayout emptyCurrent(emptyCurrentPath, testTemplateDirectory());
    QCOMPARE(emptyCurrent.pageCount(), 2);
    QCOMPARE(emptyCurrent.currentPage(), 1);
    QCOMPARE(emptyCurrent.rowCount(), 0);
    emptyCurrent.setCurrentPage(0);
    QCOMPARE(emptyCurrent.rowCount(), 1);
    QCOMPARE(emptyCurrent.data(emptyCurrent.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));

    // 负值 currentPage：回退第 0 页（即压缩后的首个有插件页）
    const QString negativePath = dir.filePath(QStringLiteral("desktop-negative-current.json"));
    QVERIFY(writeDesktopJson(
        negativePath,
        R"({"version":2,"currentPage":-2,"items":[{"pluginId":"file","page":3,"x":24,"y":24,"width":96,"height":96}]})"));
    DesktopLayout negative(negativePath, testTemplateDirectory());
    QCOMPARE(negative.pageCount(), 2);
    QCOMPARE(negative.currentPage(), 0);
    QCOMPARE(negative.rowCount(), 1);
    QCOMPARE(negative.data(negative.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
}

void TestDesktopLayout::fileDropMovesIntoFolderWithoutContainer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    QVERIFY(createTestFile(QDir(folderPath).filePath(QStringLiteral("existing.txt")), 4,
                           QDateTime(QDate(2025, 4, 1), QTime(10, 0))));
    const QString sourcePath = dir.filePath(QStringLiteral("note.txt"));
    const QByteArray payload("move-me");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString destination = QDir(folderAbsolute).filePath(QStringLiteral("note.txt"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(sourcePath)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("existing.txt")}));
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();

    // 文件覆盖文件夹中心区域（重叠深度 >24px）松手：移动真实文件，不创建容器
    layout.moveItem(1, folderX + 20.0, folderY + 20.0, false);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(resetSpy.count(), 1);
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex folderIndex = layout.index(0, 0);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(!layout.data(folderIndex, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PosXRole).toReal(), folderX);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PosYRole).toReal(), folderY);

    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }
    // 目标文件夹条目缓存已失效，列表立即包含移入文件
    QCOMPARE(entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("existing.txt"), QStringLiteral("note.txt")}));

    // 无容器条目写入 desktop.json，重载后仍为文件夹且列表保持
    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("children")));
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 1);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(entryNames(reloaded.data(reloaded.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("existing.txt"), QStringLiteral("note.txt")}));
}

void TestDesktopLayout::fileDropIntoFolderAutoRenamesConflict()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString existingPath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    const QString existingOnePath = QDir(folderPath).filePath(QStringLiteral("note (1).txt"));
    const QByteArray existingPayload("keep");
    const QByteArray existingOnePayload("keep1");
    {
        QFile file(existingPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(existingPayload), existingPayload.size());
    }
    {
        QFile file(existingOnePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(existingOnePayload), existingOnePayload.size());
    }
    const QString sourcePath = dir.filePath(QStringLiteral("note.txt"));
    const QByteArray sourcePayload("source");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(sourcePayload), sourcePayload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString destination = QDir(folderPath).filePath(QStringLiteral("note (2).txt"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(sourcePath)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    QCOMPARE(layout.rowCount(), 2);
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();

    // 目标目录已存在同名与 note (1).txt：与列表拖出共用自动重命名规则生成 note (2).txt，
    // 不覆盖既有文件、不创建容器，文件插件移除并写盘
    layout.moveItem(1, folderX + 20.0, folderY + 20.0, false);
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(resetSpy.count(), 1);
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex folderIndex = layout.index(0, 0);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(!layout.data(folderIndex, DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PosXRole).toReal(), folderX);
    QCOMPARE(layout.data(folderIndex, DesktopLayout::PosYRole).toReal(), folderY);

    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), sourcePayload);
        QFile first(existingPath);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QCOMPARE(first.readAll(), existingPayload);
        QFile second(existingOnePath);
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), existingOnePayload);
    }
    const QStringList refreshed =
        entryNames(layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList());
    QCOMPARE(refreshed.size(), 3);
    QVERIFY(refreshed.contains(QStringLiteral("note.txt")));
    QVERIFY(refreshed.contains(QStringLiteral("note (1).txt")));
    QVERIFY(refreshed.contains(QStringLiteral("note (2).txt")));

    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("children")));
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 1);
    const QStringList reloadedNames =
        entryNames(reloaded.data(reloaded.index(0, 0), DesktopLayout::FolderEntriesRole).toList());
    QCOMPARE(reloadedNames.size(), 3);
    QVERIFY(reloadedNames.contains(QStringLiteral("note (2).txt")));
}

void TestDesktopLayout::fileDropIntoFolderMissingSourceRestoresPosition()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString existingPath = QDir(folderPath).filePath(QStringLiteral("existing.txt"));
    const QByteArray existingPayload("keep");
    {
        QFile file(existingPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(existingPayload), existingPayload.size());
    }
    const QString sourcePath = dir.filePath(QStringLiteral("gone.txt"));
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("source", 6), 6);
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(sourcePath)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();
    const qreal originX = layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal();
    const qreal originY = layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal();
    // 拖入前源文件已失效：最终移动失败时恢复拖动前位置且不建容器
    QVERIFY(QFile::remove(sourceAbsolute));
    layout.moveItem(1, folderX + 20.0, folderY + 20.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);

    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(!layout.data(layout.index(0, 0), DesktopLayout::IsContainerRole).toBool());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal(), folderX);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal(), folderY);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosXRole).toReal(), originX);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PosYRole).toReal(), originY);
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    {
        QFile unchanged(existingPath);
        QVERIFY(unchanged.open(QIODevice::ReadOnly));
        QCOMPARE(unchanged.readAll(), existingPayload);
    }
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("existing.txt")}));
    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("children")));
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("path")).toString(), sourceAbsolute);
}

void TestDesktopLayout::fileAlreadyInTargetFolderRemovesPlugin()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString insidePath = QDir(folderPath).filePath(QStringLiteral("inside.txt"));
    QVERIFY(createTestFile(insidePath, 6, QDateTime(QDate(2025, 4, 2), QTime(10, 0))));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(insidePath)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("inside.txt")}));
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();

    // 文件已在目标目录：视为成功，不重复移动，仅移除桌面文件插件
    layout.moveItem(1, folderX + 20.0, folderY + 20.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(QFileInfo::exists(insidePath));
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("inside.txt")}));
}

void TestDesktopLayout::childFileDropIntoFolderNormalizesContainer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString sourcePath = dir.filePath(QStringLiteral("note.txt"));
    const QByteArray payload("from-container");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString destination = QDir(folderAbsolute).filePath(QStringLiteral("note.txt"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    // 顶层文件夹 + 顶层文件 → 文件与天气建立容器 → 将文件子项拖到顶层文件夹上
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0),
             1);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(sourcePath)}, 800.0, 150.0, 1000.0, 800.0),
             1);
    layout.addPlugin(QStringLiteral("weather"));
    QCOMPARE(layout.rowCount(), 3);
    layout.moveItem(2, 760.0, 120.0, false);
    layout.finishItemDrop(2, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 2);
    QModelIndex container = layout.index(1, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    QVariantList children = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(children.size(), 2);
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    const QStringList dirsBefore = instanceDirectories(dir.filePath(QStringLiteral("plugins")));
    QCOMPARE(dirsBefore.size(), 2);

    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();
    layout.finishChildDrag(1, 0, folderX + 20.0, folderY + 20.0, 1000.0, 800.0);

    // 文件移动成功；容器只剩天气子项，按规则析构为顶层天气并清理容器实例目录
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));
    QVERIFY(!layout.data(layout.index(1, 0), DesktopLayout::IsContainerRole).toBool());
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("note.txt")}));
    QCOMPARE(instanceDirectories(dir.filePath(QStringLiteral("plugins"))).size(), 1);
    const QJsonArray items = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
}

void TestDesktopLayout::childFileDropIntoFolderInSameContainer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString sourcePath = dir.filePath(QStringLiteral("note.txt"));
    const QByteArray payload("inside-container");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString destination = QDir(folderAbsolute).filePath(QStringLiteral("note.txt"));

    // 直接构造三子项容器（天气 / 文件夹 / 文件），验证拖到同容器文件夹子项上
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonObject folderChildObject;
    folderChildObject.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChildObject.insert(QStringLiteral("width"), 96.0);
    folderChildObject.insert(QStringLiteral("height"), 96.0);
    folderChildObject.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject fileChildObject;
    fileChildObject.insert(QStringLiteral("pluginId"), QStringLiteral("file"));
    fileChildObject.insert(QStringLiteral("width"), 96.0);
    fileChildObject.insert(QStringLiteral("height"), 96.0);
    fileChildObject.insert(QStringLiteral("path"), sourceAbsolute);
    QJsonArray children;
    children.append(weatherChild);
    children.append(folderChildObject);
    children.append(fileChildObject);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(configPath, QJsonDocument(root).toJson()));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex container = layout.index(0, 0);
    QVERIFY(layout.data(container, DesktopLayout::IsContainerRole).toBool());
    const QVariantList loadedChildren = layout.data(container, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(loadedChildren.size(), 3);
    int folderChild = -1;
    int fileChild = -1;
    QVariantMap folderMap;
    for (int i = 0; i < loadedChildren.size(); ++i) {
        const QVariantMap child = loadedChildren.at(i).toMap();
        if (child.value(QStringLiteral("pluginId")).toString() == QStringLiteral("folder")) {
            folderChild = i;
            folderMap = child;
        } else if (child.value(QStringLiteral("pluginId")).toString()
                   == QStringLiteral("file")) {
            fileChild = i;
        }
    }
    QVERIFY(folderChild >= 0);
    QVERIFY(fileChild >= 0);
    const qreal containerX = layout.data(container, DesktopLayout::PosXRole).toReal();
    const qreal containerY = layout.data(container, DesktopLayout::PosYRole).toReal();
    const qreal folderChildX = folderMap.value(QStringLiteral("x")).toReal();
    const qreal folderChildY = folderMap.value(QStringLiteral("y")).toReal();

    layout.finishChildDrag(0, fileChild, containerX + folderChildX + 20.0,
                           containerY + folderChildY + 20.0, 1000.0, 800.0);

    // 同容器内移动成功：文件子项移除后容器仍有天气/文件夹两个子项，继续保留
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex updated = layout.index(0, 0);
    QVERIFY(layout.data(updated, DesktopLayout::IsContainerRole).toBool());
    const QVariantList remaining = layout.data(updated, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(remaining.size(), 2);
    QCOMPARE(remaining.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    QCOMPARE(remaining.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(entryNames(remaining.at(1).toMap().value(QStringLiteral("folderEntries")).toList()),
             (QStringList{QStringLiteral("note.txt")}));
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }
    const QJsonArray persistedItems =
        readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persistedItems.size(), 1);
    const QJsonArray persistedChildren =
        persistedItems.at(0).toObject().value(QStringLiteral("children")).toArray();
    QCOMPARE(persistedChildren.size(), 2);
    QCOMPARE(persistedChildren.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    QCOMPARE(persistedChildren.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
}

void TestDesktopLayout::folderEntryDragOutMovesToDataDirectory()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString sourcePath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    const QByteArray payload("drag-out");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString dataRoot = dir.filePath(QStringLiteral("custom-data"));
    const QString desktopDir = QDir(dataRoot).filePath(QStringLiteral("desktop"));
    const QString destination = QDir(desktopDir).filePath(QStringLiteral("note.txt"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dataDirectory(), QDir::cleanPath(dataRoot));
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0),
             1);
    const QModelIndex folderIndex = layout.index(0, 0);
    const QVariantList entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entries.size(), 1);
    const QVariantMap entry = entries.at(0).toMap();
    QCOMPARE(entry.value(QStringLiteral("name")).toString(), QStringLiteral("note.txt"));
    QCOMPARE(entry.value(QStringLiteral("path")).toString(), sourceAbsolute);
    QVERIFY(!entry.value(QStringLiteral("isDir")).toBool());
    QCOMPARE(entry.value(QStringLiteral("iconSource")).toString(),
             expectedPathIconSource(sourceAbsolute));
    // 目录懒创建：仅拖出文件成功时才创建 <数据目录>/desktop
    QVERIFY(!QFileInfo::exists(dataRoot));
    const qreal folderX = layout.data(folderIndex, DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(folderIndex, DesktopLayout::PosYRole).toReal();

    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QVERIFY(layout.dropFolderEntry(0, -1, sourceAbsolute, folderX + 500.0,
                                            folderY + 400.0, 1000.0, 800.0));
    QCOMPARE(resetSpy.count(), 1);
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }

    // 源文件夹条目刷新移除，新文件插件追加在顶层并持有新路径与系统图标
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    const QModelIndex fileIndex = layout.index(1, 0);
    QCOMPARE(layout.data(fileIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(fileIndex, DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note.txt"));
    QCOMPARE(layout.data(fileIndex, DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(destination));
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .isEmpty());
    const qreal fileX = layout.data(fileIndex, DesktopLayout::PosXRole).toReal();
    const qreal fileY = layout.data(fileIndex, DesktopLayout::PosYRole).toReal();
    const qreal fileW = layout.data(fileIndex, DesktopLayout::ItemWidthRole).toReal();
    const qreal fileH = layout.data(fileIndex, DesktopLayout::ItemHeightRole).toReal();
    QVERIFY(fileX >= 8.0 && fileY >= 8.0);
    QVERIFY(fileX + fileW <= 992.0 && fileY + fileH <= 792.0);

    const QJsonArray persisted = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 2);
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("path")).toString(), destination);
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note.txt"));
    QVERIFY(entryNames(
                reloaded.data(reloaded.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .isEmpty());
}

void TestDesktopLayout::folderEntryDragOutAutoRenamesConflict()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString sourcePath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    const QByteArray sourcePayload("from-folder");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(sourcePayload), sourcePayload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();

    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));
    const QString desktopDir = QDir(dataRoot).filePath(QStringLiteral("desktop"));
    QVERIFY(QDir().mkpath(desktopDir));
    const QString existingPath = QDir(desktopDir).filePath(QStringLiteral("note.txt"));
    const QString existingOnePath = QDir(desktopDir).filePath(QStringLiteral("note (1).txt"));
    {
        QFile file(existingPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("existing"), 8);
    }
    {
        QFile file(existingOnePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("existing1"), 9);
    }
    const QString destination = QDir(desktopDir).filePath(QStringLiteral("note (2).txt"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0),
             1);
    QVERIFY(layout.dropFolderEntry(0, -1, sourceAbsolute, 800.0, 600.0, 1000.0, 800.0));

    // 冲突时保留已有文件并顺延编号；拖出文件保留内容且源文件被移除
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), sourcePayload);
        QFile first(existingPath);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QCOMPARE(first.readAll(), QByteArray("existing"));
        QFile second(existingOnePath);
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), QByteArray("existing1"));
    }
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note (2).txt"));
    const QJsonArray persisted = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 2);
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("path")).toString(), destination);
    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("note (2).txt"));
}

void TestDesktopLayout::folderEntryDragOutRejectsInvalidDrops()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    const QString subDirPath = QDir(folderPath).filePath(QStringLiteral("sub"));
    QVERIFY(QDir().mkpath(subDirPath));
    const QString filePath = QDir(folderPath).filePath(QStringLiteral("file.txt"));
    QVERIFY(createTestFile(filePath, 3, QDateTime(QDate(2025, 4, 3), QTime(9, 0))));
    const QString fileAbsolute = QFileInfo(filePath).absoluteFilePath();
    const QString subAbsolute = QFileInfo(subDirPath).absoluteFilePath();
    const QString dataRoot = dir.filePath(QStringLiteral("data-none"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0),
             1);
    const QModelIndex folderIndex = layout.index(0, 0);
    const QVariantList entries = layout.data(folderIndex, DesktopLayout::FolderEntriesRole).toList();
    QCOMPARE(entries.size(), 2);
    bool sawFile = false;
    bool sawDir = false;
    for (const QVariant &value : entries) {
        const QVariantMap entryMap = value.toMap();
        const QString path = entryMap.value(QStringLiteral("path")).toString();
        if (path == fileAbsolute) {
            sawFile = true;
            QVERIFY(!entryMap.value(QStringLiteral("isDir")).toBool());
        } else if (path == subAbsolute) {
            sawDir = true;
            QVERIFY(entryMap.value(QStringLiteral("isDir")).toBool());
        }
    }
    QVERIFY(sawFile);
    QVERIFY(sawDir);
    const qreal folderX = layout.data(folderIndex, DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(folderIndex, DesktopLayout::PosYRole).toReal();

    // 松手落在源文件夹范围内：拒绝移动，且不创建数据目录
    QVERIFY(!layout.dropFolderEntry(0, -1, fileAbsolute, folderX + 20.0, folderY + 20.0,
                                             1000.0, 800.0));
    // 子文件夹条目不可拖出
    QVERIFY(!layout.dropFolderEntry(0, -1, subAbsolute, 700.0, 600.0, 1000.0, 800.0));
    // 不存在/不在当前列表中的条目与非法行/子项索引一律拒绝
    QVERIFY(!layout.dropFolderEntry(0, -1, dir.filePath(QStringLiteral("missing.txt")),
                                             700.0, 600.0, 1000.0, 800.0));
    QVERIFY(!layout.dropFolderEntry(-1, -1, fileAbsolute, 700.0, 600.0, 1000.0, 800.0));
    QVERIFY(!layout.dropFolderEntry(0, 0, fileAbsolute, 700.0, 600.0, 1000.0, 800.0));
    QVERIFY(QFileInfo::exists(fileAbsolute));
    QVERIFY(QFileInfo(subAbsolute).isDir());
    QCOMPARE(layout.rowCount(), 1);
    QVERIFY(!QFileInfo::exists(dataRoot));
}

void TestDesktopLayout::containerFolderEntryDragOutCreatesTopLevelFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString sourcePath = QDir(folderPath).filePath(QStringLiteral("move.txt"));
    const QByteArray payload("from-container-folder");
    {
        QFile file(sourcePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourcePath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));
    const QString destination =
        QDir(QDir(dataRoot).filePath(QStringLiteral("desktop"))).filePath(QStringLiteral("move.txt"));

    // 直接构造 [文件夹, 天气] 容器，验证容器内文件夹子项条目拖出后新增顶层文件插件且容器保持
    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 96.0);
    folderChild.insert(QStringLiteral("height"), 96.0);
    folderChild.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray children;
    children.append(folderChild);
    children.append(weatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(configPath, QJsonDocument(root).toJson()));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex containerIndex = layout.index(0, 0);
    QVERIFY(layout.data(containerIndex, DesktopLayout::IsContainerRole).toBool());
    QVariantList loadedChildren = layout.data(containerIndex, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(loadedChildren.size(), 2);
    QCOMPARE(loadedChildren.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    const QVariantList initialEntries =
        loadedChildren.at(0).toMap().value(QStringLiteral("folderEntries")).toList();
    QCOMPARE(initialEntries.size(), 1);
    QCOMPARE(initialEntries.at(0).toMap().value(QStringLiteral("path")).toString(),
             sourceAbsolute);
    QVERIFY(!initialEntries.at(0).toMap().value(QStringLiteral("isDir")).toBool());

    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QVERIFY(layout.dropFolderEntry(0, 0, sourceAbsolute, 700.0, 600.0, 1000.0, 800.0));
    QCOMPARE(resetSpy.count(), 1);
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }

    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex updatedContainer = layout.index(0, 0);
    QVERIFY(layout.data(updatedContainer, DesktopLayout::IsContainerRole).toBool());
    QVariantList remainingChildren =
        layout.data(updatedContainer, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(remainingChildren.size(), 2);
    QCOMPARE(remainingChildren.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(remainingChildren.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    QVERIFY(remainingChildren.at(0)
                .toMap()
                .value(QStringLiteral("folderEntries"))
                .toList()
                .isEmpty());
    const QModelIndex fileIndex = layout.index(1, 0);
    QCOMPARE(layout.data(fileIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(fileIndex, DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("move.txt"));
    QCOMPARE(layout.data(fileIndex, DesktopLayout::IconSourceRole).toUrl().toString(),
             expectedPathIconSource(destination));

    const QJsonArray persisted = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 2);
    QCOMPARE(persisted.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("container"));
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("file"));
    QCOMPARE(persisted.at(1).toObject().value(QStringLiteral("path")).toString(), destination);

    DesktopLayout reloaded(configPath, testTemplateDirectory());
    QCOMPARE(reloaded.rowCount(), 2);
    QVERIFY(reloaded.data(reloaded.index(0, 0), DesktopLayout::IsContainerRole).toBool());
    const QVariantList reloadedChildren =
        reloaded.data(reloaded.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(reloadedChildren.size(), 2);
    QVERIFY(reloadedChildren.at(0)
                .toMap()
                .value(QStringLiteral("folderEntries"))
                .toList()
                .isEmpty());
    QCOMPARE(reloaded.data(reloaded.index(1, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("move.txt"));
}

void TestDesktopLayout::folderEntryOpenValidatesAndEmits()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    const QString subDirPath = QDir(folderPath).filePath(QStringLiteral("sub"));
    QVERIFY(QDir().mkpath(subDirPath));
    const QString filePath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    const QString vanishPath = QDir(folderPath).filePath(QStringLiteral("vanish.txt"));
    const QByteArray payload("open-me");
    {
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    QVERIFY(createTestFile(vanishPath, 2, QDateTime(QDate(2025, 4, 4), QTime(9, 0))));
    const QString fileAbsolute = QFileInfo(filePath).absoluteFilePath();
    const QString subAbsolute = QFileInfo(subDirPath).absoluteFilePath();
    const QString vanishAbsolute = QFileInfo(vanishPath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0),
             1);
    const QVariantList entries =
        layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList();
    QStringList entryPaths;
    for (const QVariant &value : entries)
        entryPaths.append(value.toMap().value(QStringLiteral("path")).toString());
    QVERIFY(entryPaths.contains(fileAbsolute));
    QVERIFY(entryPaths.contains(subAbsolute));
    QVERIFY(entryPaths.contains(vanishAbsolute));

    QFile persistedFile(configPath);
    QVERIFY(persistedFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedFile.readAll();
    persistedFile.close();

    QSignalSpy openSpy(&layout, &DesktopLayout::folderEntryOpenRequested);
    // 文件与子文件夹条目均可打开；只发校验通过信号，不写盘、不读取内容
    QVERIFY(layout.openFolderEntry(0, -1, fileAbsolute));
    QCOMPARE(openSpy.count(), 1);
    QCOMPARE(openSpy.at(0).at(0).toString(), fileAbsolute);
    openSpy.clear();
    QVERIFY(layout.openFolderEntry(0, -1, subAbsolute));
    QCOMPARE(openSpy.count(), 1);
    QCOMPARE(openSpy.at(0).at(0).toString(), subAbsolute);
    openSpy.clear();

    // 非法行/子项索引、非文件夹目标、不在当前列表/非法路径、已从磁盘删除的缓存条目均拒绝
    QVERIFY(!layout.openFolderEntry(-1, -1, fileAbsolute));
    QVERIFY(!layout.openFolderEntry(1, -1, fileAbsolute));
    QVERIFY(!layout.openFolderEntry(0, 0, fileAbsolute));
    QVERIFY(!layout.openFolderEntry(0, -1, dir.filePath(QStringLiteral("outside.txt"))));
    QVERIFY(!layout.openFolderEntry(0, -1, QString()));
    QVERIFY(!layout.openFolderEntry(0, -1, QStringLiteral("relative.txt")));
    QVERIFY(QFile::remove(vanishAbsolute));
    QVERIFY(!layout.openFolderEntry(0, -1, vanishAbsolute));
    QCOMPARE(openSpy.count(), 0);

    QFile persistedAfter(configPath);
    QVERIFY(persistedAfter.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfter.readAll(), persistedBefore);
    {
        QFile sourceFile(fileAbsolute);
        QVERIFY(sourceFile.open(QIODevice::ReadOnly));
        QCOMPARE(sourceFile.readAll(), payload);
    }

    // 非文件夹插件目标拒绝
    layout.addPlugin(QStringLiteral("weather"));
    QCOMPARE(layout.rowCount(), 2);
    QVERIFY(!layout.openFolderEntry(1, -1, fileAbsolute));
    QCOMPARE(openSpy.count(), 0);

    // 文件夹拉大进入列表态后折叠：拒绝打开
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();
    layout.resizeItem(0, folderX, folderY, 96.0, 96.0, 100.0, 100.0,
                      QStringLiteral("bottomRight"), 1000.0, 800.0, true);
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::TitleBarVisibleRole).toBool());
    layout.setCollapsed(0, true);
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::CollapsedRole).toBool());
    QVERIFY(!layout.openFolderEntry(0, -1, fileAbsolute));
    QCOMPARE(openSpy.count(), 0);

    // 容器内未折叠文件夹子项支持打开；折叠子项/折叠容器/非文件夹子项与顶层容器均拒绝
    const QString containerConfigPath = dir.filePath(QStringLiteral("desktop-container.json"));
    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 180.0);
    folderChild.insert(QStringLiteral("height"), 160.0);
    folderChild.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray children;
    children.append(folderChild);
    children.append(weatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(containerConfigPath, QJsonDocument(root).toJson()));

    DesktopLayout containerLayout(containerConfigPath, testTemplateDirectory());
    QCOMPARE(containerLayout.rowCount(), 1);
    QVERIFY(containerLayout.data(containerLayout.index(0, 0), DesktopLayout::IsContainerRole)
                .toBool());
    QSignalSpy containerSpy(&containerLayout, &DesktopLayout::folderEntryOpenRequested);
    QVERIFY(containerLayout.openFolderEntry(0, 0, fileAbsolute));
    QCOMPARE(containerSpy.count(), 1);
    QCOMPARE(containerSpy.at(0).at(0).toString(), fileAbsolute);
    containerSpy.clear();
    QVERIFY(!containerLayout.openFolderEntry(0, -1, fileAbsolute));
    QVERIFY(!containerLayout.openFolderEntry(0, 1, fileAbsolute));
    QVERIFY(!containerLayout.openFolderEntry(0, 2, fileAbsolute));
    containerLayout.setChildCollapsed(0, 0, true);
    QVERIFY(!containerLayout.openFolderEntry(0, 0, fileAbsolute));
    QCOMPARE(containerSpy.count(), 0);
    containerLayout.setChildCollapsed(0, 0, false);
    containerLayout.setCollapsed(0, true);
    QVERIFY(!containerLayout.openFolderEntry(0, 0, fileAbsolute));
    QCOMPARE(containerSpy.count(), 0);
}

void TestDesktopLayout::folderEntryDragIntoFolderMovesFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString sourceFolder = dir.filePath(QStringLiteral("inbox"));
    const QString targetFolder = dir.filePath(QStringLiteral("archive"));
    QVERIFY(QDir().mkpath(sourceFolder));
    QVERIFY(QDir().mkpath(targetFolder));
    const QString sourceFile = QDir(sourceFolder).filePath(QStringLiteral("note.txt"));
    const QByteArray payload("drag-between-folders");
    {
        QFile file(sourceFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourceFile).absoluteFilePath();
    const QString targetFolderAbsolute = QFileInfo(targetFolder).absoluteFilePath();
    const QString targetFile = QDir(targetFolderAbsolute).filePath(QStringLiteral("note.txt"));
    const QString existingFile = QDir(targetFolderAbsolute).filePath(QStringLiteral("existing.txt"));
    QVERIFY(createTestFile(existingFile, 4, QDateTime(QDate(2025, 5, 1), QTime(8, 0))));

    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));
    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(sourceFolder), QUrl::fromLocalFile(targetFolder)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex sourceIndex = layout.index(0, 0);
    const QModelIndex targetIndex = layout.index(1, 0);
    QCOMPARE(layout.data(sourceIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(targetIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(sourceIndex, DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("inbox"));
    QCOMPARE(layout.data(targetIndex, DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("archive"));
    QVERIFY(entryNames(layout.data(sourceIndex, DesktopLayout::FolderEntriesRole).toList())
                .contains(QStringLiteral("note.txt")));
    QVERIFY(entryNames(layout.data(targetIndex, DesktopLayout::FolderEntriesRole).toList())
                .contains(QStringLiteral("existing.txt")));

    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();

    const qreal targetX = layout.data(targetIndex, DesktopLayout::PosXRole).toReal();
    const qreal targetY = layout.data(targetIndex, DesktopLayout::PosYRole).toReal();
    const qreal targetWidth = layout.data(targetIndex, DesktopLayout::ItemWidthRole).toReal();
    const qreal targetHeight = layout.data(targetIndex, DesktopLayout::ItemHeightRole).toReal();
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    QVERIFY(layout.dropFolderEntry(0, -1, sourceAbsolute, targetX + targetWidth * 0.5,
                                   targetY + targetHeight * 0.5, 1000.0, 800.0));
    QCOMPARE(resetSpy.count(), 0);

    // 真实文件移动到目标主目录，源文件消失，不创建桌面文件插件与数据目录，不写盘
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(targetFile));
    {
        QFile moved(targetFile);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), payload);
    }
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .isEmpty());
    const QStringList targetNames =
        entryNames(layout.data(layout.index(1, 0), DesktopLayout::FolderEntriesRole).toList());
    QCOMPARE(targetNames.size(), 2);
    QVERIFY(targetNames.contains(QStringLiteral("existing.txt")));
    QVERIFY(targetNames.contains(QStringLiteral("note.txt")));
    QVERIFY(!QFileInfo::exists(dataRoot));

    // 缓存清空后仅向 folder 行发 FolderEntriesRole 通知
    bool sourceNotified = false;
    bool targetNotified = false;
    for (const QList<QVariant> &args : dataSpy) {
        const int row = args.at(0).value<QModelIndex>().row();
        if (row == 0 && dataChangedRolesContain(args, DesktopLayout::FolderEntriesRole))
            sourceNotified = true;
        if (row == 1 && dataChangedRolesContain(args, DesktopLayout::FolderEntriesRole))
            targetNotified = true;
    }
    QVERIFY(sourceNotified);
    QVERIFY(targetNotified);

    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);
}

void TestDesktopLayout::folderEntryDragIntoFolderAutoRenamesConflict()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString sourceFolder = dir.filePath(QStringLiteral("inbox"));
    const QString targetFolder = dir.filePath(QStringLiteral("archive"));
    QVERIFY(QDir().mkpath(sourceFolder));
    QVERIFY(QDir().mkpath(targetFolder));
    const QString sourceFile = QDir(sourceFolder).filePath(QStringLiteral("note.txt"));
    const QByteArray sourcePayload("from-inbox");
    {
        QFile file(sourceFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(sourcePayload), sourcePayload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourceFile).absoluteFilePath();
    const QString targetFolderAbsolute = QFileInfo(targetFolder).absoluteFilePath();
    const QString existingPath = QDir(targetFolderAbsolute).filePath(QStringLiteral("note.txt"));
    const QString existingOnePath =
        QDir(targetFolderAbsolute).filePath(QStringLiteral("note (1).txt"));
    {
        QFile file(existingPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("existing", 8), 8);
    }
    {
        QFile file(existingOnePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("existing1", 9), 9);
    }
    const QString destination = QDir(targetFolderAbsolute).filePath(QStringLiteral("note (2).txt"));
    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(sourceFolder), QUrl::fromLocalFile(targetFolder)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    const QModelIndex targetIndex = layout.index(1, 0);
    const qreal targetX = layout.data(targetIndex, DesktopLayout::PosXRole).toReal();
    const qreal targetY = layout.data(targetIndex, DesktopLayout::PosYRole).toReal();
    const qreal targetWidth = layout.data(targetIndex, DesktopLayout::ItemWidthRole).toReal();
    const qreal targetHeight = layout.data(targetIndex, DesktopLayout::ItemHeightRole).toReal();
    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();

    QVERIFY(layout.dropFolderEntry(0, -1, sourceAbsolute, targetX + targetWidth * 0.5,
                                   targetY + targetHeight * 0.5, 1000.0, 800.0));

    // 冲突时保留目标既有文件并顺延编号；不创建桌面插件/数据目录，不写盘
    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(destination));
    {
        QFile moved(destination);
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), sourcePayload);
        QFile first(existingPath);
        QVERIFY(first.open(QIODevice::ReadOnly));
        QCOMPARE(first.readAll(), QByteArray("existing"));
        QFile second(existingOnePath);
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), QByteArray("existing1"));
    }
    QCOMPARE(layout.rowCount(), 2);
    const QStringList targetNames =
        entryNames(layout.data(layout.index(1, 0), DesktopLayout::FolderEntriesRole).toList());
    QCOMPARE(targetNames.size(), 3);
    QVERIFY(targetNames.contains(QStringLiteral("note.txt")));
    QVERIFY(targetNames.contains(QStringLiteral("note (1).txt")));
    QVERIFY(targetNames.contains(QStringLiteral("note (2).txt")));
    QVERIFY(!QFileInfo::exists(dataRoot));
    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);
}

void TestDesktopLayout::folderEntryDragIntoFolderFailureKeepsSource()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString sourceFolder = dir.filePath(QStringLiteral("inbox"));
    const QString targetFolder = dir.filePath(QStringLiteral("archive"));
    QVERIFY(QDir().mkpath(sourceFolder));
    QVERIFY(QDir().mkpath(targetFolder));
    const QString sourceFile = QDir(sourceFolder).filePath(QStringLiteral("note.txt"));
    const QByteArray payload("keep-on-failure");
    {
        QFile file(sourceFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourceFile).absoluteFilePath();
    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));
    QVERIFY(createTestFile(QDir(targetFolder).filePath(QStringLiteral("existing.txt")), 2,
                           QDateTime(QDate(2025, 5, 3), QTime(9, 0))));

    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(sourceFolder), QUrl::fromLocalFile(targetFolder)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    const QModelIndex targetIndex = layout.index(1, 0);
    const qreal targetX = layout.data(targetIndex, DesktopLayout::PosXRole).toReal();
    const qreal targetY = layout.data(targetIndex, DesktopLayout::PosYRole).toReal();
    const qreal targetWidth = layout.data(targetIndex, DesktopLayout::ItemWidthRole).toReal();
    const qreal targetHeight = layout.data(targetIndex, DesktopLayout::ItemHeightRole).toReal();
    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();

    // 目标目录已被删除：失败且不回退 desktop，源文件与模型不变
    QVERIFY(QDir(targetFolder).removeRecursively());
    QVERIFY(!layout.dropFolderEntry(0, -1, sourceAbsolute, targetX + targetWidth * 0.5,
                                    targetY + targetHeight * 0.5, 1000.0, 800.0));
    QVERIFY(QFileInfo::exists(sourceAbsolute));
    QCOMPARE(layout.rowCount(), 2);
    QVERIFY(!QFileInfo::exists(dataRoot));
    // 目标路径被普通文件占用（非目录）：同样失败且不回退 desktop
    {
        QFile blocker(targetFolder);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        QCOMPARE(blocker.write("not-a-dir", 9), 9);
    }
    QVERIFY(!layout.dropFolderEntry(0, -1, sourceAbsolute, targetX + targetWidth * 0.5,
                                    targetY + targetHeight * 0.5, 1000.0, 800.0));
    QVERIFY(QFileInfo::exists(sourceAbsolute));
    {
        QFile source(sourceAbsolute);
        QVERIFY(source.open(QIODevice::ReadOnly));
        QCOMPARE(source.readAll(), payload);
    }
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(!QFileInfo::exists(dataRoot));
    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);
}

void TestDesktopLayout::folderEntryDragIntoContainerFolder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString sourceFolder = dir.filePath(QStringLiteral("inbox"));
    const QString targetFolder = dir.filePath(QStringLiteral("archive"));
    QVERIFY(QDir().mkpath(sourceFolder));
    QVERIFY(QDir().mkpath(targetFolder));
    const QString sourceFile = QDir(sourceFolder).filePath(QStringLiteral("move.txt"));
    const QByteArray payload("into-container-folder");
    {
        QFile file(sourceFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(payload), payload.size());
    }
    const QString sourceAbsolute = QFileInfo(sourceFile).absoluteFilePath();
    const QString sourceFolderAbsolute = QFileInfo(sourceFolder).absoluteFilePath();
    const QString targetFolderAbsolute = QFileInfo(targetFolder).absoluteFilePath();
    const QString targetDestination = QDir(targetFolderAbsolute).filePath(QStringLiteral("move.txt"));
    QVERIFY(createTestFile(QDir(targetFolderAbsolute).filePath(QStringLiteral("existing.txt")), 2,
                           QDateTime(QDate(2025, 5, 4), QTime(9, 0))));

    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 180.0);
    folderChild.insert(QStringLiteral("height"), 160.0);
    folderChild.insert(QStringLiteral("path"), targetFolderAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray children;
    children.append(folderChild);
    children.append(weatherChild);
    QJsonObject sourceObject;
    sourceObject.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    sourceObject.insert(QStringLiteral("x"), 24.0);
    sourceObject.insert(QStringLiteral("y"), 24.0);
    sourceObject.insert(QStringLiteral("width"), 96.0);
    sourceObject.insert(QStringLiteral("height"), 96.0);
    sourceObject.insert(QStringLiteral("path"), sourceFolderAbsolute);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 400.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{sourceObject, containerObject});
    QVERIFY(writeDesktopJson(configPath, QJsonDocument(root).toJson()));

    const QString dataRoot = dir.filePath(QStringLiteral("data-root"));
    DesktopLayout layout(configPath, testTemplateDirectory());
    layout.setDataDirectory(dataRoot);
    QCOMPARE(layout.rowCount(), 2);
    const QModelIndex sourceIndex = layout.index(0, 0);
    const QModelIndex containerIndex = layout.index(1, 0);
    QCOMPARE(layout.data(sourceIndex, DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QVERIFY(layout.data(containerIndex, DesktopLayout::IsContainerRole).toBool());
    const QVariantList loadedChildren =
        layout.data(containerIndex, DesktopLayout::ChildrenRole).toList();
    QCOMPARE(loadedChildren.size(), 2);
    const QVariantMap folderMap = loadedChildren.at(0).toMap();
    QCOMPARE(folderMap.value(QStringLiteral("pluginId")).toString(), QStringLiteral("folder"));
    QVERIFY(entryNames(folderMap.value(QStringLiteral("folderEntries")).toList())
                .contains(QStringLiteral("existing.txt")));
    QVERIFY(entryNames(layout.data(sourceIndex, DesktopLayout::FolderEntriesRole).toList())
                .contains(QStringLiteral("move.txt")));

    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();

    const qreal containerX = layout.data(containerIndex, DesktopLayout::PosXRole).toReal();
    const qreal containerY = layout.data(containerIndex, DesktopLayout::PosYRole).toReal();
    const qreal childX = folderMap.value(QStringLiteral("x")).toReal();
    const qreal childY = folderMap.value(QStringLiteral("y")).toReal();
    const qreal childWidth = folderMap.value(QStringLiteral("width")).toReal();
    const qreal childHeight = folderMap.value(QStringLiteral("height")).toReal();
    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    QVERIFY(layout.dropFolderEntry(0, -1, sourceAbsolute,
                                   containerX + childX + childWidth * 0.5,
                                   containerY + childY + childHeight * 0.5, 1000.0, 800.0));
    QCOMPARE(resetSpy.count(), 0);

    QVERIFY(!QFileInfo::exists(sourceAbsolute));
    QVERIFY(QFileInfo::exists(targetDestination));
    QCOMPARE(layout.rowCount(), 2);
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .isEmpty());
    const QVariantList updatedChildren =
        layout.data(layout.index(1, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(updatedChildren.size(), 2);
    const QStringList targetNames = entryNames(
        updatedChildren.at(0).toMap().value(QStringLiteral("folderEntries")).toList());
    QCOMPARE(targetNames.size(), 2);
    QVERIFY(targetNames.contains(QStringLiteral("existing.txt")));
    QVERIFY(targetNames.contains(QStringLiteral("move.txt")));
    QVERIFY(!QFileInfo::exists(dataRoot));

    // 源 folder 行发 FolderEntriesRole，含 folder 子项的容器行发 ChildrenRole
    bool sourceNotified = false;
    bool containerNotified = false;
    for (const QList<QVariant> &args : dataSpy) {
        const int row = args.at(0).value<QModelIndex>().row();
        if (row == 0 && dataChangedRolesContain(args, DesktopLayout::FolderEntriesRole))
            sourceNotified = true;
        if (row == 1 && dataChangedRolesContain(args, DesktopLayout::ChildrenRole))
            containerNotified = true;
    }
    QVERIFY(sourceNotified);
    QVERIFY(containerNotified);
    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);
}

void TestDesktopLayout::refreshFolderEntriesNotifiesByRole()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString listedFile = QDir(folderPath).filePath(QStringLiteral("listed.txt"));
    QVERIFY(createTestFile(listedFile, 2, QDateTime(QDate(2025, 5, 5), QTime(9, 0))));
    const QString listedAbsolute = QFileInfo(listedFile).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString cardPath = dir.filePath(QStringLiteral("card.txt"));
    QVERIFY(createTestFile(cardPath, 2, QDateTime(QDate(2025, 5, 5), QTime(9, 0))));
    const QString cardAbsolute = QFileInfo(cardPath).absoluteFilePath();

    QJsonObject folderObject;
    folderObject.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderObject.insert(QStringLiteral("x"), 24.0);
    folderObject.insert(QStringLiteral("y"), 24.0);
    folderObject.insert(QStringLiteral("width"), 96.0);
    folderObject.insert(QStringLiteral("height"), 96.0);
    folderObject.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject fileObject;
    fileObject.insert(QStringLiteral("pluginId"), QStringLiteral("file"));
    fileObject.insert(QStringLiteral("x"), 200.0);
    fileObject.insert(QStringLiteral("y"), 24.0);
    fileObject.insert(QStringLiteral("width"), 96.0);
    fileObject.insert(QStringLiteral("height"), 96.0);
    fileObject.insert(QStringLiteral("path"), cardAbsolute);
    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 180.0);
    folderChild.insert(QStringLiteral("height"), 160.0);
    folderChild.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray children;
    children.append(folderChild);
    children.append(weatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 400.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{folderObject, fileObject, containerObject});
    QVERIFY(writeDesktopJson(configPath, QJsonDocument(root).toJson()));

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.rowCount(), 3);
    QVERIFY(layout.data(layout.index(2, 0), DesktopLayout::IsContainerRole).toBool());
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .contains(QStringLiteral("listed.txt")));
    const QVariantList beforeChildren =
        layout.data(layout.index(2, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(entryNames(beforeChildren.at(0).toMap().value(QStringLiteral("folderEntries")).toList())
                .contains(QStringLiteral("listed.txt")));

    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();
    QVERIFY(QFile::remove(listedAbsolute));

    QSignalSpy resetSpy(&layout, &QAbstractItemModel::modelReset);
    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.refreshFolderEntries();
    QCOMPARE(resetSpy.count(), 0);
    QCOMPARE(dataSpy.count(), 2);
    bool folderRowNotified = false;
    bool containerRowNotified = false;
    bool fileRowNotified = false;
    for (const QList<QVariant> &args : dataSpy) {
        const int row = args.at(0).value<QModelIndex>().row();
        if (row == 0 && dataChangedRolesContain(args, DesktopLayout::FolderEntriesRole))
            folderRowNotified = true;
        if (row == 1)
            fileRowNotified = true;
        if (row == 2 && dataChangedRolesContain(args, DesktopLayout::ChildrenRole))
            containerRowNotified = true;
    }
    QVERIFY(folderRowNotified);
    QVERIFY(containerRowNotified);
    QVERIFY(!fileRowNotified);
    // 缓存清空后重新读取不再包含已删除文件
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .isEmpty());
    const QVariantList afterChildren =
        layout.data(layout.index(2, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(entryNames(afterChildren.at(0).toMap().value(QStringLiteral("folderEntries")).toList())
                .isEmpty());
    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);
}

void TestDesktopLayout::pluginContextMenuValidatesAndRemovesInvalid()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    QVERIFY(QDir().mkpath(folderPath));
    const QString notePath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    QVERIFY(createTestFile(notePath, 3, QDateTime(QDate(2025, 5, 6), QTime(9, 0))));
    const QString cardPath = dir.filePath(QStringLiteral("card.txt"));
    QVERIFY(createTestFile(cardPath, 3, QDateTime(QDate(2025, 5, 6), QTime(9, 0))));
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();
    const QString cardAbsolute = QFileInfo(cardPath).absoluteFilePath();

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath), QUrl::fromLocalFile(cardPath)},
                             120.0, 120.0, 1000.0, 800.0),
             2);
    layout.addPlugin(QStringLiteral("weather"));
    QCOMPARE(layout.rowCount(), 3);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));
    QCOMPARE(layout.data(layout.index(2, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));

    QSignalSpy pluginSpy(&layout, &DesktopLayout::pluginContextMenuRequested);
    QVERIFY(layout.showPluginContextMenu(0, -1));
    QCOMPARE(pluginSpy.count(), 1);
    QCOMPARE(pluginSpy.at(0).at(0).toString(), folderAbsolute);
    QCOMPARE(pluginSpy.at(0).at(1).toInt(), 0);
    QCOMPARE(pluginSpy.at(0).at(2).toInt(), -1);
    pluginSpy.clear();
    QVERIFY(layout.showPluginContextMenu(1, -1));
    QCOMPARE(pluginSpy.count(), 1);
    QCOMPARE(pluginSpy.at(0).at(0).toString(), cardAbsolute);
    QCOMPARE(pluginSpy.at(0).at(1).toInt(), 1);
    QCOMPARE(pluginSpy.at(0).at(2).toInt(), -1);
    pluginSpy.clear();
    QVERIFY(!layout.showPluginContextMenu(2, -1));
    QVERIFY(!layout.showPluginContextMenu(-1, -1));
    QVERIFY(!layout.showPluginContextMenu(3, -1));
    QVERIFY(!layout.showPluginContextMenu(0, 0));
    QVERIFY(!layout.showPluginContextMenu(1, 0));
    QCOMPARE(pluginSpy.count(), 0);

    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.finishPluginContextMenu(0, -1, folderAbsolute);
    QCOMPARE(layout.rowCount(), 3);
    bool folderRefreshed = false;
    for (const QList<QVariant> &args : dataSpy) {
        if (args.at(0).value<QModelIndex>().row() == 0
            && dataChangedRolesContain(args, DesktopLayout::FolderEntriesRole))
            folderRefreshed = true;
    }
    QVERIFY(folderRefreshed);
    // 目标路径与当前行不匹配时不误删
    layout.finishPluginContextMenu(0, -1, cardAbsolute);
    layout.finishPluginContextMenu(-1, -1, folderAbsolute);
    layout.finishPluginContextMenu(0, 1, folderAbsolute);
    QCOMPARE(layout.rowCount(), 3);

    // 文件被删除：卡片菜单校验拒绝；菜单关闭后移除该文件插件并写盘
    QVERIFY(QFile::remove(cardAbsolute));
    QVERIFY(!layout.showPluginContextMenu(1, -1));
    QCOMPARE(pluginSpy.count(), 0);
    layout.finishPluginContextMenu(1, -1, cardAbsolute);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));
    QJsonArray persisted = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 2);
    for (const QJsonValue &value : persisted) {
        QVERIFY(value.toObject().value(QStringLiteral("pluginId")).toString()
                != QStringLiteral("file"));
    }

    // 文件夹路径被同名普通文件替换：菜单校验拒绝，关闭后按类型不符移除文件夹插件
    QVERIFY(QDir(folderAbsolute).removeRecursively());
    {
        QFile blocker(folderAbsolute);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        QCOMPARE(blocker.write("not-a-dir", 9), 9);
    }
    QVERIFY(!layout.showPluginContextMenu(0, -1));
    QCOMPARE(pluginSpy.count(), 0);
    layout.finishPluginContextMenu(0, -1, folderAbsolute);
    QCOMPARE(layout.rowCount(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("weather"));
    persisted = readRootObject(configPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persisted.size(), 1);

    // 容器子项校验与菜单关闭后的移除/归一化：文件子项删除后容器仍保留；
    // 再删除文件夹子项后容器只剩一个子项，按规则析构为顶层天气
    const QString containerConfigPath = dir.filePath(QStringLiteral("container.json"));
    const QString containerFolderPath = dir.filePath(QStringLiteral("container-folder"));
    QVERIFY(QDir().mkpath(containerFolderPath));
    const QString containerFolderFile =
        QDir(containerFolderPath).filePath(QStringLiteral("inside.txt"));
    QVERIFY(createTestFile(containerFolderFile, 2, QDateTime(QDate(2025, 5, 6), QTime(9, 0))));
    const QString containerFolderAbsolute = QFileInfo(containerFolderPath).absoluteFilePath();
    const QString containerFilePath = dir.filePath(QStringLiteral("container-file.txt"));
    QVERIFY(createTestFile(containerFilePath, 2, QDateTime(QDate(2025, 5, 6), QTime(9, 0))));
    const QString containerFileAbsolute = QFileInfo(containerFilePath).absoluteFilePath();
    QJsonObject fileChild;
    fileChild.insert(QStringLiteral("pluginId"), QStringLiteral("file"));
    fileChild.insert(QStringLiteral("width"), 96.0);
    fileChild.insert(QStringLiteral("height"), 96.0);
    fileChild.insert(QStringLiteral("path"), containerFileAbsolute);
    QJsonObject containerFolderChild;
    containerFolderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    containerFolderChild.insert(QStringLiteral("width"), 180.0);
    containerFolderChild.insert(QStringLiteral("height"), 160.0);
    containerFolderChild.insert(QStringLiteral("path"), containerFolderAbsolute);
    QJsonObject containerWeatherChild;
    containerWeatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    containerWeatherChild.insert(QStringLiteral("width"), 220.0);
    containerWeatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray containerChildren;
    containerChildren.append(fileChild);
    containerChildren.append(containerFolderChild);
    containerChildren.append(containerWeatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), containerChildren);
    QJsonObject containerRoot;
    containerRoot.insert(QStringLiteral("version"), 2);
    containerRoot.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(containerConfigPath, QJsonDocument(containerRoot).toJson()));

    DesktopLayout containerLayout(containerConfigPath, testTemplateDirectory());
    QCOMPARE(containerLayout.rowCount(), 1);
    QVERIFY(containerLayout.data(containerLayout.index(0, 0), DesktopLayout::IsContainerRole)
                .toBool());
    QSignalSpy containerPluginSpy(&containerLayout,
                                  &DesktopLayout::pluginContextMenuRequested);
    QVERIFY(containerLayout.showPluginContextMenu(0, 0));
    QCOMPARE(containerPluginSpy.count(), 1);
    QCOMPARE(containerPluginSpy.at(0).at(0).toString(), containerFileAbsolute);
    QCOMPARE(containerPluginSpy.at(0).at(1).toInt(), 0);
    QCOMPARE(containerPluginSpy.at(0).at(2).toInt(), 0);
    containerPluginSpy.clear();
    QVERIFY(containerLayout.showPluginContextMenu(0, 1));
    QCOMPARE(containerPluginSpy.count(), 1);
    QCOMPARE(containerPluginSpy.at(0).at(0).toString(), containerFolderAbsolute);
    QCOMPARE(containerPluginSpy.at(0).at(2).toInt(), 1);
    containerPluginSpy.clear();
    QVERIFY(!containerLayout.showPluginContextMenu(0, 2));
    QVERIFY(!containerLayout.showPluginContextMenu(0, -1));
    QVERIFY(!containerLayout.showPluginContextMenu(0, 3));
    QVERIFY(!containerLayout.showPluginContextMenu(1, 0));
    QCOMPARE(containerPluginSpy.count(), 0);

    QVERIFY(QFile::remove(containerFileAbsolute));
    QSignalSpy containerDataSpy(&containerLayout, &QAbstractItemModel::dataChanged);
    containerLayout.finishPluginContextMenu(0, 0, containerFileAbsolute);
    QCOMPARE(containerLayout.rowCount(), 1);
    QVERIFY(containerLayout.data(containerLayout.index(0, 0), DesktopLayout::IsContainerRole)
                .toBool());
    QVariantList remainingChildren =
        containerLayout.data(containerLayout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QCOMPARE(remainingChildren.size(), 2);
    QCOMPARE(remainingChildren.at(0).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("folder"));
    QCOMPARE(remainingChildren.at(1).toMap().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
    bool containerRefreshed = false;
    for (const QList<QVariant> &args : containerDataSpy) {
        if (args.at(0).value<QModelIndex>().row() == 0
            && dataChangedRolesContain(args, DesktopLayout::ChildrenRole))
            containerRefreshed = true;
    }
    QVERIFY(containerRefreshed);
    QJsonArray persistedContainer =
        readRootObject(containerConfigPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persistedContainer.size(), 1);
    QCOMPARE(persistedContainer.at(0).toObject().value(QStringLiteral("children")).toArray().size(),
             2);

    QVERIFY(QDir(containerFolderAbsolute).removeRecursively());
    containerLayout.finishPluginContextMenu(0, 0, containerFolderAbsolute);
    QCOMPARE(containerLayout.rowCount(), 1);
    QCOMPARE(containerLayout.data(containerLayout.index(0, 0), DesktopLayout::PluginIdRole)
                 .toString(),
             QStringLiteral("weather"));
    QVERIFY(!containerLayout.data(containerLayout.index(0, 0), DesktopLayout::IsContainerRole)
                 .toBool());
    persistedContainer =
        readRootObject(containerConfigPath).value(QStringLiteral("items")).toArray();
    QCOMPARE(persistedContainer.size(), 1);
    QCOMPARE(persistedContainer.at(0).toObject().value(QStringLiteral("pluginId")).toString(),
             QStringLiteral("weather"));
}

void TestDesktopLayout::folderEntriesContextMenuValidatesAndFilters()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("desktop.json"));
    const QString folderPath = dir.filePath(QStringLiteral("inbox"));
    const QString subDirPath = QDir(folderPath).filePath(QStringLiteral("sub"));
    QVERIFY(QDir().mkpath(subDirPath));
    const QString notePath = QDir(folderPath).filePath(QStringLiteral("note.txt"));
    const QString stalePath = QDir(folderPath).filePath(QStringLiteral("stale.txt"));
    QVERIFY(createTestFile(notePath, 2, QDateTime(QDate(2025, 5, 7), QTime(9, 0))));
    QVERIFY(createTestFile(stalePath, 2, QDateTime(QDate(2025, 5, 7), QTime(9, 0))));
    const QString noteAbsolute = QFileInfo(notePath).absoluteFilePath();
    const QString subAbsolute = QFileInfo(subDirPath).absoluteFilePath();
    const QString staleAbsolute = QFileInfo(stalePath).absoluteFilePath();
    const QString folderAbsolute = QFileInfo(folderPath).absoluteFilePath();

    DesktopLayout layout(configPath, testTemplateDirectory());
    QCOMPARE(layout.dropUrls({QUrl::fromLocalFile(folderPath)}, 120.0, 120.0, 1000.0, 800.0), 1);
    layout.addPlugin(QStringLiteral("weather"));
    QCOMPARE(layout.rowCount(), 2);
    // 先读取一次条目缓存，使随后删除的 stale.txt 仍留在缓存中用于验证过期条目被过滤
    QVERIFY(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList())
                .contains(QStringLiteral("stale.txt")));

    QFile persistedBeforeFile(configPath);
    QVERIFY(persistedBeforeFile.open(QIODevice::ReadOnly));
    const QByteArray persistedBefore = persistedBeforeFile.readAll();
    persistedBeforeFile.close();

    QSignalSpy spy(&layout, &DesktopLayout::folderEntriesContextMenuRequested);
    const QVariantList fileAndFolder = variantPaths(QStringList{noteAbsolute, subAbsolute});
    QVERIFY(layout.showFolderEntriesContextMenu(0, -1, fileAndFolder));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), (QStringList{noteAbsolute, subAbsolute}));
    spy.clear();

    // 重复（含 file:// URL）去重并保持首次出现顺序
    const QString noteUrl = QUrl::fromLocalFile(noteAbsolute).toString();
    QVERIFY(layout.showFolderEntriesContextMenu(
        0, -1, variantPaths(QStringList{noteAbsolute, noteUrl, noteAbsolute})));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{noteAbsolute});
    spy.clear();

    // 外部路径/相对路径/已从磁盘删除的缓存条目全部过滤；混合时仅保留有效条目
    QVERIFY(QFile::remove(staleAbsolute));
    const QString outsidePath = dir.filePath(QStringLiteral("outside.txt"));
    QVERIFY(!layout.showFolderEntriesContextMenu(
        0, -1, variantPaths(QStringList{staleAbsolute, outsidePath, QStringLiteral("relative.txt")})));
    QCOMPARE(spy.count(), 0);
    QVERIFY(layout.showFolderEntriesContextMenu(
        0, -1, variantPaths(QStringList{staleAbsolute, noteAbsolute})));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{noteAbsolute});
    spy.clear();

    // 非法行/子项索引、非文件夹目标、空列表一律拒绝
    QVERIFY(!layout.showFolderEntriesContextMenu(-1, -1, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!layout.showFolderEntriesContextMenu(2, -1, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!layout.showFolderEntriesContextMenu(1, -1, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!layout.showFolderEntriesContextMenu(0, 0, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!layout.showFolderEntriesContextMenu(0, -1, QVariantList()));
    QCOMPARE(spy.count(), 0);

    QFile persistedAfterFile(configPath);
    QVERIFY(persistedAfterFile.open(QIODevice::ReadOnly));
    QCOMPARE(persistedAfterFile.readAll(), persistedBefore);

    // 文件夹折叠后拒绝列表条目菜单；展开后恢复
    const qreal folderX = layout.data(layout.index(0, 0), DesktopLayout::PosXRole).toReal();
    const qreal folderY = layout.data(layout.index(0, 0), DesktopLayout::PosYRole).toReal();
    layout.resizeItem(0, folderX, folderY, 96.0, 96.0, 100.0, 100.0,
                      QStringLiteral("bottomRight"), 1000.0, 800.0, true);
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::TitleBarVisibleRole).toBool());
    layout.setCollapsed(0, true);
    QVERIFY(layout.data(layout.index(0, 0), DesktopLayout::CollapsedRole).toBool());
    QVERIFY(!layout.showFolderEntriesContextMenu(0, -1, variantPaths(QStringList{noteAbsolute})));
    QCOMPARE(spy.count(), 0);
    layout.setCollapsed(0, false);
    QVERIFY(layout.showFolderEntriesContextMenu(0, -1, variantPaths(QStringList{noteAbsolute})));
    QCOMPARE(spy.count(), 1);
    spy.clear();

    // 容器内未折叠文件夹子项支持列表条目菜单；折叠子项/折叠容器/非文件夹子项与顶层容器拒绝
    const QString containerConfigPath = dir.filePath(QStringLiteral("container.json"));
    QJsonObject folderChild;
    folderChild.insert(QStringLiteral("pluginId"), QStringLiteral("folder"));
    folderChild.insert(QStringLiteral("width"), 180.0);
    folderChild.insert(QStringLiteral("height"), 160.0);
    folderChild.insert(QStringLiteral("path"), folderAbsolute);
    QJsonObject weatherChild;
    weatherChild.insert(QStringLiteral("pluginId"), QStringLiteral("weather"));
    weatherChild.insert(QStringLiteral("width"), 220.0);
    weatherChild.insert(QStringLiteral("height"), 144.0);
    QJsonArray children;
    children.append(folderChild);
    children.append(weatherChild);
    QJsonObject containerObject;
    containerObject.insert(QStringLiteral("pluginId"), QStringLiteral("container"));
    containerObject.insert(QStringLiteral("x"), 24.0);
    containerObject.insert(QStringLiteral("y"), 24.0);
    containerObject.insert(QStringLiteral("children"), children);
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("items"), QJsonArray{containerObject});
    QVERIFY(writeDesktopJson(containerConfigPath, QJsonDocument(root).toJson()));

    DesktopLayout containerLayout(containerConfigPath, testTemplateDirectory());
    QCOMPARE(containerLayout.rowCount(), 1);
    QSignalSpy containerSpy(&containerLayout,
                            &DesktopLayout::folderEntriesContextMenuRequested);
    QVERIFY(containerLayout.showFolderEntriesContextMenu(
        0, 0, variantPaths(QStringList{noteAbsolute, subAbsolute})));
    QCOMPARE(containerSpy.count(), 1);
    QCOMPARE(containerSpy.at(0).at(0).toStringList(),
             (QStringList{noteAbsolute, subAbsolute}));
    containerSpy.clear();
    QVERIFY(!containerLayout.showFolderEntriesContextMenu(
        0, 1, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!containerLayout.showFolderEntriesContextMenu(
        0, -1, variantPaths(QStringList{noteAbsolute})));
    QVERIFY(!containerLayout.showFolderEntriesContextMenu(
        0, 2, variantPaths(QStringList{noteAbsolute})));
    containerLayout.setChildCollapsed(0, 0, true);
    QVERIFY(!containerLayout.showFolderEntriesContextMenu(
        0, 0, variantPaths(QStringList{noteAbsolute})));
    containerLayout.setChildCollapsed(0, 0, false);
    containerLayout.setCollapsed(0, true);
    QVERIFY(!containerLayout.showFolderEntriesContextMenu(
        0, 0, variantPaths(QStringList{noteAbsolute})));
    QCOMPARE(containerSpy.count(), 0);
}

QTEST_MAIN(TestDesktopLayout)
#include "tst_desktoplayout.moc"
