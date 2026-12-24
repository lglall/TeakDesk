#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSizeF>

namespace DesktopSnap {

inline constexpr qreal kThreshold = 8.0;
inline constexpr qreal kGap = 8.0;

struct Result {
    QPointF position;
    bool snappedX = false;
    bool snappedY = false;
};

Result snap(const QRectF &moving, const QList<QRectF> &others, const QSizeF &viewport,
            qreal threshold = kThreshold, qreal gap = kGap);

} // namespace DesktopSnap
