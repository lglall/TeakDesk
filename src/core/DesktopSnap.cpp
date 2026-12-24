#include "DesktopSnap.h"

#include <QPair>

namespace {

struct AxisSnap {
    qreal delta = 0.0;
    bool snapped = false;
};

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
