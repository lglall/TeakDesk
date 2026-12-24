#pragma once

#include <QRectF>
#include <QSizeF>
#include <QString>

namespace DesktopResize {

struct Edges {
    bool left = false;
    bool right = false;
    bool top = false;
    bool bottom = false;
};

struct Constraints {
    qreal minWidth = 0.0;
    qreal minHeight = 0.0;
    qreal maxWidth = 0.0;
    qreal maxHeight = 0.0;
};

struct Result {
    QRectF rect;
};

Edges edgesFromHandle(const QString &handle);

Result resize(const QRectF &start, qreal dx, qreal dy, const Edges &edges,
              const Constraints &constraints, const QSizeF &viewport, qreal margin = 0.0);

} // namespace DesktopResize
