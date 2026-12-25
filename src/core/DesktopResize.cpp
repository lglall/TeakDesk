#include "DesktopResize.h"

namespace {

// 综合插件最小/最大尺寸与可用空间夹取目标尺寸；maxSize 为 0 表示不设插件内上限
qreal constrainedSize(qreal desired, qreal spaceLimit, qreal minSize, qreal maxSize)
{
    const qreal lower = qMax<qreal>(0.0, minSize);
    qreal upper = qMax<qreal>(0.0, spaceLimit);
    if (maxSize > 0.0)
        upper = qMin(upper, maxSize);
    if (upper < lower)
        upper = lower;
    return qBound(lower, desired, upper);
}

} // namespace

namespace DesktopResize {

Edges edgesFromHandle(const QString &handle)
{
    // 热区名称与 QML DesktopResizeHandle 的 handle 字符串一一对应
    if (handle == QLatin1String("left"))
        return Edges{true, false, false, false};
    if (handle == QLatin1String("right"))
        return Edges{false, true, false, false};
    if (handle == QLatin1String("top"))
        return Edges{false, false, true, false};
    if (handle == QLatin1String("bottom"))
        return Edges{false, false, false, true};
    if (handle == QLatin1String("topLeft"))
        return Edges{true, false, true, false};
    if (handle == QLatin1String("topRight"))
        return Edges{false, true, true, false};
    if (handle == QLatin1String("bottomLeft"))
        return Edges{true, false, false, true};
    if (handle == QLatin1String("bottomRight"))
        return Edges{false, true, false, true};
    return {};
}

Result resize(const QRectF &start, qreal dx, qreal dy, const Edges &edges,
              const Constraints &constraints, const QSizeF &viewport, qreal margin)
{
    // 拖左/上边时保持右/下边固定：先算受限宽度/高度，再反推左上坐标
    const qreal inset = qMax<qreal>(0.0, margin);
    const qreal viewportWidth = qMax<qreal>(0.0, viewport.width());
    const qreal viewportHeight = qMax<qreal>(0.0, viewport.height());

    qreal x = start.x();
    qreal width = start.width();
    if (edges.left) {
        const qreal fixedRight = start.right();
        const qreal space = fixedRight - inset;
        width = constrainedSize(start.width() - dx, space, constraints.minWidth,
                                constraints.maxWidth);
        x = fixedRight - width;
    } else if (edges.right) {
        const qreal fixedLeft = start.left();
        const qreal space = viewportWidth - inset - fixedLeft;
        width = constrainedSize(start.width() + dx, space, constraints.minWidth,
                                constraints.maxWidth);
    }

    qreal y = start.y();
    qreal height = start.height();
    if (edges.top) {
        const qreal fixedBottom = start.bottom();
        const qreal space = fixedBottom - inset;
        height = constrainedSize(start.height() - dy, space, constraints.minHeight,
                                 constraints.maxHeight);
        y = fixedBottom - height;
    } else if (edges.bottom) {
        const qreal fixedTop = start.top();
        const qreal space = viewportHeight - inset - fixedTop;
        height = constrainedSize(start.height() + dy, space, constraints.minHeight,
                                 constraints.maxHeight);
    }

    return Result{QRectF(x, y, width, height)};
}

} // namespace DesktopResize
