#include "DesktopPlacement.h"

#include <QtNumeric>

namespace {

// 判断两矩形在给定间距下是否已完全分离；带 0.01 容差吸收浮点误差
bool separated(const QRectF &a, const QRectF &b, qreal gap)
{
    const qreal epsilon = 0.01;
    return a.right() + gap <= b.left() + epsilon || a.left() >= b.right() + gap - epsilon
           || a.bottom() + gap <= b.top() + epsilon || a.top() >= b.bottom() + gap - epsilon;
}

} // namespace

namespace DesktopPlacement {

Overlap overlap(const QRectF &a, const QRectF &b)
{
    if (!a.isValid() || !b.isValid())
        return {};
    // 重叠深度取横纵交集较小值：决定两个组件“压进去”了多少
    const qreal width = qMin(a.right(), b.right()) - qMax(a.left(), b.left());
    const qreal height = qMin(a.bottom(), b.bottom()) - qMax(a.top(), b.top());
    const qreal epsilon = 0.01;
    Overlap result;
    if (width > epsilon && height > epsilon) {
        result.width = width;
        result.height = height;
    }
    return result;
}

bool isSlightOverlap(const Overlap &overlap, qreal threshold)
{
    return overlap.intersects() && overlap.depth() <= threshold + 0.01;
}

bool isDeepOverlap(const Overlap &overlap, qreal threshold)
{
    return overlap.intersects() && overlap.depth() > threshold + 0.01;
}

QRectF clampToViewport(const QRectF &rect, const QSizeF &viewport, qreal margin)
{
    // 视口过小时优先保证左上边距，避免上限小于下限导致组件被挤出
    const qreal inset = qMax<qreal>(0.0, margin);
    const qreal maxX = qMax<qreal>(inset, viewport.width() - rect.width() - inset);
    const qreal maxY = qMax<qreal>(inset, viewport.height() - rect.height() - inset);
    return QRectF(qBound<qreal>(inset, rect.x(), maxX), qBound<qreal>(inset, rect.y(), maxY),
                  rect.width(), rect.height());
}

QRectF pushApart(const QRectF &moving, const QRectF &other, const QSizeF &viewport, qreal gap,
                 qreal margin)
{
    if (!overlap(moving, other).intersects())
        return clampToViewport(moving, viewport, margin);

    const qreal effectiveGap = qMax<qreal>(0.0, gap);
    const Overlap penetration = overlap(moving, other);
    // 沿穿透较浅的轴弹开，移动距离最小，视觉上更接近用户松手位置
    const bool horizontalFirst = penetration.width <= penetration.height;

    const auto horizontalCandidates = [&]() {
        const bool preferRight = moving.center().x() >= other.center().x();
        const qreal rightX = other.right() + effectiveGap;
        const qreal leftX = other.left() - effectiveGap - moving.width();
        return preferRight ? QList<qreal>{rightX, leftX} : QList<qreal>{leftX, rightX};
    };
    const auto verticalCandidates = [&]() {
        const bool preferDown = moving.center().y() >= other.center().y();
        const qreal downY = other.bottom() + effectiveGap;
        const qreal upY = other.top() - effectiveGap - moving.height();
        return preferDown ? QList<qreal>{downY, upY} : QList<qreal>{upY, downY};
    };

    // 先尝试靠近原位置的一侧；若被视口夹取后仍重叠，再换另一侧，最后退回夹取结果
    QRectF fallback = moving;
    const auto tryHorizontal = [&]() -> bool {
        for (qreal x : horizontalCandidates()) {
            const QRectF candidate =
                clampToViewport(QRectF(x, moving.y(), moving.width(), moving.height()), viewport,
                                margin);
            fallback = candidate;
            if (separated(candidate, other, effectiveGap))
                return true;
        }
        return false;
    };
    const auto tryVertical = [&]() -> bool {
        for (qreal y : verticalCandidates()) {
            const QRectF candidate =
                clampToViewport(QRectF(moving.x(), y, moving.width(), moving.height()), viewport,
                                margin);
            fallback = candidate;
            if (separated(candidate, other, effectiveGap))
                return true;
        }
        return false;
    };

    if (horizontalFirst ? (tryHorizontal() || tryVertical()) : (tryVertical() || tryHorizontal()))
        return fallback;
    return fallback;
}

QRectF pushOutOfAll(const QRectF &moving, const QList<QRectF> &others, const QSizeF &viewport,
                    qreal gap, qreal margin)
{
    // 逐个把移动项推离重叠项；多轮迭代处理推离后撞到下一项的情况，上限防止病态布局死循环
    QRectF current = clampToViewport(moving, viewport, margin);
    const int maxPasses = qMax(4, static_cast<int>(others.size()) * 3 + 2);
    for (int pass = 0; pass < maxPasses; ++pass) {
        bool pushed = false;
        for (const QRectF &other : others) {
            if (!overlap(current, other).intersects())
                continue;
            const QRectF next = pushApart(current, other, viewport, gap, margin);
            if (next != current) {
                current = next;
                pushed = true;
            }
            break;
        }
        if (!pushed)
            break;
    }
    return current;
}

FlowResult flowLayout(const QList<QSizeF> &sizes, qreal width, qreal top, qreal padding,
                      qreal gap)
{
    // 容器自动换行：按固定宽度从左到右排布，放不下则换行；height 含上下内边距
    FlowResult result;
    if (sizes.isEmpty()) {
        result.height = top + padding;
        return result;
    }

    const qreal contentWidth = qMax<qreal>(0.0, width - padding * 2.0);
    const qreal maxRight = padding + contentWidth;
    qreal x = padding;
    qreal y = top;
    qreal rowHeight = 0.0;
    bool rowEmpty = true;

    for (const QSizeF &size : sizes) {
        const qreal itemWidth = qMax<qreal>(0.0, size.width());
        const qreal itemHeight = qMax<qreal>(0.0, size.height());
        if (!rowEmpty && x + itemWidth > maxRight + 0.01) {
            y += rowHeight + gap;
            x = padding;
            rowHeight = 0.0;
            rowEmpty = true;
        }
        result.positions.append(QPointF(x, y));
        x += itemWidth + gap;
        rowHeight = qMax(rowHeight, itemHeight);
        rowEmpty = false;
    }

    result.height = y + rowHeight + padding;
    return result;
}

} // namespace DesktopPlacement
