#include "FileIconProvider.h"

#include <QByteArray>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QSize>
#include <QString>

namespace {

// 限制系统图标光栅尺寸：太小不清晰，太大浪费内存
constexpr int kDefaultIconSize = 64;
constexpr int kMinIconSize = 16;
constexpr int kMaxIconSize = 128;
// 无 alpha 或 alpha 极低的像素视为透明留白；阈值略大于 0 以忽略边缘抗锯齿噪点
constexpr int kTransparentThreshold = 8;
// jumbo 图源有效内容过小时回退的 EXTRA_LARGE 请求尺寸（48px 对应 Windows 大图标）
constexpr int kExtraLargeRequestSide = 48;

int resolveIconSide(const QSize &requestedSize)
{
    const int requested = requestedSize.width() > 0 ? requestedSize.width()
                                                    : requestedSize.height();
    if (requested <= 0)
        return kDefaultIconSize;
    return qBound(kMinIconSize, requested, kMaxIconSize);
}

QImage cropOpaqueContent(const QPixmap &pixmap)
{
    if (pixmap.isNull())
        return {};
    QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    image.setDevicePixelRatio(1.0);

    int minX = image.width();
    int minY = image.height();
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) > kTransparentThreshold) {
                minX = qMin(minX, x);
                minY = qMin(minY, y);
                maxX = qMax(maxX, x);
                maxY = qMax(maxY, y);
            }
        }
    }
    if (maxX < minX || maxY < minY)
        return {};
    QImage cropped = image.copy(minX, minY, maxX - minX + 1, maxY - minY + 1);
    cropped.setDevicePixelRatio(1.0);
    return cropped;
}

// 将有效图标内容等比缩放并居中到统一方形透明画布，保证不同文件类型视觉尺寸一致
QPixmap fitToSquare(const QImage &content, int side)
{
    QImage canvas(side, side, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QSize target = content.size();
    target.scale(QSize(side, side), Qt::KeepAspectRatio);
    const QRect targetRect((side - target.width()) / 2, (side - target.height()) / 2,
                           target.width(), target.height());
    painter.drawImage(targetRect, content);
    painter.end();
    return QPixmap::fromImage(canvas);
}

QPixmap extractIconPixmap(const QIcon &icon, int side)
{
    if (icon.isNull())
        return {};

    // 显式 DPR=1.0：不让系统缩放放大请求尺寸，图标光栅尺寸完全由本函数控制
    const int requestSide = qMax(side, kExtraLargeRequestSide);
    QImage content = cropOpaqueContent(icon.pixmap(QSize(requestSide, requestSide), 1.0));

    // 部分文件类型的 jumbo（256px）图源只有很小的有效内容并带大量透明留白（直接使用会显得图标极小），
    // 此时回退请求 48px EXTRA_LARGE 图源，取有效内容更大者，避免把低清内容过度放大
    if (side > kExtraLargeRequestSide
        && qMax(content.width(), content.height()) < side * 3 / 4) {
        const QImage extraLarge = cropOpaqueContent(
            icon.pixmap(QSize(kExtraLargeRequestSide, kExtraLargeRequestSide), 1.0));
        if (extraLarge.width() * extraLarge.height() > content.width() * content.height())
            content = extraLarge;
    }

    if (content.isNull()) {
        const QPixmap fallback = icon.pixmap(QSize(side, side), 1.0);
        if (fallback.isNull())
            return {};
        content = fallback.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        content.setDevicePixelRatio(1.0);
    }
    return fitToSquare(content, side);
}

} // namespace

FileIconProvider::FileIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

FileIconProvider::~FileIconProvider() = default;

QPixmap FileIconProvider::requestPixmap(const QString &id, QSize *size,
                                        const QSize &requestedSize)
{
    if (size)
        *size = QSize();

    // 延迟构造系统图标提供者：未出现文件/文件夹插件时不承担其初始化成本
    if (!m_provider)
        m_provider = std::make_unique<QFileIconProvider>();

    const int side = resolveIconSide(requestedSize);
    const int slash = id.indexOf(QLatin1Char('/'));
    const QString kind = slash >= 0 ? id.left(slash) : id;
    const QString payload = slash >= 0 ? id.mid(slash + 1) : QString();

    QIcon icon;
    if (kind == QStringLiteral("generic")) {
        // 市场添加的无路径插件与路径失效回退：使用系统通用文件/文件夹图标
        icon = m_provider->icon(payload == QStringLiteral("folder")
                                    ? QFileIconProvider::Folder
                                    : QFileIconProvider::File);
    } else if (kind == QStringLiteral("path")) {
        // path 段为 UTF-8 路径的 Base64Url 编码，避免路径中的斜杠/特殊字符破坏 URL
        const QByteArray encoded = payload.toLatin1();
        const QString path =
            QString::fromUtf8(QByteArray::fromBase64(encoded, QByteArray::Base64UrlEncoding));
        const QFileInfo info(path);
        if (!path.isEmpty() && info.exists())
            icon = m_provider->icon(info);
        else
            icon = m_provider->icon(QFileIconProvider::File);
    } else {
        icon = m_provider->icon(QFileIconProvider::File);
    }

    const QPixmap pixmap = extractIconPixmap(icon, side);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
