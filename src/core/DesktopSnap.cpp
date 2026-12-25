#include "DesktopSnap.h"

#include <QPair>

namespace {

struct AxisSnap {
    qreal delta = 0.0;
    bool snapped = false;
};

// 单轴吸附：在阈值内寻找与相邻组件左/中/右或视口边界最近的吸附线，边对边吸附会额外留出 gap
AxisSnap snapAxis(qreal position, qreal size, qreal viewportSize,
                  const QList<QPair<qreal, qreal>> &otherSpans, qreal threshold, qreal gap)
{
    const qreal limit = qMax<qreal>(0.0, threshold);
    const qreal inset = qMax<qreal>(0.0, gap);
    const qreal movingLeft = position;
    const qreal movingCenter = position + size / 2.0;
    const qreal movingRight = position + size;
    qreal bestDelta = limit + 1.0;
    bool snapped = false;

    const auto consider = [&](qreal source, qreal target) {
        const qreal delta = target - source;
        if (qAbs(delta) <= limit && qAbs(delta) < qAbs(bestDelta)) {
            bestDelta = delta;
            snapped = true;
        }
    };

    for (const auto &span : otherSpans) {
        const qreal otherLeft = span.first;
        const qreal otherCenter = otherLeft + span.second / 2.0;
        const qreal otherRight = otherLeft + span.second;

        // 边对边：移动边与对方边保持 gap 间距（左贴右/右贴左等）
        consider(movingLeft, otherLeft);
        consider(movingLeft, otherCenter);
        consider(movingLeft, otherRight + inset);
        consider(movingCenter, otherLeft);
        consider(movingCenter, otherCenter);
        consider(movingCenter, otherRight);
        consider(movingRight, otherLeft - inset);
        consider(movingRight, otherCenter);
        consider(movingRight, otherRight);
    }

    // 桌面边界：左/右留 gap，水平中线精确对齐
    consider(movingLeft, inset);
    consider(movingCenter, viewportSize / 2.0);
    consider(movingRight, viewportSize - inset);

    AxisSnap result;
    result.snapped = snapped;
    result.delta = snapped ? bestDelta : 0.0;
    return result;
}

} // namespace

namespace DesktopSnap {

Result snap(const QRectF &moving, const QList<QRectF> &others, const QSizeF &viewport,
            qreal threshold, qreal gap)
{
    // 分别计算 X/Y 吸附偏移，最后统一夹取到视口内，保证不越过 8px 安全边距
    QList<QPair<qreal, qreal>> xSpans;
    QList<QPair<qreal, qreal>> ySpans;
    xSpans.reserve(others.size());
    ySpans.reserve(others.size());
    for (const QRectF &rect : others) {
        xSpans.append({rect.x(), rect.width()});
        ySpans.append({rect.y(), rect.height()});
    }

    const AxisSnap xSnap =
        snapAxis(moving.x(), moving.width(), viewport.width(), xSpans, threshold, gap);
    const AxisSnap ySnap =
        snapAxis(moving.y(), moving.height(), viewport.height(), ySpans, threshold, gap);

    const qreal inset = qMax<qreal>(0.0, gap);
    const qreal maxX = qMax<qreal>(inset, viewport.width() - moving.width() - inset);
    const qreal maxY = qMax<qreal>(inset, viewport.height() - moving.height() - inset);
    const qreal x = qBound<qreal>(inset, moving.x() + xSnap.delta, maxX);
    const qreal y = qBound<qreal>(inset, moving.y() + ySnap.delta, maxY);

    Result result;
    result.position = QPointF(x, y);
    result.snappedX = xSnap.snapped;
    result.snappedY = ySnap.snapped;
    return result;
}

} // namespace DesktopSnap
