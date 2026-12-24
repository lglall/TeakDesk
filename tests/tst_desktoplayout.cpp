#include <QAbstractItemModel>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtNumeric>
#include <QtTest>

#include "DesktopLayout.h"
#include "DesktopPlacement.h"
#include "DesktopResize.h"
#include "DesktopSnap.h"

namespace {

QString testPluginDirectory()
{
    return QStringLiteral(TEAKDESK_TEST_PLUGIN_DIR);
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
    void collapseTopLevelPersists();
    void collapseContainerAndChildren();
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
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testPluginDirectory());
    const QVariantList plugins = layout.availablePlugins();
    QCOMPARE(plugins.size(), 4);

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

    const QVariantMap file = plugins.at(1).toMap();
    QCOMPARE(file.value(QStringLiteral("pluginId")).toString(), QStringLiteral("file"));
    QCOMPARE(file.value(QStringLiteral("width")).toReal(), 96.0);
    QCOMPARE(file.value(QStringLiteral("height")).toReal(), 96.0);
    QVERIFY(!file.value(QStringLiteral("resizable")).toBool());

    const QVariantMap folder = plugins.at(2).toMap();
    QCOMPARE(folder.value(QStringLiteral("pluginId")).toString(), QStringLiteral("folder"));
    QCOMPARE(folder.value(QStringLiteral("width")).toReal(), 96.0);
    QCOMPARE(folder.value(QStringLiteral("height")).toReal(), 96.0);
    QVERIFY(!folder.value(QStringLiteral("resizable")).toBool());

    const QVariantMap weather = plugins.at(3).toMap();
    QCOMPARE(weather.value(QStringLiteral("pluginId")).toString(), QStringLiteral("weather"));
    QCOMPARE(weather.value(QStringLiteral("width")).toReal(), 220.0);
    QCOMPARE(weather.value(QStringLiteral("height")).toReal(), 144.0);
    QVERIFY(weather.value(QStringLiteral("resizable")).toBool());
    QCOMPARE(weather.value(QStringLiteral("minWidth")).toReal(), 180.0);
    QCOMPARE(weather.value(QStringLiteral("minHeight")).toReal(), 120.0);

    for (const QVariant &entry : plugins)
        QVERIFY(entry.toMap().value(QStringLiteral("pluginId")).toString()
                != QStringLiteral("container"));

    // 仅扫描清单不应加载任何动态库；容器不可手动添加
    QVERIFY(layout.loadedPluginIds().isEmpty());
    layout.addPlugin(QStringLiteral("container"));
    QCOMPARE(layout.rowCount(), 0);
    QVERIFY(layout.loadedPluginIds().isEmpty());
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("desktop.json"))));
}

void TestDesktopLayout::addAndMoveItems()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testPluginDirectory());
    QCOMPARE(layout.rowCount(), 0);

    layout.addPlugin(QStringLiteral("clock"));
    layout.addPlugin(QStringLiteral("file"));
    layout.addPlugin(QStringLiteral("bogus"));
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.loadedPluginIds().size(), 2);
    QVERIFY(layout.loadedPluginIds().contains(QStringLiteral("clock")));
    QVERIFY(layout.loadedPluginIds().contains(QStringLiteral("file")));
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("weather")));

    const QModelIndex first = layout.index(0, 0);
    QCOMPARE(layout.data(first, DesktopLayout::PluginIdRole).toString(), QStringLiteral("clock"));
    QCOMPARE(layout.data(first, DesktopLayout::PluginNameRole).toString(), QStringLiteral("Clock"));
    QCOMPARE(layout.data(first, DesktopLayout::ItemWidthRole).toReal(), 188.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemHeightRole).toReal(), 120.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(first, DesktopLayout::ResizableRole).toBool(), true);
    QCOMPARE(layout.data(first, DesktopLayout::WidgetSourceRole).toUrl().toString(),
             QStringLiteral("qrc:/teakdesk-plugins/clock/ClockWidget.qml"));

    const QModelIndex second = layout.index(1, 0);
    QCOMPARE(layout.data(second, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(layout.data(second, DesktopLayout::PosXRole).toReal(), 272.0);
    QCOMPARE(layout.data(second, DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(layout.data(second, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(second, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    QCOMPARE(layout.data(second, DesktopLayout::ResizableRole).toBool(), false);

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
    DesktopLayout layout(path, testPluginDirectory());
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
    DesktopLayout layout(path, testPluginDirectory());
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
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testPluginDirectory());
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
    DesktopLayout layout(path, testPluginDirectory());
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
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("container")));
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
    DesktopLayout layout(path, testPluginDirectory());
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
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("container")));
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
    DesktopLayout layout(path, testPluginDirectory());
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
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("container")));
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
    DesktopLayout layout(path, testPluginDirectory());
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
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("container")));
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
    DesktopLayout layout(path, testPluginDirectory());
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
        DesktopLayout layout(path, testPluginDirectory());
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
        QCOMPARE(layout.data(container, DesktopLayout::WidgetSourceRole).toUrl().toString(),
                 QStringLiteral("qrc:/teakdesk-plugins/container/ContainerWidget.qml"));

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

        const QList<QString> loaded = layout.loadedPluginIds();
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

    DesktopLayout reloaded(path, testPluginDirectory());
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
    QVERIFY(reloaded.loadedPluginIds().contains(QStringLiteral("container")));
}

