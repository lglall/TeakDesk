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
             QStringLiteral("Placeholder for a clock widget."));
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
    QVERIFY(unchanged.value(QStringLiteral("extensions")).toString().isEmpty());
    QVERIFY(!unchanged.value(QStringLiteral("recursive")).toBool());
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
             (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("sub"),
                          QStringLiteral("extra.png")}));
    QCOMPARE(layout.folderSettingsData(0, 0).value(QStringLiteral("extensions")).toString(),
             QStringLiteral("png"));
    QVERIFY(layout.folderSettingsData(0, 0).value(QStringLiteral("recursive")).toBool());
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
                 (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("sub"),
                              QStringLiteral("extra.png")}));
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
             (QStringList{QStringLiteral("beta.PNG"), QStringLiteral("sub"),
                          QStringLiteral("extra.png")}));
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

    // 多目录按配置顺序合并：先 rootA（子文件夹条目始终显示）再 rootB，非递归不展示子目录内容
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
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("sub"), QStringLiteral("z.txt"),
                          QStringLiteral("c.txt")}));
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

    // 勾选递归：各目录按深度优先遍历，子文件夹与其内匹配文件紧随其父目录出现
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteA, absoluteB}},
                {QStringLiteral("extensions"), QStringLiteral("txt")},
                {QStringLiteral("recursive"), true}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("sub"),
                          QStringLiteral("deep"), QStringLiteral("deep.txt"),
                          QStringLiteral("note.txt"), QStringLiteral("z.txt"),
                          QStringLiteral("c.txt")}));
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
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("sub"),
                          QStringLiteral("deep"), QStringLiteral("deep.txt"),
                          QStringLiteral("note.txt"), QStringLiteral("z.txt")}));

    // 调整目录顺序切换主目录：名称与图标随主目录更新，条目按 rootB 在前合并
    result = layout.applyFolderSettings(
        0, -1, {{QStringLiteral("paths"), QVariantList{absoluteB, absoluteA}},
                {QStringLiteral("extensions"), QStringLiteral("png, txt")},
                {QStringLiteral("recursive"), false}});
    QVERIFY(result.value(QStringLiteral("ok")).toBool());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::PluginNameRole).toString(),
             QStringLiteral("rootB"));
    QCOMPARE(entryNames(layout.data(layout.index(0, 0), DesktopLayout::FolderEntriesRole).toList()),
             (QStringList{QStringLiteral("b.png"), QStringLiteral("c.txt"),
                          QStringLiteral("a.txt"), QStringLiteral("sub"),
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
    QCOMPARE(entryNames(
                 legacyLayout.data(legacyLayout.index(0, 0), DesktopLayout::FolderEntriesRole)
                     .toList()),
             (QStringList{QStringLiteral("a.txt"), QStringLiteral("sub"),
                          QStringLiteral("z.txt")}));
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

QTEST_MAIN(TestDesktopLayout)
#include "tst_desktoplayout.moc"
