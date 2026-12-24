#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSizeF>

namespace DesktopPlacement {

inline constexpr qreal kOverlapThreshold = 24.0;
inline constexpr qreal kGap = 8.0;
inline constexpr qreal kMargin = 8.0;

struct Overlap {
    qreal width = 0.0;
    qreal height = 0.0;

    bool intersects() const { return width > 0.0 && height > 0.0; }
    qreal depth() const { return intersects() ? qMin(width, height) : 0.0; }
};

Overlap overlap(const QRectF &a, const QRectF &b);
bool isSlightOverlap(const Overlap &overlap, qreal threshold = kOverlapThreshold);
bool isDeepOverlap(const Overlap &overlap, qreal threshold = kOverlapThreshold);

QRectF clampToViewport(const QRectF &rect, const QSizeF &viewport, qreal margin = kMargin);
QRectF pushApart(const QRectF &moving, const QRectF &other, const QSizeF &viewport,
                 qreal gap = kGap, qreal margin = kMargin);
QRectF pushOutOfAll(const QRectF &moving, const QList<QRectF> &others, const QSizeF &viewport,
                    qreal gap = kGap, qreal margin = kMargin);

struct FlowResult {
    QList<QPointF> positions;
    qreal height = 0.0;
};

FlowResult flowLayout(const QList<QSizeF> &sizes, qreal width, qreal top, qreal padding,
                      qreal gap);

} // namespace DesktopPlacement