void TestDesktopLayout::createdContainerDoesNotAbsorbOtherPlugins()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    DesktopLayout layout(path, testPluginDirectory());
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

    DesktopLayout layout(path, testPluginDirectory());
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

    DesktopLayout layout(path, testPluginDirectory());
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

    DesktopLayout reloaded(path, testPluginDirectory());
    QCOMPARE(reloaded.rowCount(), 3);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PosXRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(reloaded.index(0, 0), DesktopLayout::PosYRole).toReal(), 24.0);
    QCOMPARE(reloaded.data(reloaded.index(2, 0), DesktopLayout::PosXRole).toReal(), 704.0);
    QCOMPARE(reloaded.data(reloaded.index(2, 0), DesktopLayout::PosYRole).toReal(), 440.0);
    QVERIFY(!reloaded.loadedPluginIds().contains(QStringLiteral("container")));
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

    DesktopLayout layout(path, testPluginDirectory());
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
    QVERIFY(!layout.loadedPluginIds().contains(QStringLiteral("container")));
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

    DesktopLayout layout(path, testPluginDirectory());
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
    DesktopLayout nested(nestedPath, testPluginDirectory());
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
    DesktopLayout layout(path, testPluginDirectory());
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

    DesktopLayout layout(path, testPluginDirectory());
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

    const QList<QString> loaded = layout.loadedPluginIds();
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
        DesktopLayout layout(path, testPluginDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.moveItem(1, 300.0, 200.0, true);
    }

    DesktopLayout reloaded(path, testPluginDirectory());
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
    QCOMPARE(reloaded.loadedPluginIds().size(), 2);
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

    DesktopLayout layout(path, testPluginDirectory());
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

    // 固定插件忽略持久化尺寸
    const QModelIndex fixedFile = layout.index(3, 0);
    QCOMPARE(layout.data(fixedFile, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(fixedFile, DesktopLayout::ItemHeightRole).toReal(), 96.0);

    const QModelIndex fixedFolder = layout.index(4, 0);
    QCOMPARE(layout.data(fixedFolder, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(fixedFolder, DesktopLayout::ItemHeightRole).toReal(), 96.0);

    QCOMPARE(layout.loadedPluginIds().size(), 4);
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

    DesktopLayout layout(path, testPluginDirectory());
    QCOMPARE(layout.rowCount(), 1);
    const QModelIndex first = layout.index(0, 0);
    QCOMPARE(layout.data(first, DesktopLayout::PluginIdRole).toString(), QStringLiteral("file"));
    QCOMPARE(layout.data(first, DesktopLayout::PosXRole).toReal(), 50.0);
    QCOMPARE(layout.data(first, DesktopLayout::PosYRole).toReal(), 60.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemWidthRole).toReal(), 96.0);
    QCOMPARE(layout.data(first, DesktopLayout::ItemHeightRole).toReal(), 96.0);
    QCOMPARE(layout.loadedPluginIds().size(), 1);
    QVERIFY(layout.loadedPluginIds().contains(QStringLiteral("file")));

    const QString brokenPath = dir.filePath(QStringLiteral("broken.json"));
    QFile broken(brokenPath);
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not json");
    broken.close();
    DesktopLayout brokenLayout(brokenPath, testPluginDirectory());
    QCOMPARE(brokenLayout.rowCount(), 0);
    QVERIFY(brokenLayout.loadedPluginIds().isEmpty());
}

void TestDesktopLayout::snapPositionExcludesSelf()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testPluginDirectory());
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

void TestDesktopLayout::collapseTopLevelPersists()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    {
        DesktopLayout layout(path, testPluginDirectory());
        layout.addPlugin(QStringLiteral("file"));
        layout.addPlugin(QStringLiteral("weather"));
        layout.moveItem(0, 24.0, 24.0, false);
        layout.moveItem(1, 300.0, 24.0, false);
        layout.commitItemPosition(1);

        QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(0, true);
        QCOMPARE(dataSpy.count(), 1);
        const QModelIndex file = layout.index(0, 0);
        QVERIFY(layout.data(file, DesktopLayout::CollapsedRole).toBool());
        QCOMPARE(layout.data(file, DesktopLayout::ItemWidthRole).toReal(), 96.0);
        QCOMPARE(layout.data(file, DesktopLayout::ItemHeightRole).toReal(), 24.0);
        const QJsonObject persisted = readFirstItem(path);
        QVERIFY(persisted.value(QStringLiteral("collapsed")).toBool());
        QCOMPARE(persisted.value(QStringLiteral("height")).toDouble(), 96.0);
        QCOMPARE(persisted.value(QStringLiteral("width")).toDouble(), 96.0);

        QSignalSpy noopSpy(&layout, &QAbstractItemModel::dataChanged);
        layout.setCollapsed(0, true);
        QCOMPARE(noopSpy.count(), 0);

        layout.setCollapsed(1, true);
        QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::ItemHeightRole).toReal(), 24.0);
        const QVariantMap blocked = layout.resizeItem(1, 300.0, 24.0, 220.0, 144.0, 40.0, 40.0,
                                                      QStringLiteral("bottomRight"), 1000.0, 800.0,
                                                      false);
        QCOMPARE(blocked.value(QStringLiteral("width")).toReal(), 220.0);
        QCOMPARE(blocked.value(QStringLiteral("height")).toReal(), 24.0);

        layout.setCollapsed(0, false);
        QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 96.0);
        QVERIFY(!layout.data(layout.index(0, 0), DesktopLayout::CollapsedRole).toBool());
        QVERIFY(!readFirstItem(path).contains(QStringLiteral("collapsed")));
    }

    DesktopLayout reloaded(path, testPluginDirectory());
    const QModelIndex weather = reloaded.index(1, 0);
    QVERIFY(reloaded.data(weather, DesktopLayout::CollapsedRole).toBool());
    QCOMPARE(reloaded.data(weather, DesktopLayout::ItemHeightRole).toReal(), 24.0);
    const QJsonObject reloadedWeather =
        readRootObject(path).value(QStringLiteral("items")).toArray().at(1).toObject();
    QVERIFY(reloadedWeather.value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(reloadedWeather.value(QStringLiteral("width")).toDouble(), 220.0);
    QCOMPARE(reloadedWeather.value(QStringLiteral("height")).toDouble(), 144.0);
}

void TestDesktopLayout::collapseContainerAndChildren()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("desktop.json"));
    QVERIFY(writeDesktopJson(
        path,
        R"({"version":2,"items":[
            {"pluginId":"container","x":24,"y":24,"children":[
                {"pluginId":"file"},{"pluginId":"file"}
            ]}
        ]})"));
    DesktopLayout layout(path, testPluginDirectory());
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);

    QSignalSpy childSpy(&layout, &QAbstractItemModel::dataChanged);
    layout.setChildCollapsed(0, 0, true);
    QCOMPARE(childSpy.count(), 1);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);
    QVariantList children = layout.data(layout.index(0, 0), DesktopLayout::ChildrenRole).toList();
    QVERIFY(children.at(0).toMap().value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(children.at(0).toMap().value(QStringLiteral("height")).toReal(), 24.0);
    QCOMPARE(children.at(1).toMap().value(QStringLiteral("height")).toReal(), 96.0);
    QVERIFY(readFirstChild(path).value(QStringLiteral("collapsed")).toBool());
    QCOMPARE(readFirstChild(path).value(QStringLiteral("height")).toDouble(), 96.0);
    QCOMPARE(readFirstChild(path).value(QStringLiteral("width")).toDouble(), 96.0);

    layout.setChildCollapsed(0, 1, true);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 64.0);

    layout.setCollapsed(0, true);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 24.0);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemWidthRole).toReal(), 216.0);
    QVERIFY(readFirstItem(path).value(QStringLiteral("collapsed")).toBool());

    // 折叠容器有效高度仅 24px：放在其下 8px 间隔处的插件不被吸收
    layout.addPlugin(QStringLiteral("file"));
    layout.moveItem(1, 24.0, 56.0, false);
    layout.finishItemDrop(1, 1000.0, 800.0);
    QCOMPARE(layout.rowCount(), 2);
    QCOMPARE(layout.data(layout.index(1, 0), DesktopLayout::PluginIdRole).toString(),
             QStringLiteral("file"));

    layout.setCollapsed(0, false);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 64.0);
    layout.setChildCollapsed(0, 0, false);
    layout.setChildCollapsed(0, 1, false);
    QCOMPARE(layout.data(layout.index(0, 0), DesktopLayout::ItemHeightRole).toReal(), 136.0);
}

void TestDesktopLayout::retranslateNotifies()
{
    QTemporaryDir dir;
    DesktopLayout layout(dir.filePath(QStringLiteral("desktop.json")), testPluginDirectory());
    layout.addPlugin(QStringLiteral("clock"));

    QSignalSpy dataSpy(&layout, &QAbstractItemModel::dataChanged);
    QSignalSpy pluginsSpy(&layout, &DesktopLayout::availablePluginsChanged);
    layout.retranslate();
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(pluginsSpy.count(), 1);

    DesktopLayout emptyLayout(dir.filePath(QStringLiteral("empty.json")), testPluginDirectory());
    QSignalSpy emptyDataSpy(&emptyLayout, &QAbstractItemModel::dataChanged);
    emptyLayout.retranslate();
    QCOMPARE(emptyDataSpy.count(), 0);
    QCOMPARE(pluginsSpy.count(), 1);
}

QTEST_GUILESS_MAIN(TestDesktopLayout)
#include "tst_desktoplayout.moc"
