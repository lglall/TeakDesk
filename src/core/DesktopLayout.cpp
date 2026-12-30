#include "DesktopLayout.h"

#include "DesktopPlacement.h"
#include "DesktopResize.h"
#include "DesktopSnap.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>
#include <QTextLayout>
#include <QTextLine>
#include <QTextOption>
#include <QUrl>
#include <QtNumeric>

#include <algorithm>
#include <functional>
#include <limits>

namespace {

// 新插件默认排布：两列网格（起点 24，列步进 248，行步进 176），超过 4 行循环复用网格
constexpr qreal kDefaultInset = 24.0;
constexpr int kDefaultColumns = 2;
constexpr int kDefaultRows = 4;
constexpr qreal kDefaultColumnStep = 248.0;
constexpr qreal kDefaultRowStep = 176.0;

// 以下常量必须与 Theme.qml 中 pluginHeader/containerPadding/containerGap 保持一致
constexpr qreal kPluginHeader = 24.0;
constexpr qreal kContainerPadding = 8.0;
constexpr qreal kContainerGap = 8.0;
constexpr qreal kDefaultContainerWidth = 360.0;
constexpr qreal kDefaultContainerHeight = 120.0;

// 文件/文件夹图标卡片名称换行高度计算：必须与 Theme.qml 中 space3/fontCaption/fontWeightMedium 及
// PluginPlaceholder.qml 的 label 宽度（左右各 space3）、最多两行、Wrap 换行规则保持一致
constexpr qreal kCardLabelSideInset = 12.0;
constexpr int kCardLabelFontPixelSize = 12;
constexpr int kCardLabelMaxLines = 2;

// 文件夹列表最多展示的条目数；只读目录元数据，不读取文件内容
constexpr int kMaxFolderEntries = 100;

QStringList allFolderPaths(const QString &path, const QStringList &extraPaths)
{
    // 主目录在前、额外目录按配置顺序在后；空值与重复绝对路径只保留首次出现
    QStringList result;
    auto appendUnique = [&result](const QString &candidate) {
        const QString trimmed = candidate.trimmed();
        if (!trimmed.isEmpty() && !result.contains(trimmed))
            result.append(trimmed);
    };
    appendUnique(path);
    for (const QString &extra : extraPaths)
        appendUnique(extra);
    return result;
}

QStringList normalizedFolderExtensions(const QString &raw)
{
    // 扩展名支持逗号/分号/空格分隔，忽略大小写与 *.; 前缀；* 或 .* 表示全部（返回空数组）
    QStringList extensions;
    const QStringList tokens =
        raw.split(QRegularExpression(QStringLiteral("[,;\\s]+")), Qt::SkipEmptyParts);
    for (QString token : tokens) {
        token = token.trimmed().toLower();
        if (token == QStringLiteral("*") || token == QStringLiteral(".*"))
            return {};
        while (token.startsWith(QLatin1Char('.')) || token.startsWith(QLatin1Char('*')))
            token.remove(0, 1);
        if (token.isEmpty())
            continue;
        if (!extensions.contains(token))
            extensions.append(token);
    }
    return extensions;
}

QString folderSortToString(DesktopLayout::FolderSort sort)
{
    return sort == DesktopLayout::FolderSort::ModifiedTime ? QStringLiteral("modified")
                                                           : QStringLiteral("name");
}

DesktopLayout::FolderSort folderSortFromString(const QString &value)
{
    // 仅接受规范值 modified；缺省或非法回退按文件名升序
    return value == QStringLiteral("modified") ? DesktopLayout::FolderSort::ModifiedTime
                                               : DesktopLayout::FolderSort::Name;
}

QString folderDisplayToString(DesktopLayout::FolderDisplay display)
{
    return display == DesktopLayout::FolderDisplay::List ? QStringLiteral("list")
                                                         : QStringLiteral("grid");
}

DesktopLayout::FolderDisplay folderDisplayFromString(const QString &value)
{
    // 仅接受规范值 list；缺省或非法回退网格显示
    return value == QStringLiteral("list") ? DesktopLayout::FolderDisplay::List
                                           : DesktopLayout::FolderDisplay::Grid;
}

QJsonObject folderFilterToJson(const DesktopLayout::FolderFilter &filter)
{
    // 仅写出非默认字段：extensions 恒写；recursive/sort/display 仅在开启或非默认时写，
    // 保证默认过滤（不过滤、不递归、按文件名、网格）省略整个 filter 对象
    QJsonObject object;
    object.insert(QStringLiteral("extensions"), QJsonArray::fromStringList(filter.extensions));
    if (filter.recursive)
        object.insert(QStringLiteral("recursive"), true);
    if (filter.sort == DesktopLayout::FolderSort::ModifiedTime)
        object.insert(QStringLiteral("sort"), folderSortToString(filter.sort));
    if (filter.display == DesktopLayout::FolderDisplay::List)
        object.insert(QStringLiteral("display"), folderDisplayToString(filter.display));
    return object;
}

DesktopLayout::FolderFilter folderFilterFromJson(const QJsonObject &object)
{
    // 容错读取：解析扩展名、递归开关、排序与显示方式；缺省或非法字段回退默认值，旧版日期/大小字段忽略
    DesktopLayout::FolderFilter filter;
    const QJsonValue extensionsValue = object.value(QStringLiteral("extensions"));
    QStringList rawExtensions;
    if (extensionsValue.isArray()) {
        for (const QJsonValue &value : extensionsValue.toArray())
            rawExtensions.append(value.toString());
    } else if (extensionsValue.isString()) {
        rawExtensions = extensionsValue.toString().split(QRegularExpression(QStringLiteral("[,;\\s]+")),
                                                         Qt::SkipEmptyParts);
    }
    filter.extensions = normalizedFolderExtensions(rawExtensions.join(QLatin1Char(',')));
    filter.recursive = object.value(QStringLiteral("recursive")).toBool(false);
    filter.sort = folderSortFromString(object.value(QStringLiteral("sort")).toString());
    filter.display = folderDisplayFromString(object.value(QStringLiteral("display")).toString());
    return filter;
}

QStringList folderPathsFromJson(const QJsonObject &object, const QString &path)
{
    // 多目录优先读取 paths 数组（首项为主目录）；旧数据只有 path 时回退单目录
    QStringList result;
    const QJsonValue pathsValue = object.value(QStringLiteral("paths"));
    if (pathsValue.isArray()) {
        for (const QJsonValue &value : pathsValue.toArray()) {
            const QString candidate = value.toString().trimmed();
            if (!candidate.isEmpty() && !result.contains(candidate))
                result.append(candidate);
        }
    }
    if (result.isEmpty() && !path.isEmpty())
        result.append(path);
    return result;
}

QString folderFilterKey(const QString &path, const QStringList &extraPaths,
                        const DesktopLayout::FolderFilter &filter)
{
    // 缓存键包含全部目录、过滤类型、递归开关与排序方式；显示方式不参与条目生成，切换列表/网格复用缓存
    QStringList roots = allFolderPaths(path, extraPaths);
    return roots.join(QLatin1Char('\x1f')) + QLatin1Char('\x1e')
           + QString::number(filter.recursive ? 1 : 0) + QLatin1Char('\x1e')
           + filter.extensions.join(QLatin1Char(',')) + QLatin1Char('\x1e')
           + folderSortToString(filter.sort);
}

QUrl pathIconUrl(const QString &path)
{
    // 与 FileIconProvider 约定的路径图标地址：base64url 编码本地绝对路径
    const QByteArray encoded =
        path.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QUrl(QStringLiteral("image://fileicon/path/") + QString::fromLatin1(encoded));
}

bool folderEntryMatches(const QFileInfo &fileInfo, const DesktopLayout::FolderFilter &filter)
{
    if (filter.extensions.isEmpty())
        return true;
    return filter.extensions.contains(fileInfo.suffix().toLower());
}

bool folderEntryLessByName(const QVariantMap &left, const QVariantMap &right)
{
    // 按文件名忽略大小写升序（a-z）；大小写同名时按区分大小写名称与绝对路径稳定决胜
    const QString leftName = left.value(QStringLiteral("name")).toString();
    const QString rightName = right.value(QStringLiteral("name")).toString();
    const int insensitive = QString::compare(leftName, rightName, Qt::CaseInsensitive);
    if (insensitive != 0)
        return insensitive < 0;
    const int sensitive = QString::compare(leftName, rightName, Qt::CaseSensitive);
    if (sensitive != 0)
        return sensitive < 0;
    return left.value(QStringLiteral("path")).toString()
           < right.value(QStringLiteral("path")).toString();
}

bool folderEntryLess(const QVariantMap &left, const QVariantMap &right,
                     DesktopLayout::FolderSort sort)
{
    if (sort == DesktopLayout::FolderSort::ModifiedTime) {
        // 按修改日期降序（近到远）；非法/缺失时间（-1）排在最后，时间相同按文件名升序
        const qint64 leftModified = left.value(QStringLiteral("modifiedMs")).toLongLong();
        const qint64 rightModified = right.value(QStringLiteral("modifiedMs")).toLongLong();
        const bool leftValid = leftModified >= 0;
        const bool rightValid = rightModified >= 0;
        if (leftValid != rightValid)
            return leftValid;
        if (leftValid && leftModified != rightModified)
            return leftModified > rightModified;
    }
    return folderEntryLessByName(left, right);
}

bool sameLocalPath(const QString &left, const QString &right)
{
    if (left.isEmpty() || right.isEmpty())
        return false;
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return left.compare(right, Qt::CaseInsensitive) == 0;
#else
    return left == right;
#endif
}

QString folderEntryAbsolutePath(const QString &rawPath)
{
    // 文件夹条目路径校验：接受本地绝对路径或 file:// URL，空值与相对路径返回空
    QString path = rawPath.trimmed();
    if (path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(path);
        path = url.isLocalFile() ? url.toLocalFile() : QString();
    }
    if (path.isEmpty() || QDir::isRelativePath(path))
        return {};
    return QFileInfo(path).absoluteFilePath();
}

QString canonicalDirectoryPath(const QString &directoryPath)
{
    // 目录规范路径：优先 canonicalFilePath（处理符号链接与盘符大小写），不可用时回退 cleanPath
    const QFileInfo info(directoryPath);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

QString uniqueDestinationPath(const QDir &directory, const QString &fileName)
{
    // 同名冲突自动重命名：note.txt → note (1).txt；无扩展名或点开头文件名保持基础名，循环直到不存在
    const QString candidate = directory.filePath(fileName);
    if (!QFileInfo::exists(candidate))
        return QDir::cleanPath(candidate);
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    const QString base = dot > 0 ? fileName.left(dot) : fileName;
    const QString extension = dot > 0 ? fileName.mid(dot) : QString();
    for (int index = 1; index <= 100000; ++index) {
        const QString next = directory.filePath(
            QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(extension));
        if (!QFileInfo::exists(next))
            return QDir::cleanPath(next);
    }
    return {};
}

bool moveFileToDirectory(const QString &sourcePath, const QString &targetDirectoryPath,
                         bool createDirectory, QString *destinationPath)
{
    // 文件移动共用实现（文件插件拖入文件夹 / 文件夹列表条目拖出）：
    // 先校验源文件与目标目录，再按需创建目标目录；同目录视为无需移动直接成功；
    // 同名冲突由 uniqueDestinationPath 自动重命名，不覆盖既有文件；
    // 优先 QFile::rename，跨卷/权限失败回退复制后删除源，删除源失败时清理副本并返回 false
    if (!destinationPath)
        return false;
    destinationPath->clear();
    const QString source = folderEntryAbsolutePath(sourcePath);
    if (source.isEmpty())
        return false;
    const QFileInfo sourceInfo(source);
    if (!sourceInfo.exists() || !sourceInfo.isFile() || sourceInfo.fileName().isEmpty())
        return false;
    const QString target = targetDirectoryPath.trimmed();
    if (target.isEmpty() || QDir::isRelativePath(target))
        return false;
    const QFileInfo targetInfo(target);
    if (createDirectory) {
        if (!QDir().mkpath(targetInfo.absoluteFilePath()))
            return false;
    } else if (!targetInfo.exists() || !targetInfo.isDir()) {
        return false;
    }

    const QString sourceAbsolute = sourceInfo.absoluteFilePath();
    const QString targetAbsolute = targetInfo.absoluteFilePath();
    const QString sourceDirCanonical = canonicalDirectoryPath(sourceInfo.absolutePath());
    const QString targetCanonical = canonicalDirectoryPath(targetAbsolute);
    if (sameLocalPath(sourceDirCanonical, targetCanonical)) {
        *destinationPath = QDir::cleanPath(sourceAbsolute);
        return true;
    }

    const QString destination =
        uniqueDestinationPath(QDir(targetAbsolute), sourceInfo.fileName());
    if (destination.isEmpty())
        return false;
    if (QFile::rename(sourceAbsolute, destination)) {
        *destinationPath = destination;
        return true;
    }
    if (!QFile::copy(sourceAbsolute, destination))
        return false;
    if (!QFile::remove(sourceAbsolute)) {
        QFile::remove(destination);
        return false;
    }
    *destinationPath = destination;
    return true;
}

bool moveFileIntoFolder(const QString &sourcePath, const QString &folderPath)
{
    // 文件插件拖到文件夹上：把真实文件移动到文件夹主目录（同名自动重命名）；
    // 源/目标无效、源已失效或最终移动失败返回 false，由调用方恢复拖动前状态且不建容器
    QString destinationPath;
    return moveFileToDirectory(sourcePath, folderPath, false, &destinationPath);
}

bool moveFileToDesktopDirectory(const QString &sourcePath, const QString &dataDirectory,
                                QString *destinationPath)
{
    // 文件夹条目拖出：将真实文件移动到 <数据目录>/desktop（仅在源有效后懒创建目录）；
    // 同名自动重命名、优先 rename 失败回退 copy+remove 与拖入共享同一实现
    if (!destinationPath)
        return false;
    destinationPath->clear();
    const QString root = dataDirectory.trimmed();
    if (root.isEmpty() || QDir::isRelativePath(root))
        return false;
    const QString desktopDirPath = QDir(QDir::cleanPath(root)).filePath(QStringLiteral("desktop"));
    return moveFileToDirectory(sourcePath, desktopDirPath, true, destinationPath);
}

QString storageRootPath(const QString &rawPath)
{
    // 数据目录根路径：与 AppSettings 语义一致，空值/相对路径/非本地 URL 回退 AppDataLocation；
    // 目录不要求已存在，首次拖出文件时懒创建 desktop 子目录
    QString path = rawPath.trimmed();
    if (path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(path);
        path = url.isLocalFile() ? url.toLocalFile() : QString();
    }
    if (path.isEmpty() || QDir::isRelativePath(path)) {
        const QString fallback = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        return fallback.isEmpty() ? QString() : QDir::cleanPath(fallback);
    }
    return QDir::cleanPath(path);
}

QFont cardLabelFont()
{
    // 与 Theme.fontFamily 保持同一平台字体，保证 C++ 换行测量与 QML Text 布局一致
    QFont font;
#if defined(Q_OS_MACOS)
    font.setFamily(QStringLiteral("PingFang SC"));
#elif defined(Q_OS_LINUX)
    font.setFamily(QStringLiteral("Noto Sans CJK SC"));
#else
    font.setFamily(QStringLiteral("Microsoft YaHei UI"));
#endif
    font.setPixelSize(kCardLabelFontPixelSize);
    font.setWeight(QFont::Medium);
    return font;
}

qreal wrappedCardLabelExtraHeight(const QString &name, qreal cardWidth)
{
    // 仅计算换行后超出单行的额外高度；插件高度向下增长这段距离，内容仍垂直居中，
    // 因此图标顶部位置与单行时一致，不会被文字换行向上顶
    const qreal labelWidth = cardWidth - 2.0 * kCardLabelSideInset;
    if (name.isEmpty() || labelWidth <= 0.0)
        return 0.0;

    const QFont font = cardLabelFont();
    const QFontMetricsF metrics(font);
    const qreal singleLineHeight = metrics.height();

    QTextLayout layout(name, font);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    qreal wrappedHeight = 0.0;
    int lineCount = 0;
    layout.beginLayout();
    while (lineCount < kCardLabelMaxLines) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(labelWidth);
        wrappedHeight += line.height();
        ++lineCount;
    }
    layout.endLayout();
    if (lineCount <= 1)
        return 0.0;
    return qMax<qreal>(0.0, wrappedHeight - singleLineHeight);
}

qreal clampPersistedSize(qreal value, qreal fallback, qreal minSize, qreal maxSize)
{
    // 持久化尺寸非法/非正时回退默认尺寸；可缩放插件按清单最小/最大尺寸夹取
    if (!qIsFinite(value) || value <= 0.0)
        return fallback;
    const qreal lower = qMax<qreal>(0.0, minSize);
    if (maxSize > 0.0)
        return qBound(lower, value, qMax(lower, maxSize));
    return qMax(lower, value);
}

bool hasRequiredGap(const QRectF &rect, const QList<QRectF> &obstacles, qreal gap)
{
    // 将当前矩形向外膨胀 gap 再判交：等价于要求与每个已有项至少保留 gap 间距
    const QRectF padded = rect.adjusted(-gap, -gap, gap, gap);
    for (const QRectF &other : obstacles) {
        if (DesktopPlacement::overlap(padded, other).intersects())
            return false;
    }
    return true;
}

QRectF nearestFreeGridPosition(const QRectF &desired, const QSizeF &itemSize,
                               const QList<QRectF> &obstacles, const QSizeF &viewport,
                               qreal gap)
{
    // 批量拖入兜底自动布局：pushOutOfAll 在行满或贴近边缘时可能往复弹开而无法收敛，
    // 这里以理想落点为锚点生成覆盖视口的网格（步长 = 组件尺寸 + gap），
    // 按到理想落点的距离由近到远选取首个满足间距的空槽位，保证多项目自动排布且不重叠
    const QRectF base = DesktopPlacement::clampToViewport(
        QRectF(desired.x(), desired.y(), itemSize.width(), itemSize.height()), viewport, gap);
    const qreal stepX = itemSize.width() + gap;
    const qreal stepY = itemSize.height() + gap;
    if (stepX <= 0.0 || stepY <= 0.0)
        return base;

    const qreal minX = gap;
    const qreal maxX = qMax(gap, viewport.width() - itemSize.width() - gap);
    const qreal minY = gap;
    const qreal maxY = qMax(gap, viewport.height() - itemSize.height() - gap);

    struct Candidate {
        QRectF rect;
        qreal distanceSquared;
    };
    QList<Candidate> candidates;
    const int minCol = static_cast<int>(qCeil((minX - base.x()) / stepX));
    const int maxCol = static_cast<int>(qFloor((maxX - base.x()) / stepX));
    const int minRow = static_cast<int>(qCeil((minY - base.y()) / stepY));
    const int maxRow = static_cast<int>(qFloor((maxY - base.y()) / stepY));
    const QPointF target = desired.topLeft();
    for (int row = minRow; row <= maxRow; ++row) {
        for (int col = minCol; col <= maxCol; ++col) {
            const QRectF candidate(base.x() + col * stepX, base.y() + row * stepY,
                                   itemSize.width(), itemSize.height());
            const QPointF delta = candidate.topLeft() - target;
            candidates.append({candidate, delta.x() * delta.x() + delta.y() * delta.y()});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) {
        if (!qFuzzyCompare(a.distanceSquared + 1.0, b.distanceSquared + 1.0))
            return a.distanceSquared < b.distanceSquared;
        if (!qFuzzyCompare(a.rect.y() + 1.0, b.rect.y() + 1.0))
            return a.rect.y() < b.rect.y();
        return a.rect.x() < b.rect.x();
    });
    for (const Candidate &candidate : candidates) {
        if (hasRequiredGap(candidate.rect, obstacles, gap))
            return candidate.rect;
    }
    return base;
}

QRectF placeNewItem(const QRectF &desired, const QSizeF &itemSize, const QList<QRectF> &obstacles,
                    const QSizeF &viewport)
{
    // 新插件（外部拖入/文件夹条目拖出）统一落点：先以落点为中心按 8px 间距弹开避让已有顶层项，
    // 弹开后仍不足 8px 时退回最近空网格位；仅移动新插件，不改变已有项
    QRectF placed = DesktopPlacement::pushOutOfAll(desired, obstacles, viewport,
                                                  DesktopSnap::kGap, DesktopSnap::kGap);
    if (!hasRequiredGap(placed, obstacles, DesktopSnap::kGap)) {
        placed = nearestFreeGridPosition(desired, itemSize, obstacles, viewport,
                                         DesktopSnap::kGap);
    }
    return placed;
}

} // namespace

DesktopLayout *DesktopLayout::s_instance = nullptr;

DesktopLayout *DesktopLayout::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString DesktopLayout::defaultFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/desktop.json");
}

QString DesktopLayout::defaultTemplateDirectory()
{
    // 优先可执行文件同级 plugin-templates/；macOS bundle 与 Linux 安装目录额外尝试固定相对路径
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates{appDir + QStringLiteral("/plugin-templates")};
#if defined(Q_OS_MACOS)
    candidates.append(appDir + QStringLiteral("/../PlugIns/plugin-templates"));
    candidates.append(appDir + QStringLiteral("/../../../plugin-templates"));
#elif defined(Q_OS_LINUX)
    candidates.append(appDir + QStringLiteral("/../lib/teakdesk/plugin-templates"));
#endif
    for (const QString &candidate : candidates) {
        const QDir dir(candidate);
        if (dir.exists())
            return dir.absolutePath();
    }
    return QDir(candidates.first()).absolutePath();
}

QString DesktopLayout::defaultUserPluginDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/plugins");
}

DesktopLayout::DesktopLayout(const QString &filePath, const QString &templateDirectory,
                             const QString &userPluginDirectory, QObject *parent)
    : QAbstractListModel(parent)
    , m_filePath(filePath)
    , m_dataDirectory(storageRootPath(QString()))
    , m_registry(std::make_unique<PluginRegistry>(
          templateDirectory,
          // 未显式指定用户插件目录时落在 desktop.json 同级 plugins/，保证测试目录隔离
          userPluginDirectory.isEmpty()
              ? QFileInfo(filePath).absoluteDir().absoluteFilePath(QStringLiteral("plugins"))
              : userPluginDirectory))
{
    s_instance = this;
    load();
}

DesktopLayout::~DesktopLayout()
{
    if (s_instance == this)
        s_instance = nullptr;
}

int DesktopLayout::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return static_cast<int>(m_items.size());
}

QVariant DesktopLayout::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    const Item &item = m_items.at(index.row());
    switch (role) {
    case PluginIdRole:
        return item.pluginId;
    case InstanceIdRole:
        return item.instanceId;
    case PluginNameRole:
        return displayNameFor(item.instanceId, item.pluginId, item.path);
    case PosXRole:
        return item.x;
    case PosYRole:
        return item.y;
    case ItemWidthRole:
        return item.width;
    case ItemHeightRole:
        return effectiveHeight(item);
    case ResizableRole: {
        const PluginRegistry::PluginInfo *info = infoFor(item.instanceId, item.pluginId);
        return info && info->resizable;
    }
    case WidgetSourceRole: {
        if (const PluginRegistry::PluginInfo *info = infoFor(item.instanceId, item.pluginId))
            return info->widgetSource();
        return QUrl();
    }
    case IsContainerRole:
        return isContainer(item);
    case ChildrenRole:
        return childrenData(item);
    case CollapsedRole:
        return item.collapsed;
    case TitleBarVisibleRole:
        return titleBarVisibleFor(item.instanceId, item.pluginId, item.width, item.height);
    case BackgroundVisibleRole:
        return backgroundVisibleFor(item.instanceId, item.pluginId);
    case IconSourceRole:
        return iconSourceFor(item.instanceId, item.pluginId, item.path);
    case FolderEntriesRole:
        return folderEntriesFor(item.pluginId, item.path, item.extraPaths, item.filter);
    case FolderDisplayRole:
        return folderDisplayToString(item.filter.display);
    default:
        return {};
    }
}

QHash<int, QByteArray> DesktopLayout::roleNames() const
{
    return {
        {PluginIdRole, QByteArrayLiteral("pluginId")},
        {InstanceIdRole, QByteArrayLiteral("instanceId")},
        {PluginNameRole, QByteArrayLiteral("pluginName")},
        {PosXRole, QByteArrayLiteral("posX")},
        {PosYRole, QByteArrayLiteral("posY")},
        {ItemWidthRole, QByteArrayLiteral("itemWidth")},
        {ItemHeightRole, QByteArrayLiteral("itemHeight")},
        {ResizableRole, QByteArrayLiteral("resizable")},
        {WidgetSourceRole, QByteArrayLiteral("widgetSource")},
        {IsContainerRole, QByteArrayLiteral("isContainer")},
        {ChildrenRole, QByteArrayLiteral("children")},
        {CollapsedRole, QByteArrayLiteral("collapsed")},
        {TitleBarVisibleRole, QByteArrayLiteral("titleBarVisible")},
        {BackgroundVisibleRole, QByteArrayLiteral("backgroundVisible")},
        {IconSourceRole, QByteArrayLiteral("iconSource")},
        {FolderEntriesRole, QByteArrayLiteral("folderEntries")},
        {FolderDisplayRole, QByteArrayLiteral("folderDisplay")},
    };
}

QVariantList DesktopLayout::availablePlugins() const
{
    // 打开市场时刷新模板列表；市场只暴露可添加的普通模板：容器仅自动创建，文件与文件夹仅由外部拖入创建
    m_registry->refreshTemplates();
    QVariantList result;
    const QList<PluginRegistry::PluginInfo> plugins = m_registry->templates();
    for (const PluginRegistry::PluginInfo &info : plugins) {
        if (info.isContainer || info.id == QStringLiteral("file")
            || info.id == QStringLiteral("folder"))
            continue;
        result.append(QVariantMap{
            {QStringLiteral("pluginId"), info.id},
            {QStringLiteral("name"), m_registry->localizedName(info.id)},
            {QStringLiteral("description"), m_registry->localizedDescription(info.id)},
            {QStringLiteral("width"), info.width},
            {QStringLiteral("height"), info.height},
            {QStringLiteral("resizable"), info.resizable},
            {QStringLiteral("minWidth"), info.minWidth},
            {QStringLiteral("minHeight"), info.minHeight},
            {QStringLiteral("maxWidth"), info.maxWidth},
            {QStringLiteral("maxHeight"), info.maxHeight},
        });
    }
    return result;
}

void DesktopLayout::setCurrentPage(int page)
{
    // 双向循环切页：按页数取模（末页下一页回首页、首页上一页回末页），同页无动作。
    // 暂存当前页、载入目标页并重置模型让 Repeater 重建组件；无动画/Timer，清空拖动状态后写盘。
    if (m_pageCount <= 0)
        return;
    const int target = ((page % m_pageCount) + m_pageCount) % m_pageCount;
    if (target == m_currentPage)
        return;
    m_inactivePages.insert(m_currentPage, m_items);
    const QList<Item> next = m_inactivePages.value(target);
    m_inactivePages.remove(target);
    m_dragRow = -1;
    m_dragOrigin = QPointF();
    m_dirty = false;
    beginResetModel();
    m_currentPage = target;
    m_items = next;
    endResetModel();
    emit currentPageChanged();
    save();
}

void DesktopLayout::compactAfterCurrentPageEmptied()
{
    // 当前页删除最后一个插件后为空：移除该空页，其余有插件页保持相对顺序前移，末尾保留一个空页；
    // 当前页落到新的末尾空页，避免删除后突然显示下一页内容。此时 m_items 已为空，无需再次重置模型。
    if (!m_items.isEmpty())
        return;
    const int oldPageCount = m_pageCount;
    const int oldCurrentPage = m_currentPage;
    QList<int> pageIndices = m_inactivePages.keys();
    pageIndices.append(oldCurrentPage);
    std::sort(pageIndices.begin(), pageIndices.end());
    QList<QList<Item>> compacted;
    for (int oldPage : pageIndices) {
        if (oldPage == oldCurrentPage)
            continue;
        const QList<Item> content = m_inactivePages.value(oldPage);
        if (!content.isEmpty())
            compacted.append(content);
    }
    m_pageCount = static_cast<int>(compacted.size()) + 1;
    m_currentPage = m_pageCount - 1;
    m_inactivePages.clear();
    for (int page = 0; page < compacted.size(); ++page)
        m_inactivePages.insert(page, compacted.at(page));
    if (m_pageCount != oldPageCount)
        emit pageCountChanged();
    if (m_currentPage != oldCurrentPage)
        emit currentPageChanged();
}

void DesktopLayout::addPlugin(const QString &pluginId)
{
    // 容器模板只能由拖拽自动创建，市场/外部调用 addPlugin("container") 必须拒绝且不复制模板；
    // 文件/文件夹为内置插件，不复制实例目录，instanceId 保持为空
    const PluginRegistry::PluginInfo *baseInfo = baseInfoFor(pluginId);
    if (!baseInfo || baseInfo->isContainer)
        return;
    QString instanceId;
    if (!baseInfo->isBuiltin) {
        instanceId = m_registry->installInstance(pluginId);
        if (instanceId.isEmpty())
            return;
    }
    const PluginRegistry::PluginInfo *info = infoFor(instanceId, pluginId);
    if (!info) {
        if (!instanceId.isEmpty())
            m_registry->removeInstance(instanceId);
        return;
    }

    // 按两列 × 四行网格放置，超出后循环复用网格位置
    const bool pageWasEmpty = m_items.isEmpty();
    const int count = static_cast<int>(m_items.size());
    const int column = count % kDefaultColumns;
    const int row = (count / kDefaultColumns) % kDefaultRows;

    Item item;
    item.pluginId = pluginId;
    item.instanceId = instanceId;
    item.x = kDefaultInset + column * kDefaultColumnStep;
    item.y = kDefaultInset + row * kDefaultRowStep;
    item.width = info->width;
    item.height = info->height;
    relayout(item);

    beginInsertRows(QModelIndex(), count, count);
    m_items.append(item);
    endInsertRows();

    // 末尾空页开始有插件：有插件页数 +1，自动追加新的末尾空页并通知圆点更新
    if (pageWasEmpty) {
        ++m_pageCount;
        emit pageCountChanged();
    }
    m_dirty = false;
    save();
}

int DesktopLayout::dropUrls(const QVariantList &urls, qreal dropX, qreal dropY,
                            qreal viewportWidth, qreal viewportHeight)
{
    // 外部拖入：仅接受本地路径（文件夹→folder，文件→file），记录本地绝对 path 供真实名称与系统图标，落点居中放置并避让已有顶层项；
    // 不读取文件内容，所有新插件一次性追加模型后写盘
    if (!qIsFinite(dropX) || !qIsFinite(dropY) || !qIsFinite(viewportWidth)
        || !qIsFinite(viewportHeight) || viewportWidth <= 0.0 || viewportHeight <= 0.0)
        return 0;

    const QSizeF viewport(viewportWidth, viewportHeight);
    QList<QRectF> obstacles;
    obstacles.reserve(m_items.size() + urls.size());
    for (const Item &existing : m_items)
        obstacles.append(itemRect(existing));

    QList<Item> added;
    added.reserve(urls.size());
    for (const QVariant &value : urls) {
        const QUrl url = value.toUrl();
        if (!url.isLocalFile())
            continue;
        const QFileInfo fileInfo(url.toLocalFile());
        QString pluginId;
        if (fileInfo.isDir())
            pluginId = QStringLiteral("folder");
        else if (fileInfo.isFile())
            pluginId = QStringLiteral("file");
        else
            continue;

        // 文件/文件夹是内置插件，无需复制模板实例
        const PluginRegistry::PluginInfo *baseInfo = baseInfoFor(pluginId);
        if (!baseInfo || baseInfo->isContainer)
            continue;
        QString instanceId;
        if (!baseInfo->isBuiltin) {
            instanceId = m_registry->installInstance(pluginId);
            if (instanceId.isEmpty())
                continue;
        }
        const PluginRegistry::PluginInfo *pluginInfo = infoFor(instanceId, pluginId);
        if (!pluginInfo) {
            if (!instanceId.isEmpty())
                m_registry->removeInstance(instanceId);
            continue;
        }

        Item item;
        item.pluginId = pluginId;
        item.instanceId = instanceId;
        item.path = fileInfo.absoluteFilePath();
        item.width = pluginInfo->width;
        item.height = pluginInfo->height;
        relayout(item);

        // 新插件中心对齐光标落点；已有顶层项保持不动，只把新插件按 8px 间距弹开并夹取视口；
        // 弹开后若仍与任一项不足 8px 间距（行满/贴边/批量拖入），退回到最近空网格位避免重叠
        const qreal displayHeight = effectiveHeight(item);
        const QRectF desired(dropX - item.width * 0.5, dropY - displayHeight * 0.5, item.width,
                             displayHeight);
        const QRectF placed =
            placeNewItem(desired, QSizeF(item.width, displayHeight), obstacles, viewport);
        item.x = placed.x();
        item.y = placed.y();
        added.append(item);
        obstacles.append(itemRect(item));
    }

    if (added.isEmpty())
        return 0;
    const bool pageWasEmpty = m_items.isEmpty();
    const int firstRow = static_cast<int>(m_items.size());
    beginInsertRows(QModelIndex(), firstRow, firstRow + static_cast<int>(added.size()) - 1);
    m_items.append(added);
    endInsertRows();
    // 末尾空页拖入插件后同样追加新的末尾空页，保持始终有一个空页
    if (pageWasEmpty) {
        ++m_pageCount;
        emit pageCountChanged();
    }
    save();
    return static_cast<int>(added.size());
}

void DesktopLayout::beginItemDrag(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    m_dragRow = row;
    m_dragOrigin = QPointF(m_items.at(row).x, m_items.at(row).y);
}

void DesktopLayout::moveItem(int row, qreal x, qreal y, bool commit)
{
    if (row < 0 || row >= m_items.size() || !qIsFinite(x) || !qIsFinite(y))
        return;
    Item &item = m_items[row];
    if (!commit && m_dragRow != row) {
        m_dragRow = row;
        m_dragOrigin = QPointF(item.x, item.y);
    }
    if (item.x != x || item.y != y) {
        item.x = x;
        item.y = y;
        const QModelIndex changed = index(row, 0);
        emit dataChanged(changed, changed, {PosXRole, PosYRole});
        m_dirty = true;
    }
    if (commit && m_dragRow == row)
        m_dragRow = -1;
    flushCommit(commit);
}

void DesktopLayout::commitItemPosition(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    if (m_dragRow == row)
        m_dragRow = -1;
    flushCommit(true);
}

void DesktopLayout::setCollapsed(int row, bool collapsed)
{
    if (row < 0 || row >= m_items.size())
        return;
    Item &item = m_items[row];
    // 不显示标题栏的插件（如文件、紧凑态文件夹）不可折叠，忽略请求
    if (item.collapsed == collapsed
        || !titleBarVisibleFor(item.instanceId, item.pluginId, item.width, item.height))
        return;
    item.collapsed = collapsed;
    const QModelIndex changed = index(row, 0);
    emit dataChanged(changed, changed, {CollapsedRole, ItemHeightRole});
    save();
}

void DesktopLayout::setChildCollapsed(int containerRow, int childIndex, bool collapsed)
{
    if (containerRow < 0 || containerRow >= m_items.size()
        || !isContainer(m_items.at(containerRow)))
        return;
    Item &container = m_items[containerRow];
    if (childIndex < 0 || childIndex >= container.children.size())
        return;
    Child &child = container.children[childIndex];
    // 子项规则与顶层一致；折叠只改有效高度，容器需重新自动换行
    if (child.collapsed == collapsed
        || !titleBarVisibleFor(child.instanceId, child.pluginId, child.width, child.height))
        return;
    child.collapsed = collapsed;
    relayout(container);
    const QModelIndex changed = index(containerRow, 0);
    emit dataChanged(changed, changed, {ChildrenRole, ItemWidthRole, ItemHeightRole});
    save();
}

void DesktopLayout::removeItem(int row)
{
    // 标题栏菜单删除：普通插件直接移除；容器连同其子项作为当前插件整体移除
    if (row < 0 || row >= m_items.size())
        return;
    QList<Item> working = m_items;
    working.removeAt(row);
    applyWorking(working, true);
    if (m_items.isEmpty())
        compactAfterCurrentPageEmptied();
    m_dirty = true;
    save();
    m_dirty = false;
}

void DesktopLayout::removeChild(int containerRow, int childIndex)
{
    // 删除容器子项：删除后容器不足两个子项时沿用容器析构规则（剩一个恢复顶层、为空移除容器）
    if (containerRow < 0 || containerRow >= m_items.size()
        || !isContainer(m_items.at(containerRow)))
        return;
    if (childIndex < 0 || childIndex >= m_items.at(containerRow).children.size())
        return;
    QList<Item> working = m_items;
    working[containerRow].children.removeAt(childIndex);
    normalizeContainerAfterRemoval(working, containerRow, QSizeF());
    applyWorking(working, false);
    if (m_items.isEmpty())
        compactAfterCurrentPageEmptied();
    m_dirty = true;
    save();
    m_dirty = false;
}

void DesktopLayout::finishItemDrop(int row, qreal viewportWidth, qreal viewportHeight)
{
    // 顶层拖动松手：文件插件落到已绑定主目录的文件夹上优先移动真实文件（不建容器）；
    // 其余统一在此做防重叠（轻微弹开 / 轻微跨越交换 / 严重重叠建容器或吸收）
    if (row < 0 || row >= m_items.size())
        return;
    // 拖动前位置用于判定“是否跨越对方中心”与文件移动失败恢复，需在清空 m_dragRow 前取出
    const bool hasDragOrigin = (m_dragRow == row);
    const QPointF dragOrigin = m_dragOrigin;
    m_dragRow = -1;
    if (!qIsFinite(viewportWidth) || !qIsFinite(viewportHeight) || viewportWidth <= 0.0
        || viewportHeight <= 0.0) {
        commitItemPosition(row);
        return;
    }

    // 在副本上计算，最后比较差异决定是否需要通知模型并写盘
    QList<Item> working = m_items;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const QRectF clamped = DesktopPlacement::clampToViewport(itemRect(working.at(row)), viewport,
                                                             DesktopSnap::kGap);
    working[row].x = clamped.x();
    working[row].y = clamped.y();

    const auto sameItem = [](const Item &a, const Item &b) {
        if (a.pluginId != b.pluginId || a.instanceId != b.instanceId || a.path != b.path
            || a.extraPaths != b.extraPaths || a.filter != b.filter || a.x != b.x
            || a.y != b.y || a.width != b.width || a.height != b.height
            || a.collapsed != b.collapsed)
            return false;
        if (a.children.size() != b.children.size())
            return false;
        for (int i = 0; i < a.children.size(); ++i) {
            const Child &ca = a.children.at(i);
            const Child &cb = b.children.at(i);
            if (ca.pluginId != cb.pluginId || ca.instanceId != cb.instanceId
                || ca.path != cb.path || ca.extraPaths != cb.extraPaths
                || ca.filter != cb.filter || ca.width != cb.width || ca.height != cb.height
                || ca.collapsed != cb.collapsed)
                return false;
        }
        return true;
    };

    // 文件插件拖到文件夹插件上：优先移动真实文件并移除桌面文件插件，不参与容器创建/吸收
    if (working.at(row).pluginId == QStringLiteral("file")) {
        QString folderPath;
        if (findFolderDropTarget(working, itemRect(working.at(row)), &folderPath)) {
            if (moveFileIntoFolder(working.at(row).path, folderPath)) {
                m_folderEntriesCache.clear();
                working.removeAt(row);
                applyWorking(working, true);
                m_dirty = true;
                save();
                m_dirty = false;
                return;
            }
            // 移动失败：撤销本次拖动（恢复拖动前位置），避免在文件夹上产生容器或重叠
            if (hasDragOrigin) {
                working[row].x = dragOrigin.x();
                working[row].y = dragOrigin.y();
            }
            bool changed = working.size() != m_items.size();
            if (!changed) {
                for (int i = 0; i < working.size(); ++i) {
                    if (!sameItem(working.at(i), m_items.at(i))) {
                        changed = true;
                        break;
                    }
                }
            }
            applyWorking(working, false);
            if (changed) {
                m_dirty = true;
                save();
                m_dirty = false;
            }
            return;
        }
    }

    bool structural = false;
    resolveDrop(working, row, viewportWidth, viewportHeight, structural, dragOrigin,
                hasDragOrigin);

    bool changed = structural || working.size() != m_items.size();
    if (!changed) {
        for (int i = 0; i < working.size(); ++i) {
            if (!sameItem(working.at(i), m_items.at(i))) {
                changed = true;
                break;
            }
        }
    }

    applyWorking(working, structural);
    if (changed) {
        m_dirty = true;
        save();
        m_dirty = false;
    }
}

void DesktopLayout::finishChildDrag(int containerRow, int childIndex, qreal dropX, qreal dropY,
                                    qreal viewportWidth, qreal viewportHeight)
{
    // 容器子项松手：中心仍在容器内 → 按最近槽位重排；中心在容器外 → 脱离为顶层并参与防重叠
    if (containerRow < 0 || containerRow >= m_items.size())
        return;
    if (!isContainer(m_items.at(containerRow)))
        return;
    if (childIndex < 0 || childIndex >= m_items.at(containerRow).children.size())
        return;
    if (!qIsFinite(dropX) || !qIsFinite(dropY) || !qIsFinite(viewportWidth)
        || !qIsFinite(viewportHeight) || viewportWidth <= 0.0 || viewportHeight <= 0.0)
        return;

    const Item &container = m_items.at(containerRow);
    const Child child = container.children.at(childIndex);
    const PluginRegistry::PluginInfo *childInfo = infoFor(child.instanceId, child.pluginId);
    if (!childInfo || childInfo->isContainer)
        return;

    const QSizeF viewport(viewportWidth, viewportHeight);
    const QRectF containerRect = itemRect(container);

    // 文件子项拖到文件夹上（顶层或容器内子项）：优先移动真实文件并移除子项，不参与重排/脱离/建容器
    if (child.pluginId == QStringLiteral("file")) {
        const QRectF dropRect(dropX, dropY, child.width, effectiveChildHeight(child));
        QString folderPath;
        if (findFolderDropTarget(m_items, dropRect, &folderPath)) {
            if (moveFileIntoFolder(child.path, folderPath)) {
                m_folderEntriesCache.clear();
                QList<Item> working = m_items;
                working[containerRow].children.removeAt(childIndex);
                normalizeContainerAfterRemoval(working, containerRow, viewport);
                applyWorking(working, true);
                m_dirty = true;
                save();
                m_dirty = false;
                return;
            }
            // 移动失败：保持子项与容器模型不变，QML 结束拖动后回到原槽位
            return;
        }
    }

    const QPointF center(dropX + child.width * 0.5,
                         dropY + effectiveChildHeight(child) * 0.5);
    const bool insideContainer = center.x() >= containerRect.left()
                                 && center.x() <= containerRect.right()
                                 && center.y() >= containerRect.top()
                                 && center.y() <= containerRect.bottom();
    if (insideContainer) {
        // 以子项中心到各现有槽位中心的最近欧氏距离确定目标槽位
        int target = childIndex;
        if (container.childPositions.size() == container.children.size()) {
            qreal bestDistance = -1.0;
            for (int i = 0; i < container.children.size(); ++i) {
                const QPointF pos = container.childPositions.at(i);
                const Child &slot = container.children.at(i);
                const QPointF slotCenter(containerRect.left() + pos.x() + slot.width * 0.5,
                                         containerRect.top() + pos.y()
                                             + effectiveChildHeight(slot) * 0.5);
                const qreal dx = center.x() - slotCenter.x();
                const qreal dy = center.y() - slotCenter.y();
                const qreal distance = dx * dx + dy * dy;
                if (bestDistance < 0.0 || distance < bestDistance) {
                    bestDistance = distance;
                    target = i;
                }
            }
        }
        if (target == childIndex)
            return;

        // 顺序变化后仅重排容器并发单行 dataChanged，不重置模型避免重建 QML delegate
        QList<Item> working = m_items;
        const Child moved = working[containerRow].children.at(childIndex);
        working[containerRow].children.removeAt(childIndex);
        working[containerRow].children.insert(target, moved);
        relayout(working[containerRow]);
        applyWorking(working, false);
        m_dirty = true;
        save();
        m_dirty = false;
        return;
    }

    // 脱离路径：先移除子项并处理容器剩余子项不足两个的析构规则
    QList<Item> working = m_items;
    working[containerRow].children.removeAt(childIndex);
    // 容器不足两个子项即删除：剩一个则恢复为顶层并沿用容器左上角；剩零个直接移除
    const bool containerRemoved = !normalizeContainerAfterRemoval(working, containerRow, viewport);

    Item item;
    item.pluginId = child.pluginId;
    item.instanceId = child.instanceId;
    item.path = child.path;
    item.extraPaths = child.extraPaths;
    item.filter = child.filter;
    item.width = child.width;
    item.height = child.height;
    item.collapsed = child.collapsed
                     && titleBarVisibleFor(child.instanceId, child.pluginId, child.width,
                                           child.height);
    item.x = dropX;
    item.y = dropY;
    QRectF dropped = DesktopPlacement::clampToViewport(itemRect(item), viewport,
                                                       DesktopSnap::kGap);
    if (!containerRemoved) {
        const QRectF remainingRect = itemRect(working.at(containerRow));
        if (DesktopPlacement::overlap(dropped, remainingRect).intersects()) {
            dropped = DesktopPlacement::pushApart(dropped, remainingRect, viewport,
                                                  DesktopSnap::kGap, DesktopSnap::kGap);
        }
    }
    item.x = dropped.x();
    item.y = dropped.y();

    working.append(item);
    const int newRow = static_cast<int>(working.size()) - 1;
    bool structural = true;
    // 脱离出的顶层项还要与其余顶层项做一次完整松手防重叠
    resolveDrop(working, newRow, viewportWidth, viewportHeight, structural, QPointF(), false);

    applyWorking(working, true);
    m_dirty = true;
    save();
    m_dirty = false;
}

bool DesktopLayout::dropFolderEntry(int row, int childIndex, const QString &entryPath,
                                    qreal dropX, qreal dropY, qreal viewportWidth,
                                    qreal viewportHeight)
{
    // 文件夹列表条目拖放：仅文件条目允许；松手必须落在源文件夹外；
    // 优先命中另一个已绑定主目录的文件夹插件（移入其主目录并刷新列表，失败不回退 desktop）；
    // 未命中时移出到 <数据目录>/desktop（同名自动重命名）并追加顶层 file 插件
    if (!qIsFinite(dropX) || !qIsFinite(dropY) || !qIsFinite(viewportWidth)
        || !qIsFinite(viewportHeight) || viewportWidth <= 0.0 || viewportHeight <= 0.0)
        return false;
    QRectF folderRect;
    if (!folderBindingAt(row, childIndex, nullptr, nullptr, nullptr, &folderRect))
        return false;
    const QPointF dropPoint(dropX, dropY);
    if (folderRect.contains(dropPoint))
        return false;

    // 仅允许拖出当前列表中可见的真实文件条目；子文件夹条目与外部已变更的条目拒绝
    const QString sourcePath = resolveFolderEntry(row, childIndex, entryPath, true);
    if (sourcePath.isEmpty())
        return false;

    // 落点在另一个已绑定主目录的文件夹插件内：移动真实文件到其主目录，不创建桌面插件、不写盘
    QString targetFolderPath;
    if (findFolderDropTargetAtPoint(m_items, row, childIndex, dropPoint, &targetFolderPath)) {
        QString destinationPath;
        if (!moveFileToDirectory(sourcePath, targetFolderPath, false, &destinationPath))
            return false;
        refreshFolderEntries();
        return true;
    }

    // 先校验内置 file 元数据再移动文件，避免移动成功后无法创建桌面插件
    const PluginRegistry::PluginInfo *baseInfo = baseInfoFor(QStringLiteral("file"));
    const PluginRegistry::PluginInfo *pluginInfo =
        baseInfo ? infoFor(QString(), QStringLiteral("file")) : nullptr;
    if (!baseInfo || !pluginInfo)
        return false;

    QString destinationPath;
    if (!moveFileToDesktopDirectory(sourcePath, m_dataDirectory, &destinationPath))
        return false;

    Item item;
    item.pluginId = QStringLiteral("file");
    item.path = destinationPath;
    item.width = pluginInfo->width;
    item.height = pluginInfo->height;
    relayout(item);

    const QSizeF viewport(viewportWidth, viewportHeight);
    QList<QRectF> obstacles;
    obstacles.reserve(m_items.size() + 1);
    for (const Item &existing : m_items)
        obstacles.append(itemRect(existing));
    const qreal displayHeight = effectiveHeight(item);
    const QRectF desired(dropX - item.width * 0.5, dropY - displayHeight * 0.5, item.width,
                         displayHeight);
    const QRectF placed = placeNewItem(desired, QSizeF(item.width, displayHeight), obstacles,
                                       viewport);
    item.x = placed.x();
    item.y = placed.y();

    QList<Item> working = m_items;
    working.append(item);
    m_folderEntriesCache.clear();
    applyWorking(working, true);
    m_dirty = true;
    save();
    m_dirty = false;
    return true;
}

bool DesktopLayout::openFolderEntry(int row, int childIndex, const QString &entryPath)
{
    // 双击打开：与拖出共用目标解析与条目校验，但文件与子文件夹均允许；
    // 额外校验条目在文件系统仍存在（防止条目缓存过期），成功只发信号不写盘、不读取文件内容
    const QString entryAbsolute = resolveFolderEntry(row, childIndex, entryPath, false);
    if (entryAbsolute.isEmpty())
        return false;
    const QFileInfo entryInfo(entryAbsolute);
    if (!entryInfo.exists() || (!entryInfo.isFile() && !entryInfo.isDir()))
        return false;
    emit folderEntryOpenRequested(entryAbsolute);
    return true;
}

bool DesktopLayout::showPluginContextMenu(int row, int childIndex)
{
    // 插件卡片右键：仅内置 file/folder 插件（顶层或容器子项）且绑定路径存在、类型匹配时发信号；
    // 路径规范化与条目/打开校验共用 folderEntryAbsolutePath，不在 QML 中拼装/校验路径
    if (row < 0 || row >= m_items.size())
        return false;
    const Item &top = m_items.at(row);
    QString pluginId;
    QString path;
    if (childIndex >= 0) {
        if (!isContainer(top) || childIndex >= top.children.size())
            return false;
        const Child &child = top.children.at(childIndex);
        pluginId = child.pluginId;
        path = child.path;
    } else {
        pluginId = top.pluginId;
        path = top.path;
    }
    if (pluginId != QStringLiteral("file") && pluginId != QStringLiteral("folder"))
        return false;
    const QString absolutePath = folderEntryAbsolutePath(path);
    if (absolutePath.isEmpty())
        return false;
    const QFileInfo info(absolutePath);
    if (!info.exists())
        return false;
    const bool typeMatches =
        pluginId == QStringLiteral("file") ? info.isFile() : info.isDir();
    if (!typeMatches)
        return false;
    emit pluginContextMenuRequested(absolutePath, row, childIndex);
    return true;
}

bool DesktopLayout::showFolderEntriesContextMenu(int row, int childIndex,
                                                  const QVariantList &entryPaths)
{
    // 列表条目右键：目标文件夹必须存在且未折叠；逐个校验条目仍在当前列表（文件与子文件夹均可）
    // 且文件系统存在，使用 sameLocalPath 去重保序后发信号
    if (!folderBindingAt(row, childIndex, nullptr, nullptr, nullptr, nullptr))
        return false;
    QStringList paths;
    for (const QVariant &value : entryPaths) {
        const QString entryPath = resolveFolderEntry(row, childIndex, value.toString(), false);
        if (entryPath.isEmpty())
            continue;
        const QFileInfo info(entryPath);
        if (!info.exists() || (!info.isFile() && !info.isDir()))
            continue;
        const bool duplicate =
            std::any_of(paths.cbegin(), paths.cend(), [&entryPath](const QString &existing) {
                return sameLocalPath(existing, entryPath);
            });
        if (!duplicate)
            paths.append(entryPath);
    }
    if (paths.isEmpty())
        return false;
    emit folderEntriesContextMenuRequested(paths);
    return true;
}

void DesktopLayout::finishPluginContextMenu(int row, int childIndex, const QString &path)
{
    // 菜单关闭后核对模型位置仍匹配原路径：路径失效或类型不符则移除对应插件
    // （顶层 removeItem / 容器子项 removeChild，沿容器析构规则归一化并写盘），再统一刷新文件夹列表
    const QString targetPath = folderEntryAbsolutePath(path);
    if (!targetPath.isEmpty() && row >= 0 && row < m_items.size()) {
        const Item &top = m_items.at(row);
        bool validPosition = false;
        QString pluginId;
        QString currentPath;
        if (childIndex >= 0) {
            if (isContainer(top) && childIndex < top.children.size()) {
                const Child &child = top.children.at(childIndex);
                validPosition = true;
                pluginId = child.pluginId;
                currentPath = child.path;
            }
        } else {
            validPosition = true;
            pluginId = top.pluginId;
            currentPath = top.path;
        }
        if (validPosition
            && (pluginId == QStringLiteral("file") || pluginId == QStringLiteral("folder"))) {
            const QString currentAbsolute = folderEntryAbsolutePath(currentPath);
            if (!currentAbsolute.isEmpty() && sameLocalPath(currentAbsolute, targetPath)) {
                const QFileInfo info(targetPath);
                const bool typeMatches =
                    pluginId == QStringLiteral("file") ? info.isFile() : info.isDir();
                if (!info.exists() || !typeMatches) {
                    if (childIndex >= 0)
                        removeChild(row, childIndex);
                    else
                        removeItem(row);
                }
            }
        }
    }
    refreshFolderEntries();
}

bool DesktopLayout::showDesktopContextMenu(qreal x, qreal y, qreal viewportWidth,
                                           qreal viewportHeight)
{
    // 主窗口空白区右键：只把画布坐标与视口交给宿主弹菜单，菜单动作统一回到 DesktopLayout/WindowManager
    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(viewportWidth) || !qIsFinite(viewportHeight)
        || viewportWidth <= 0.0 || viewportHeight <= 0.0)
        return false;
    emit desktopContextMenuRequested(x, y, viewportWidth, viewportHeight);
    return true;
}

QVariantMap DesktopLayout::createDesktopEntry(const QString &extension, const QString &displayName,
                                              qreal x, qreal y, qreal viewportWidth,
                                              qreal viewportHeight)
{
    // 主窗口空白区右键“新建”：目录固定为 <数据目录>/desktop（懒创建），
    // 同名自动重命名（复用 uniqueDestinationPath），文件创建为空文件并复用 dropUrls 添加当前页内置插件；
    // 任何失败均回滚刚创建的占位条目，避免桌面残留无插件的文件/文件夹
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);
    result.insert(QStringLiteral("path"), QString());
    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(viewportWidth) || !qIsFinite(viewportHeight)
        || viewportWidth <= 0.0 || viewportHeight <= 0.0) {
        result.insert(QStringLiteral("error"), QStringLiteral("invalid viewport"));
        return result;
    }
    const QString root = storageRootPath(m_dataDirectory);
    if (root.isEmpty() || QDir::isRelativePath(root)) {
        result.insert(QStringLiteral("error"), QStringLiteral("invalid data directory"));
        return result;
    }
    const QString desktopDirectoryPath = QDir(root).filePath(QStringLiteral("desktop"));
    if (!QDir().mkpath(desktopDirectoryPath)) {
        result.insert(QStringLiteral("error"), QStringLiteral("failed to create desktop directory"));
        return result;
    }

    const QDir desktopDirectory(desktopDirectoryPath);
    const QString normalizedExtension = extension.trimmed();
    QString createdPath;
    if (normalizedExtension.isEmpty()) {
        const QString candidate =
            uniqueDestinationPath(desktopDirectory, tr("New Folder"));
        if (candidate.isEmpty() || !QDir().mkpath(candidate)) {
            result.insert(QStringLiteral("error"), QStringLiteral("failed to create folder"));
            return result;
        }
        createdPath = candidate;
    } else {
        const QString ext = normalizedExtension.startsWith(QLatin1Char('.'))
                                ? normalizedExtension.mid(1)
                                : normalizedExtension;
        static const QRegularExpression invalidNameChars(
            QStringLiteral(R"([\\/:*?"<>|\x00-\x1f])"));
        if (ext.isEmpty() || ext == QStringLiteral(".") || ext == QStringLiteral("..")
            || ext.contains(invalidNameChars) || ext.endsWith(QLatin1Char('.'))
            || ext.endsWith(QLatin1Char(' '))) {
            result.insert(QStringLiteral("error"), QStringLiteral("invalid extension"));
            return result;
        }
        QString typeName = displayName.trimmed();
        typeName.remove(invalidNameChars);
        typeName = typeName.trimmed();
        if (typeName.isEmpty())
            typeName = ext;
        // 与资源管理器“新建文本文档.txt”命名习惯一致：New %1.ext（中文译文提供“新建%1”）
        const QString fileName =
            QStringLiteral("%1.%2").arg(tr("New %1").arg(typeName)).arg(ext);
        const QString candidate = uniqueDestinationPath(desktopDirectory, fileName);
        if (candidate.isEmpty()) {
            result.insert(QStringLiteral("error"), QStringLiteral("failed to allocate name"));
            return result;
        }
        QFile file(candidate);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            result.insert(QStringLiteral("error"), QStringLiteral("failed to create file"));
            return result;
        }
        file.close();
        createdPath = candidate;
    }

    // 复用外部拖入的插件创建与写盘逻辑（落点居中、8px 避让、视口夹取），保证与拖入行为一致
    const QVariantList urls{QVariant(QUrl::fromLocalFile(createdPath))};
    const int added = dropUrls(urls, x, y, viewportWidth, viewportHeight);
    if (added <= 0) {
        const QFileInfo info(createdPath);
        if (info.isDir())
            QDir().rmdir(createdPath);
        else
            QFile::remove(createdPath);
        result.insert(QStringLiteral("error"), QStringLiteral("failed to add desktop plugin"));
        return result;
    }
    // 若当前页存在绑定 desktop 目录的文件夹插件，同步刷新其条目列表
    refreshFolderEntries();
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("path"), createdPath);
    return result;
}

void DesktopLayout::refreshFolderEntries()
{
    // 清空条目缓存后按行通知：顶层文件夹刷新 FolderEntriesRole，
    // 含文件夹子项的容器刷新 ChildrenRole（容器子项列表经 childrenData 透传 folderEntries/folderDisplay）
    m_folderEntriesCache.clear();
    for (int row = 0; row < m_items.size(); ++row) {
        const Item &item = m_items.at(row);
        if (isContainer(item)) {
            const bool hasFolderChild =
                std::any_of(item.children.cbegin(), item.children.cend(),
                            [](const Child &child) {
                                return child.pluginId == QStringLiteral("folder");
                            });
            if (!hasFolderChild)
                continue;
            const QModelIndex changed = index(row, 0);
            emit dataChanged(changed, changed, {ChildrenRole});
            continue;
        }
        if (item.pluginId != QStringLiteral("folder"))
            continue;
        const QModelIndex changed = index(row, 0);
        emit dataChanged(changed, changed, {FolderEntriesRole});
    }
}

bool DesktopLayout::folderBindingAt(int row, int childIndex, QString *folderPath,
                                    QStringList *extraPaths, FolderFilter *filter,
                                    QRectF *folderRect) const
{
    // 目标顶层或容器本身折叠则拒绝；容器子项折叠时内容不可见也拒绝；
    // 仅接受绑定主目录非空的 folder 插件，顶层与容器子项分别输出对应矩形供拖出范围判断
    if (row < 0 || row >= m_items.size())
        return false;
    const Item &top = m_items.at(row);
    if (top.collapsed)
        return false;
    QString path;
    QStringList paths;
    FolderFilter folderFilter;
    QRectF rect;
    if (childIndex >= 0) {
        if (!isContainer(top) || childIndex >= top.children.size())
            return false;
        const Child &child = top.children.at(childIndex);
        if (child.pluginId != QStringLiteral("folder") || child.collapsed)
            return false;
        path = child.path;
        paths = child.extraPaths;
        folderFilter = child.filter;
        const QPointF pos = childIndex < top.childPositions.size()
                                ? top.childPositions.at(childIndex)
                                : QPointF(kContainerPadding, kPluginHeader + kContainerPadding);
        const QRectF containerRect = itemRect(top);
        rect = QRectF(containerRect.left() + pos.x(), containerRect.top() + pos.y(),
                      child.width, effectiveChildHeight(child));
    } else {
        if (top.pluginId != QStringLiteral("folder"))
            return false;
        path = top.path;
        paths = top.extraPaths;
        folderFilter = top.filter;
        rect = itemRect(top);
    }
    if (path.trimmed().isEmpty())
        return false;
    if (folderPath)
        *folderPath = path;
    if (extraPaths)
        *extraPaths = paths;
    if (filter)
        *filter = folderFilter;
    if (folderRect)
        *folderRect = rect;
    return true;
}

QString DesktopLayout::resolveFolderEntry(int row, int childIndex, const QString &entryPath,
                                          bool fileOnly) const
{
    // 路径统一规范为本地绝对路径后与当前列表（folderEntriesFor，可能命中缓存）逐项比较；
    // fileOnly 用于拖出拦截子文件夹条目，双击打开允许文件与子文件夹
    QString folderPath;
    QStringList extraPaths;
    FolderFilter filter;
    if (!folderBindingAt(row, childIndex, &folderPath, &extraPaths, &filter, nullptr))
        return {};
    const QString normalizedEntry = folderEntryAbsolutePath(entryPath);
    if (normalizedEntry.isEmpty())
        return {};
    const QVariantList entries =
        folderEntriesFor(QStringLiteral("folder"), folderPath, extraPaths, filter);
    for (const QVariant &value : entries) {
        const QVariantMap entry = value.toMap();
        if (fileOnly && entry.value(QStringLiteral("isDir")).toBool())
            continue;
        const QString entryFile =
            folderEntryAbsolutePath(entry.value(QStringLiteral("path")).toString());
        if (entryFile.isEmpty())
            continue;
        if (sameLocalPath(entryFile, normalizedEntry))
            return entryFile;
    }
    return {};
}

QVariantMap DesktopLayout::snapPosition(int row, qreal x, qreal y, qreal viewportWidth,
                                        qreal viewportHeight) const
{
    // 拖动过程中实时磁吸：除自身外所有顶层项（含容器）与视口边界作为吸附参考
    QVariantMap result{
        {QStringLiteral("x"), x},
        {QStringLiteral("y"), y},
    };
    if (row < 0 || row >= m_items.size())
        return result;

    const Item &item = m_items.at(row);
    QList<QRectF> others;
    others.reserve(m_items.size());
    for (int i = 0; i < m_items.size(); ++i) {
        if (i == row)
            continue;
        others.append(itemRect(m_items.at(i)));
    }

    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const DesktopSnap::Result snapped =
        DesktopSnap::snap(QRectF(x, y, item.width, effectiveHeight(item)), others, viewport);
    result.insert(QStringLiteral("x"), snapped.position.x());
    result.insert(QStringLiteral("y"), snapped.position.y());
    return result;
}

QVariantMap DesktopLayout::resizeItem(int row, qreal startX, qreal startY, qreal startWidth,
                                      qreal startHeight, qreal dx, qreal dy, const QString &handle,
                                      qreal viewportWidth, qreal viewportHeight, bool commit)
{
    // 顶层缩放：容器或不可缩放插件直接忽略；仅当插件当前显示标题栏时折叠态才禁止缩放
    const auto currentRect = [this, row]() -> QRectF {
        if (row < 0 || row >= m_items.size())
            return QRectF();
        return itemRect(m_items.at(row));
    };

    if (row < 0 || row >= m_items.size())
        return rectToMap(currentRect());

    const Item &current = m_items.at(row);
    const PluginRegistry::PluginInfo *info = infoFor(current.instanceId, current.pluginId);
    if (!info || !info->resizable || info->isContainer
        || (current.collapsed
            && titleBarVisibleFor(current.instanceId, current.pluginId, current.width,
                                  current.height))) {
        flushCommit(commit);
        return rectToMap(currentRect());
    }

    const bool validStart = qIsFinite(startX) && qIsFinite(startY) && qIsFinite(startWidth)
                            && qIsFinite(startHeight) && qIsFinite(dx) && qIsFinite(dy)
                            && startWidth > 0.0 && startHeight > 0.0;
    const DesktopResize::Edges edges = DesktopResize::edgesFromHandle(handle);
    const bool hasEdge = edges.left || edges.right || edges.top || edges.bottom;
    if (!validStart || !hasEdge) {
        flushCommit(commit);
        return rectToMap(currentRect());
    }

    const DesktopResize::Constraints constraints{info->minWidth, info->minHeight, info->maxWidth,
                                                 info->maxHeight};
    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const DesktopResize::Result resized = DesktopResize::resize(
        QRectF(startX, startY, startWidth, startHeight), dx, dy, edges, constraints, viewport,
        DesktopSnap::kGap);
    const QRectF &rect = resized.rect;

    Item &item = m_items[row];
    if (item.x != rect.x() || item.y != rect.y() || item.width != rect.width()
        || item.height != rect.height()) {
        item.x = rect.x();
        item.y = rect.y();
        item.width = rect.width();
        item.height = rect.height();
        const QModelIndex changed = index(row, 0);
        emit dataChanged(changed, changed,
                         {PosXRole, PosYRole, ItemWidthRole, ItemHeightRole,
                          TitleBarVisibleRole});
        m_dirty = true;
    }
    flushCommit(commit);
    return rectToMap(rect);
}

QVariantMap DesktopLayout::resizeChild(int row, int childIndex, qreal startWidth,
                                       qreal startHeight, qreal dx, qreal dy,
                                       const QString &handle, qreal viewportWidth,
                                       qreal viewportHeight, bool commit)
{
    // 容器子项缩放：先按插件约束与容器/视口可用空间夹取，再迭代收缩高度保证容器底部不溢出
    if (row < 0 || row >= m_items.size() || !isContainer(m_items.at(row)))
        return {};
    Item &container = m_items[row];
    if (childIndex < 0 || childIndex >= container.children.size() || container.collapsed)
        return {};

    const auto currentRect = [this, row, childIndex]() {
        if (row < 0 || row >= m_items.size())
            return QVariantMap{};
        return childRectMap(m_items.at(row), childIndex);
    };

    const Child &child = container.children.at(childIndex);
    const PluginRegistry::PluginInfo *info = infoFor(child.instanceId, child.pluginId);
    if (!info || !info->resizable || info->isContainer
        || (child.collapsed
            && titleBarVisibleFor(child.instanceId, child.pluginId, child.width, child.height))) {
        flushCommit(commit);
        return currentRect();
    }

    const bool validStart = qIsFinite(startWidth) && qIsFinite(startHeight) && qIsFinite(dx)
                            && qIsFinite(dy) && qIsFinite(viewportWidth)
                            && qIsFinite(viewportHeight) && startWidth > 0.0
                            && startHeight > 0.0 && viewportWidth > 0.0 && viewportHeight > 0.0;
    const DesktopResize::Edges edges = DesktopResize::edgesFromHandle(handle);
    const bool hasEdge = edges.left || edges.right || edges.top || edges.bottom;
    if (!validStart || !hasEdge) {
        flushCommit(commit);
        return currentRect();
    }

    const qreal oldWidth = child.width;
    const qreal oldHeight = child.height;
    const qreal oldContainerWidth = container.width;
    const qreal oldContainerHeight = container.height;

    qreal desiredWidth = startWidth + (edges.right ? dx : 0.0) - (edges.left ? dx : 0.0);
    qreal desiredHeight = startHeight + (edges.bottom ? dy : 0.0) - (edges.top ? dy : 0.0);

    const qreal lowerWidth = qMax<qreal>(0.0, info->minWidth);
    qreal upperWidth =
        qMax<qreal>(0.0, viewportWidth - DesktopSnap::kGap - container.x - 2.0 * kContainerPadding);
    if (info->maxWidth > 0.0)
        upperWidth = qMin(upperWidth, info->maxWidth);
    if (upperWidth < lowerWidth)
        upperWidth = lowerWidth;
    desiredWidth = qBound(lowerWidth, desiredWidth, upperWidth);

    const qreal lowerHeight = qMax<qreal>(0.0, info->minHeight);
    qreal upperHeight = qMax<qreal>(
        0.0, viewportHeight - DesktopSnap::kGap - container.y - kPluginHeader
                 - 2.0 * kContainerPadding);
    if (info->maxHeight > 0.0)
        upperHeight = qMin(upperHeight, info->maxHeight);
    if (upperHeight < lowerHeight)
        upperHeight = lowerHeight;
    desiredHeight = qBound(lowerHeight, desiredHeight, upperHeight);

    for (int pass = 0; pass < 4; ++pass) {
        container.children[childIndex].width = desiredWidth;
        container.children[childIndex].height = desiredHeight;
        relayout(container);
        const qreal availableBottom = qMax<qreal>(0.0, viewportHeight - DesktopSnap::kGap);
        const qreal overflow = container.y + effectiveHeight(container) - availableBottom;
        if (overflow <= 0.01 || desiredHeight <= lowerHeight + 0.01)
            break;
        desiredHeight = qMax(lowerHeight, desiredHeight - overflow);
    }

    const bool changed = container.children.at(childIndex).width != oldWidth
                         || container.children.at(childIndex).height != oldHeight
                         || container.width != oldContainerWidth
                         || container.height != oldContainerHeight;
    if (changed) {
        const QModelIndex changedIndex = index(row, 0);
        emit dataChanged(changedIndex, changedIndex,
                         {ChildrenRole, ItemWidthRole, ItemHeightRole});
        m_dirty = true;
    }
    flushCommit(commit);
    return childRectMap(container, childIndex);
}

void DesktopLayout::setDataDirectory(const QString &dataDirectory)
{
    // 仅影响后续拖出文件的目标根目录，不迁移已有文件或模型路径；空值/相对路径回退默认 AppDataLocation
    m_dataDirectory = storageRootPath(dataDirectory);
}

QStringList DesktopLayout::activePluginIds() const
{
    // 全部桌面页实际引用的插件 id 集合（顶层与容器子项去重），用于测试与实例引用核对
    QStringList ids;
    const auto append = [&ids](const QString &pluginId) {
        if (!pluginId.isEmpty() && !ids.contains(pluginId))
            ids.append(pluginId);
    };
    const auto appendItems = [&append](const QList<Item> &items) {
        for (const Item &item : items) {
            append(item.pluginId);
            for (const Child &child : item.children)
                append(child.pluginId);
        }
    };
    appendItems(m_items);
    for (auto it = m_inactivePages.cbegin(); it != m_inactivePages.cend(); ++it)
        appendItems(it.value());
    ids.sort();
    return ids;
}

void DesktopLayout::retranslate()
{
    // 本地化插件名可能改变换行结果，清空换行高度缓存后重新按新文案计算
    m_labelExtraCache.clear();
    if (!m_items.isEmpty()) {
        emit dataChanged(index(0, 0), index(static_cast<int>(m_items.size()) - 1, 0),
                         {PluginNameRole, ChildrenRole});
    }
    emit availablePluginsChanged();
}

const PluginRegistry::PluginInfo *DesktopLayout::baseInfoFor(const QString &pluginId) const
{
    // 内置插件（file / folder）优先于模板；普通插件查模板目录
    if (const PluginRegistry::PluginInfo *info = m_registry->builtinInfo(pluginId))
        return info;
    return m_registry->templateInfo(pluginId);
}

const PluginRegistry::PluginInfo *DesktopLayout::infoFor(const QString &instanceId,
                                                         const QString &pluginId) const
{
    // 能力查询优先使用实例清单（实例可独立更新脚本/资源），无实例时回退内置插件/模板
    if (!instanceId.isEmpty()) {
        if (const PluginRegistry::PluginInfo *info = m_registry->instanceInfo(instanceId))
            return info;
    }
    return baseInfoFor(pluginId);
}

const PluginRegistry::PluginInfo *DesktopLayout::containerPluginInfo() const
{
    if (const PluginRegistry::PluginInfo *info =
            m_registry->templateInfo(QStringLiteral("container"));
        info && info->isContainer)
        return info;
    const QList<PluginRegistry::PluginInfo> plugins = m_registry->templates();
    for (const PluginRegistry::PluginInfo &info : plugins) {
        if (info.isContainer)
            return m_registry->templateInfo(info.id);
    }
    return nullptr;
}

bool DesktopLayout::isContainer(const Item &item) const
{
    const PluginRegistry::PluginInfo *info = infoFor(item.instanceId, item.pluginId);
    return info && info->isContainer;
}

bool DesktopLayout::titleBarVisibleFor(const QString &instanceId, const QString &pluginId,
                                       qreal width, qreal height) const
{
    const PluginRegistry::PluginInfo *info = infoFor(instanceId, pluginId);
    return info ? info->titleBarVisible(width, height) : true;
}

bool DesktopLayout::backgroundVisibleFor(const QString &instanceId,
                                         const QString &pluginId) const
{
    const PluginRegistry::PluginInfo *info = infoFor(instanceId, pluginId);
    return info ? info->backgroundVisible : true;
}

bool DesktopLayout::usesFileIconFor(const QString &instanceId, const QString &pluginId) const
{
    const PluginRegistry::PluginInfo *info = infoFor(instanceId, pluginId);
    return info ? info->usesFileIcon : false;
}

QUrl DesktopLayout::iconSourceFor(const QString &instanceId, const QString &pluginId,
                                  const QString &path) const
{
    // 仅按清单能力声明生成图标地址；宿主 QML 只消费该 URL，不自行拼装 image://fileicon
    if (!usesFileIconFor(instanceId, pluginId))
        return QUrl();
    if (path.isEmpty())
        return QUrl(QStringLiteral("image://fileicon/generic/") + pluginId);
    return pathIconUrl(path);
}

void DesktopLayout::relayout(Item &item) const
{
    // 容器自动布局：以 max(默认宽, 最宽子项 + 2*内边距) 为排版上限自动换行，
    // 再按实际占用最右边界收窄容器宽度，避免右侧空列；高度由行数与标题栏/内边距推导
    if (!isContainer(item))
        return;

    const PluginRegistry::PluginInfo *info = infoFor(item.instanceId, item.pluginId);
    const qreal defaultWidth = info && info->width > 0.0 ? info->width : kDefaultContainerWidth;
    const qreal defaultHeight =
        info && info->height > 0.0 ? info->height : kDefaultContainerHeight;

    item.childPositions.clear();
    if (item.children.isEmpty()) {
        item.width = defaultWidth;
        item.height = defaultHeight;
        return;
    }

    qreal maxChildWidth = 0.0;
    QList<QSizeF> sizes;
    sizes.reserve(item.children.size());
    for (const Child &child : item.children) {
        maxChildWidth = qMax(maxChildWidth, child.width);
        sizes.append(QSizeF(child.width, effectiveChildHeight(child)));
    }
    const qreal maxWidth = qMax(defaultWidth, maxChildWidth + 2.0 * kContainerPadding);
    const DesktopPlacement::FlowResult flow = DesktopPlacement::flowLayout(
        sizes, maxWidth, kPluginHeader + kContainerPadding, kContainerPadding,
        kContainerGap);
    qreal usedRight = kContainerPadding;
    for (int i = 0; i < sizes.size(); ++i) {
        if (i < flow.positions.size())
            usedRight = qMax(usedRight, flow.positions.at(i).x() + sizes.at(i).width());
    }
    item.width = usedRight + kContainerPadding;
    item.childPositions = flow.positions;
    item.height = flow.height;
}

DesktopLayout::Item DesktopLayout::dissolveContainer(const Item &container) const
{
    const Child &child = container.children.first();
    Item item;
    item.pluginId = child.pluginId;
    item.instanceId = child.instanceId;
    item.path = child.path;
    item.extraPaths = child.extraPaths;
    item.x = container.x;
    item.y = container.y;
    item.width = child.width;
    item.height = child.height;
    item.filter = child.filter;
    item.collapsed = child.collapsed
                     && titleBarVisibleFor(child.instanceId, child.pluginId, child.width,
                                           child.height);
    return item;
}

bool DesktopLayout::normalizeContainerAfterRemoval(QList<Item> &working, int containerRow,
                                                   const QSizeF &viewport) const
{
    // 容器子项减少后的统一归一化：空容器直接移除；仅剩一个子项时析构为顶层并放到容器原左上角；
    // 其余情况重新自动换行。返回原容器行是否仍保留（单子项析构时该行已变为普通顶层项）
    if (containerRow < 0 || containerRow >= working.size())
        return false;
    const int remaining = working.at(containerRow).children.size();
    if (remaining <= 0) {
        working.removeAt(containerRow);
        return false;
    }
    if (remaining == 1) {
        Item standalone = dissolveContainer(working.at(containerRow));
        if (viewport.isValid()) {
            const QRectF clampedStandalone = DesktopPlacement::clampToViewport(
                itemRect(standalone), viewport, DesktopSnap::kGap);
            standalone.x = clampedStandalone.x();
            standalone.y = clampedStandalone.y();
        }
        working[containerRow] = standalone;
        return true;
    }
    relayout(working[containerRow]);
    return true;
}

QVariantList DesktopLayout::childrenData(const Item &item) const
{
    QVariantList result;
    result.reserve(item.children.size());
    for (int i = 0; i < item.children.size(); ++i) {
        const Child &child = item.children.at(i);
        const PluginRegistry::PluginInfo *info = infoFor(child.instanceId, child.pluginId);
        const QPointF pos = i < item.childPositions.size()
                                ? item.childPositions.at(i)
                                : QPointF(kContainerPadding, kPluginHeader + kContainerPadding);
        QVariantMap map{
            {QStringLiteral("pluginId"), child.pluginId},
            {QStringLiteral("instanceId"), child.instanceId},
            {QStringLiteral("pluginName"),
             displayNameFor(child.instanceId, child.pluginId, child.path)},
            {QStringLiteral("x"), pos.x()},
            {QStringLiteral("y"), pos.y()},
            {QStringLiteral("width"), child.width},
            {QStringLiteral("height"), effectiveChildHeight(child)},
            {QStringLiteral("resizable"), info && info->resizable},
            {QStringLiteral("collapsed"), child.collapsed},
            {QStringLiteral("titleBarVisible"),
             titleBarVisibleFor(child.instanceId, child.pluginId, child.width, child.height)},
            {QStringLiteral("backgroundVisible"),
             backgroundVisibleFor(child.instanceId, child.pluginId)},
            // 以字符串传递：空 QUrl 在 QML 嵌套结构里可能被当作 undefined，导致容器 ListModel 角色缺失
            {QStringLiteral("iconSource"),
             iconSourceFor(child.instanceId, child.pluginId, child.path).toString()},
            {QStringLiteral("folderEntries"),
             folderEntriesFor(child.pluginId, child.path, child.extraPaths, child.filter)},
            {QStringLiteral("folderDisplay"), folderDisplayToString(child.filter.display)},
        };
        map.insert(QStringLiteral("widgetSource"), info ? info->widgetSource() : QUrl());
        result.append(map);
    }
    return result;
}

QVariantList DesktopLayout::folderEntriesFor(const QString &pluginId, const QString &path,
                                              const QStringList &extraPaths,
                                              const FolderFilter &filter) const
{
    // 文件夹列表条目：只读目录元数据（不读取文件内容），按绑定目录顺序递归枚举；
    // 子文件夹始终显示且不受扩展名过滤影响；跳过隐藏项与符号链接目录，并用规范目录路径防循环；
    // 绝对路径去重后按排序方式全局排序（名称忽略大小写升序 / 修改日期降序、同值按名称升序），
    // 最后截断至最多 100 项；结果按目录+扩展名+递归+排序缓存，显示方式不参与缓存键
    if (pluginId != QStringLiteral("folder"))
        return {};
    const QStringList roots = allFolderPaths(path, extraPaths);
    if (roots.isEmpty())
        return {};
    const QString key = folderFilterKey(path, extraPaths, filter);
    const auto cached = m_folderEntriesCache.constFind(key);
    if (cached != m_folderEntriesCache.constEnd())
        return cached.value();

    QVariantList entries;
    QStringList seenEntries;
    QSet<QString> visitedDirs;
    const auto appendEntry = [&entries, &seenEntries](const QFileInfo &info) {
        const QString absolutePath = info.absoluteFilePath();
        if (seenEntries.contains(absolutePath))
            return;
        seenEntries.append(absolutePath);
        const bool isDir = info.isDir();
        const QDateTime modified = info.lastModified();
        entries.append(QVariantMap{
            {QStringLiteral("name"), info.fileName()},
            {QStringLiteral("iconSource"), pathIconUrl(absolutePath).toString()},
            // path/isDir 供文件夹列表文件条目拖出与 QML 区分文件/子文件夹；
            // modifiedMs/sizeBytes 供排序、悬停提示与元数据展示，均来自既有 QFileInfo（不额外读盘、不读取文件内容），不参与持久化
            {QStringLiteral("path"), absolutePath},
            {QStringLiteral("isDir"), isDir},
            {QStringLiteral("modifiedMs"),
             modified.isValid() ? modified.toMSecsSinceEpoch() : qint64(-1)},
            {QStringLiteral("sizeBytes"), isDir ? qint64(-1) : info.size()},
        });
    };

    std::function<void(const QString &)> walk = [&](const QString &dirPath) {
        const QFileInfo dirInfo(dirPath);
        if (!dirInfo.exists() || !dirInfo.isDir())
            return;
        // 规范路径去重：多目录互为父子或重复绑定同一目录时避免重复遍历/循环
        const QString canonical = dirInfo.canonicalFilePath();
        const QString dirKey = canonical.isEmpty() ? dirInfo.absoluteFilePath() : canonical;
        if (visitedDirs.contains(dirKey))
            return;
        visitedDirs.insert(dirKey);

        const QFileInfoList children = QDir(dirPath).entryInfoList(
            QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &child : children) {
            if (child.isHidden())
                continue;
            if (child.isDir()) {
                // 符号链接目录可能指向祖先或外部目录，直接跳过避免循环与越界遍历
                if (child.isSymLink())
                    continue;
                appendEntry(child);
                if (filter.recursive)
                    walk(child.absoluteFilePath());
            } else if (child.isFile()) {
                if (folderEntryMatches(child, filter))
                    appendEntry(child);
            }
        }
    };
    for (const QString &root : roots)
        walk(root);

    // 统一全局排序后再截断，保证多目录/递归结果与「最多 100 项」均按所选排序规则取前 100 项
    std::sort(entries.begin(), entries.end(), [&filter](const QVariant &left, const QVariant &right) {
        return folderEntryLess(left.toMap(), right.toMap(), filter.sort);
    });
    if (entries.size() > kMaxFolderEntries)
        entries.resize(kMaxFolderEntries);
    m_folderEntriesCache.insert(key, entries);
    return entries;
}

QVariantMap DesktopLayout::folderSettingsData(int row, int childIndex) const
{
    // 编辑已有文件夹时回填全部绑定目录（paths）、逗号连接的扩展名、递归开关、排序与显示方式
    QVariantMap data{
        {QStringLiteral("path"), QString()},
        {QStringLiteral("paths"), QVariantList()},
        {QStringLiteral("extensions"), QString()},
        {QStringLiteral("recursive"), false},
        {QStringLiteral("sort"), folderSortToString(FolderSort::Name)},
        {QStringLiteral("display"), folderDisplayToString(FolderDisplay::Grid)},
    };
    if (row < 0 || row >= m_items.size())
        return data;

    const Item &item = m_items.at(row);
    const QString *path = nullptr;
    const QStringList *extraPaths = nullptr;
    const FolderFilter *filter = nullptr;
    if (childIndex >= 0) {
        if (!isContainer(item) || childIndex >= item.children.size())
            return data;
        const Child &child = item.children.at(childIndex);
        if (child.pluginId != QStringLiteral("folder"))
            return data;
        path = &child.path;
        extraPaths = &child.extraPaths;
        filter = &child.filter;
    } else {
        if (item.pluginId != QStringLiteral("folder"))
            return data;
        path = &item.path;
        extraPaths = &item.extraPaths;
        filter = &item.filter;
    }

    const QStringList allPaths = allFolderPaths(*path, *extraPaths);
    QVariantList pathList;
    pathList.reserve(allPaths.size());
    for (const QString &dirPath : allPaths)
        pathList.append(dirPath);
    data.insert(QStringLiteral("path"), allPaths.isEmpty() ? QString() : allPaths.first());
    data.insert(QStringLiteral("paths"), pathList);
    data.insert(QStringLiteral("extensions"), filter->extensions.join(QStringLiteral(", ")));
    data.insert(QStringLiteral("recursive"), filter->recursive);
    data.insert(QStringLiteral("sort"), folderSortToString(filter->sort));
    data.insert(QStringLiteral("display"), folderDisplayToString(filter->display));
    return data;
}

QVariantMap DesktopLayout::applyFolderSettings(int row, int childIndex,
                                               const QVariantMap &settings)
{
    // 仅修改已有文件夹：校验目录列表（paths，兼容旧单 path）、过滤类型与递归开关；
    // 全部目录必须存在且为目录，按绝对路径去重（首项为主目录），全部通过后才修改模型并写盘
    QStringList candidates;
    const QVariant pathsValue = settings.value(QStringLiteral("paths"));
    if (pathsValue.isValid() && !pathsValue.isNull()) {
        const auto appendCandidate = [&candidates](const QVariant &value) {
            const QString token = value.toString().trimmed();
            if (!token.isEmpty())
                candidates.append(token);
        };
        if (pathsValue.typeId() == QMetaType::QVariantList) {
            for (const QVariant &value : pathsValue.toList())
                appendCandidate(value);
        } else if (pathsValue.typeId() == QMetaType::QStringList) {
            for (const QString &value : pathsValue.toStringList())
                appendCandidate(value);
        } else {
            appendCandidate(pathsValue);
        }
    } else {
        const QString token = settings.value(QStringLiteral("path")).toString().trimmed();
        if (!token.isEmpty())
            candidates.append(token);
    }
    if (candidates.isEmpty()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), tr("Please choose a folder.")}};
    }

    QStringList normalizedPaths;
    QSet<QString> seenPaths;
    for (QString localPath : candidates) {
        localPath = localPath.trimmed();
        if (localPath.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
            const QUrl url(localPath);
            if (url.isLocalFile())
                localPath = url.toLocalFile();
        }
        const QFileInfo dirInfo(localPath);
        if (!dirInfo.exists()) {
            return {{QStringLiteral("ok"), false},
                    {QStringLiteral("error"), tr("The selected folder does not exist.")}};
        }
        if (!dirInfo.isDir()) {
            return {{QStringLiteral("ok"), false},
                    {QStringLiteral("error"), tr("The selected path is not a folder.")}};
        }
        const QString absolutePath = dirInfo.absoluteFilePath();
        const QString canonical = dirInfo.canonicalFilePath();
        const QString key = canonical.isEmpty() ? QDir::cleanPath(absolutePath) : canonical;
        if (seenPaths.contains(key))
            continue;
        seenPaths.insert(key);
        normalizedPaths.append(absolutePath);
    }

    FolderFilter filter;
    const QVariant extensionsValue = settings.value(QStringLiteral("extensions"));
    if (extensionsValue.typeId() == QMetaType::QVariantList) {
        QStringList items;
        for (const QVariant &value : extensionsValue.toList())
            items.append(value.toString());
        filter.extensions = normalizedFolderExtensions(items.join(QLatin1Char(',')));
    } else {
        filter.extensions = normalizedFolderExtensions(extensionsValue.toString());
    }
    filter.recursive = settings.value(QStringLiteral("recursive")).toBool();
    // 排序与显示方式仅接受规范枚举字符串，缺省/非法回退默认（按文件名、网格显示）
    filter.sort = folderSortFromString(settings.value(QStringLiteral("sort")).toString());
    filter.display = folderDisplayFromString(settings.value(QStringLiteral("display")).toString());

    if (row < 0 || row >= m_items.size()) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), tr("The folder settings target is unavailable.")}};
    }
    const Item &current = m_items.at(row);
    if (childIndex >= 0) {
        if (!isContainer(current) || childIndex >= current.children.size()
            || current.children.at(childIndex).pluginId != QStringLiteral("folder")) {
            return {{QStringLiteral("ok"), false},
                    {QStringLiteral("error"), tr("The folder settings target is unavailable.")}};
        }
    } else if (current.pluginId != QStringLiteral("folder")) {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("error"), tr("The folder settings target is unavailable.")}};
    }

    // 仅当目录、扩展名、递归或排序变化时才清空条目缓存；仅切换显示方式复用已有缓存与条目
    const QString oldPrimaryPath =
        childIndex >= 0 ? current.children.at(childIndex).path : current.path;
    const QStringList oldExtraPaths =
        childIndex >= 0 ? current.children.at(childIndex).extraPaths : current.extraPaths;
    const FolderFilter oldFilter =
        childIndex >= 0 ? current.children.at(childIndex).filter : current.filter;
    const bool entriesInputChanged =
        oldPrimaryPath != normalizedPaths.first() || oldExtraPaths != normalizedPaths.mid(1)
        || oldFilter.extensions != filter.extensions || oldFilter.recursive != filter.recursive
        || oldFilter.sort != filter.sort;

    const QString primaryPath = normalizedPaths.first();
    const QStringList extraPaths = normalizedPaths.mid(1);
    QList<Item> working = m_items;
    if (childIndex >= 0) {
        // 容器子项：更新目录/过滤并重排容器，通过 ChildrenRole 原地刷新子项不重建容器 delegate
        Child &child = working[row].children[childIndex];
        child.path = primaryPath;
        child.extraPaths = extraPaths;
        child.filter = filter;
        relayout(working[row]);
    } else {
        working[row].path = primaryPath;
        working[row].extraPaths = extraPaths;
        working[row].filter = filter;
    }
    if (entriesInputChanged)
        m_folderEntriesCache.clear();
    applyWorking(working, false);
    m_dirty = true;
    save();
    m_dirty = false;
    return {{QStringLiteral("ok"), true}};
}

QVariantMap DesktopLayout::childRectMap(const Item &item, int childIndex) const
{
    QVariantMap map{
        {QStringLiteral("x"), 0.0},
        {QStringLiteral("y"), 0.0},
        {QStringLiteral("width"), 0.0},
        {QStringLiteral("height"), 0.0},
    };
    if (childIndex < 0 || childIndex >= item.children.size())
        return map;
    const Child &child = item.children.at(childIndex);
    const QPointF pos = childIndex < item.childPositions.size()
                            ? item.childPositions.at(childIndex)
                            : QPointF(kContainerPadding, kPluginHeader + kContainerPadding);
    map.insert(QStringLiteral("x"), pos.x());
    map.insert(QStringLiteral("y"), pos.y());
    map.insert(QStringLiteral("width"), child.width);
    map.insert(QStringLiteral("height"), effectiveChildHeight(child));
    return map;
}

void DesktopLayout::applyWorking(const QList<Item> &working, bool structural)
{
    // 结构变化（建/吸/删容器、脱离/重排数量）走模型重置；仅位置/尺寸/顺序变化按行发 dataChanged；
    // 更新后清理不再被任何条目引用的实例目录
    const QList<Item> previous = m_items;
    if (structural || working.size() != m_items.size()) {
        beginResetModel();
        m_items = working;
        endResetModel();
        cleanupRemovedInstances(previous, m_items);
        return;
    }

    for (int i = 0; i < working.size(); ++i) {
        const Item &oldItem = m_items.at(i);
        const Item &newItem = working.at(i);
        QList<int> roles;
        if (oldItem.pluginId != newItem.pluginId || oldItem.instanceId != newItem.instanceId) {
            roles = {PluginIdRole,       InstanceIdRole,   PluginNameRole,
                     PosXRole,           PosYRole,         ItemWidthRole,
                     ItemHeightRole,     ResizableRole,    WidgetSourceRole,
                     IsContainerRole,    ChildrenRole,     CollapsedRole,
                     TitleBarVisibleRole, BackgroundVisibleRole, IconSourceRole,
                     FolderEntriesRole,  FolderDisplayRole};
        } else {
            if (oldItem.x != newItem.x)
                roles.append(PosXRole);
            if (oldItem.y != newItem.y)
                roles.append(PosYRole);
            if (oldItem.width != newItem.width)
                roles.append(ItemWidthRole);
            if (effectiveHeight(oldItem) != effectiveHeight(newItem))
                roles.append(ItemHeightRole);
            if (oldItem.collapsed != newItem.collapsed)
                roles.append(CollapsedRole);
            if (titleBarVisibleFor(oldItem.instanceId, oldItem.pluginId, oldItem.width,
                                   oldItem.height)
                != titleBarVisibleFor(newItem.instanceId, newItem.pluginId, newItem.width,
                                      newItem.height))
                roles.append(TitleBarVisibleRole);
            if (oldItem.path != newItem.path) {
                roles.append(PluginNameRole);
                roles.append(IconSourceRole);
                if (!roles.contains(FolderEntriesRole))
                    roles.append(FolderEntriesRole);
            }
            if (oldItem.extraPaths != newItem.extraPaths || oldItem.filter != newItem.filter) {
                if (!roles.contains(FolderEntriesRole))
                    roles.append(FolderEntriesRole);
            }
            if (oldItem.filter.display != newItem.filter.display)
                roles.append(FolderDisplayRole);
            bool childrenDiffer = oldItem.children.size() != newItem.children.size();
            if (!childrenDiffer) {
                for (int j = 0; j < oldItem.children.size(); ++j) {
                    const Child &a = oldItem.children.at(j);
                    const Child &b = newItem.children.at(j);
                    if (a.pluginId != b.pluginId || a.instanceId != b.instanceId
                        || a.path != b.path || a.extraPaths != b.extraPaths
                        || a.filter != b.filter || a.width != b.width || a.height != b.height
                        || a.collapsed != b.collapsed) {
                        childrenDiffer = true;
                        break;
                    }
                }
            }
            if (!childrenDiffer && oldItem.childPositions.size() != newItem.childPositions.size())
                childrenDiffer = true;
            if (!childrenDiffer) {
                for (int j = 0; j < oldItem.childPositions.size(); ++j) {
                    if (oldItem.childPositions.at(j) != newItem.childPositions.at(j)) {
                        childrenDiffer = true;
                        break;
                    }
                }
            }
            if (childrenDiffer || isContainer(newItem))
                roles.append(ChildrenRole);
        }
        m_items[i] = newItem;
        if (!roles.isEmpty()) {
            const QModelIndex changed = index(i, 0);
            emit dataChanged(changed, changed, roles);
        }
    }
    cleanupRemovedInstances(previous, m_items);
}

QSet<QString> DesktopLayout::referencedInstanceIds(const QList<Item> &items)
{
    QSet<QString> ids;
    for (const Item &item : items) {
        if (!item.instanceId.isEmpty())
            ids.insert(item.instanceId);
        for (const Child &child : item.children) {
            if (!child.instanceId.isEmpty())
                ids.insert(child.instanceId);
        }
    }
    return ids;
}

void DesktopLayout::cleanupRemovedInstances(const QList<Item> &before, const QList<Item> &after)
{
    // 删除条目/子项、容器析构或整体移除后，仅清理不再被任何条目引用的实例目录（含其它桌面页）
    const QSet<QString> previous = referencedInstanceIds(before);
    QSet<QString> current = referencedInstanceIds(after);
    for (auto it = m_inactivePages.cbegin(); it != m_inactivePages.cend(); ++it)
        current.unite(referencedInstanceIds(it.value()));
    for (const QString &instanceId : previous) {
        if (!current.contains(instanceId))
            m_registry->removeInstance(instanceId);
    }
}

bool DesktopLayout::findFolderDropTarget(const QList<Item> &items, const QRectF &dropRect,
                                         QString *folderPath) const
{
    // 文件落点与文件夹深度重叠（>24px，沿用容器判定阈值）时视为拖入目标；多目标取重叠最深者；
    // 只考虑已绑定主目录（path 非空）的顶层文件夹与未折叠容器内的文件夹子项
    if (!folderPath)
        return false;
    folderPath->clear();
    qreal bestDepth = DesktopPlacement::kOverlapThreshold;
    bool found = false;
    const auto consider = [&dropRect, &bestDepth, &found, folderPath](const QRectF &rect,
                                                                      const QString &path) {
        const QString trimmed = path.trimmed();
        if (trimmed.isEmpty())
            return;
        const DesktopPlacement::Overlap overlap = DesktopPlacement::overlap(dropRect, rect);
        if (!DesktopPlacement::isDeepOverlap(overlap) || overlap.depth() <= bestDepth)
            return;
        bestDepth = overlap.depth();
        *folderPath = trimmed;
        found = true;
    };
    for (const Item &item : items) {
        if (isContainer(item)) {
            // 折叠容器隐藏子项，不把其中的文件夹当作放置目标
            if (item.collapsed)
                continue;
            const QRectF containerRect = itemRect(item);
            for (int i = 0; i < item.children.size(); ++i) {
                const Child &child = item.children.at(i);
                if (child.pluginId != QStringLiteral("folder"))
                    continue;
                const QPointF pos = i < item.childPositions.size()
                                        ? item.childPositions.at(i)
                                        : QPointF(kContainerPadding,
                                                  kPluginHeader + kContainerPadding);
                consider(QRectF(containerRect.left() + pos.x(), containerRect.top() + pos.y(),
                                child.width, effectiveChildHeight(child)),
                         child.path);
            }
            continue;
        }
        if (item.pluginId == QStringLiteral("folder"))
            consider(itemRect(item), item.path);
    }
    return found;
}

bool DesktopLayout::findFolderDropTargetAtPoint(const QList<Item> &items, int sourceRow,
                                                 int sourceChildIndex,
                                                 const QPointF &dropPoint,
                                                 QString *folderPath) const
{
    // 列表条目拖入目标：按模型顺序从后往前查找（后绘制项视为上层），跳过源文件夹自身；
    // 顶层文件夹（含折叠态标题栏）与未折叠容器内的文件夹子项均可作为主目录目标
    if (!folderPath)
        return false;
    folderPath->clear();
    for (int row = items.size() - 1; row >= 0; --row) {
        const Item &item = items.at(row);
        if (isContainer(item)) {
            if (item.collapsed)
                continue;
            const QRectF containerRect = itemRect(item);
            for (int childIndex = item.children.size() - 1; childIndex >= 0; --childIndex) {
                if (row == sourceRow && childIndex == sourceChildIndex)
                    continue;
                const Child &child = item.children.at(childIndex);
                if (child.pluginId != QStringLiteral("folder"))
                    continue;
                const QString path = child.path.trimmed();
                if (path.isEmpty())
                    continue;
                const QPointF pos = childIndex < item.childPositions.size()
                                        ? item.childPositions.at(childIndex)
                                        : QPointF(kContainerPadding,
                                                  kPluginHeader + kContainerPadding);
                const QRectF rect(containerRect.left() + pos.x(), containerRect.top() + pos.y(),
                                  child.width, effectiveChildHeight(child));
                if (rect.contains(dropPoint)) {
                    *folderPath = path;
                    return true;
                }
            }
            continue;
        }
        if (item.pluginId != QStringLiteral("folder"))
            continue;
        if (row == sourceRow && sourceChildIndex < 0)
            continue;
        const QString path = item.path.trimmed();
        if (path.isEmpty())
            continue;
        if (itemRect(item).contains(dropPoint)) {
            *folderPath = path;
            return true;
        }
    }
    return false;
}

void DesktopLayout::resolveDrop(QList<Item> &items, int movedRow, qreal viewportWidth,
                                qreal viewportHeight, bool &structural,
                                const QPointF &dragOrigin, bool hasDragOrigin)
{
    // 松手判定顺序：容器吸收普通项 → 普通项落入已有容器 → 普通项深度重叠自动建容器
    // → 轻微重叠且跨越中心时占位重排 → 其余按 8px 弹开并夹取视口
    if (movedRow < 0 || movedRow >= items.size())
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [this](const Item &item) {
        return itemRect(item);
    };
    const qreal threshold = DesktopPlacement::kOverlapThreshold;

    const auto absorbInto = [this, &items, &structural](int absorbRow,
                                                        int containerRow) {
        if (absorbRow == containerRow || absorbRow < 0 || absorbRow >= items.size()
            || containerRow < 0 || containerRow >= items.size())
            return containerRow;
        const Item other = items.at(absorbRow);
        Child absorbed;
        absorbed.pluginId = other.pluginId;
        absorbed.instanceId = other.instanceId;
        absorbed.width = other.width;
        absorbed.height = other.height;
        absorbed.collapsed = other.collapsed;
        absorbed.path = other.path;
        absorbed.extraPaths = other.extraPaths;
        absorbed.filter = other.filter;
        items[containerRow].children.append(absorbed);
        relayout(items[containerRow]);
        items.removeAt(absorbRow);
        int row = containerRow;
        if (absorbRow < containerRow)
            --row;
        structural = true;
        return row;
    };

    if (isContainer(items.at(movedRow))) {
        // 拖动容器：深度重叠时吸收普通插件（不吸收容器），循环直到没有可吸收项
        int containerRow = movedRow;
        for (int guard = 0; guard < items.size() * 2 + 2; ++guard) {
            int absorbRow = -1;
            qreal bestDepth = threshold;
            const QRectF containerRect = rectOf(items.at(containerRow));
            for (int i = 0; i < items.size(); ++i) {
                if (i == containerRow || isContainer(items.at(i)))
                    continue;
                const DesktopPlacement::Overlap o =
                    DesktopPlacement::overlap(containerRect, rectOf(items.at(i)));
                if (DesktopPlacement::isDeepOverlap(o) && o.depth() > bestDepth) {
                    bestDepth = o.depth();
                    absorbRow = i;
                }
            }
            if (absorbRow < 0)
                break;
            containerRow = absorbInto(absorbRow, containerRow);
        }
        if (hasDragOrigin
            && tryReorderSlightOverlap(items, containerRow, dragOrigin, viewportWidth,
                                       viewportHeight)) {
            return;
        }
        QList<QRectF> others;
        others.reserve(items.size());
        for (int i = 0; i < items.size(); ++i) {
            if (i != containerRow)
                others.append(rectOf(items.at(i)));
        }
        const QRectF pushed = DesktopPlacement::pushOutOfAll(
            rectOf(items.at(containerRow)), others, viewport, DesktopSnap::kGap,
            DesktopSnap::kGap);
        items[containerRow].x = pushed.x();
        items[containerRow].y = pushed.y();
        return;
    }

    const QRectF movedRect = rectOf(items.at(movedRow));
    int containerTarget = -1;
    qreal containerDepth = threshold;
    // 普通插件拖到已有容器上且重叠深度 > 24px 时优先吸收进容器（取重叠最深者）
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow || !isContainer(items.at(i)))
            continue;
        const DesktopPlacement::Overlap o =
            DesktopPlacement::overlap(movedRect, rectOf(items.at(i)));
        if (DesktopPlacement::isDeepOverlap(o) && o.depth() > containerDepth) {
            containerDepth = o.depth();
            containerTarget = i;
        }
    }
    if (containerTarget >= 0) {
        const Item moved = items.at(movedRow);
        Child absorbed;
        absorbed.pluginId = moved.pluginId;
        absorbed.instanceId = moved.instanceId;
        absorbed.width = moved.width;
        absorbed.height = moved.height;
        absorbed.collapsed = moved.collapsed;
        absorbed.path = moved.path;
        absorbed.extraPaths = moved.extraPaths;
        absorbed.filter = moved.filter;
        items[containerTarget].children.append(absorbed);
        relayout(items[containerTarget]);
        items.removeAt(movedRow);
        int containerRow = movedRow < containerTarget ? containerTarget - 1 : containerTarget;
        structural = true;
        resolveContainerOverlaps(items, containerRow, viewportWidth, viewportHeight);
        return;
    }

    int standaloneTarget = -1;
    qreal standaloneDepth = threshold;
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow || isContainer(items.at(i)))
            continue;
        const DesktopPlacement::Overlap o =
            DesktopPlacement::overlap(movedRect, rectOf(items.at(i)));
        if (DesktopPlacement::isDeepOverlap(o) && o.depth() > standaloneDepth) {
            standaloneDepth = o.depth();
            standaloneTarget = i;
        }
    }
    const PluginRegistry::PluginInfo *cinfo = containerPluginInfo();
    const QString containerInstanceId =
        standaloneTarget >= 0 && cinfo ? m_registry->installInstance(cinfo->id) : QString();
    if (standaloneTarget >= 0 && cinfo && !containerInstanceId.isEmpty()) {
        // 自动创建容器只收纳触发创建的这两个普通插件，按原顶层顺序作为子项顺序；
        // 新容器若压到其它顶层项，保持容器位置并把其它项弹开（见 resolveNewContainerOverlaps）
        const int first = qMin(movedRow, standaloneTarget);
        const int second = qMax(movedRow, standaloneTarget);
        const Item a = items.at(first);
        const Item b = items.at(second);
        Item container;
        container.pluginId = cinfo->id;
        container.instanceId = containerInstanceId;
        Child firstChild;
        firstChild.pluginId = a.pluginId;
        firstChild.instanceId = a.instanceId;
        firstChild.width = a.width;
        firstChild.height = a.height;
        firstChild.collapsed = a.collapsed;
        firstChild.path = a.path;
        firstChild.extraPaths = a.extraPaths;
        firstChild.filter = a.filter;
        container.children.append(firstChild);
        Child secondChild;
        secondChild.pluginId = b.pluginId;
        secondChild.instanceId = b.instanceId;
        secondChild.width = b.width;
        secondChild.height = b.height;
        secondChild.collapsed = b.collapsed;
        secondChild.path = b.path;
        secondChild.extraPaths = b.extraPaths;
        secondChild.filter = b.filter;
        container.children.append(secondChild);
        const QRectF bbox = rectOf(a).united(rectOf(b));
        container.x = bbox.x();
        container.y = bbox.y();
        relayout(container);
        const QRectF clamped = DesktopPlacement::clampToViewport(
            rectOf(container), viewport, DesktopSnap::kGap);
        container.x = clamped.x();
        container.y = clamped.y();
        items.removeAt(second);
        items.removeAt(first);
        items.insert(first, container);
        const int containerRow = first;
        structural = true;
        resolveNewContainerOverlaps(items, containerRow, viewportWidth, viewportHeight);
        return;
    }

    if (hasDragOrigin
        && tryReorderSlightOverlap(items, movedRow, dragOrigin, viewportWidth, viewportHeight)) {
        return;
    }

    QList<QRectF> others;
    others.reserve(items.size());
    for (int i = 0; i < items.size(); ++i) {
        if (i != movedRow)
            others.append(rectOf(items.at(i)));
    }
    const QRectF pushed = DesktopPlacement::pushOutOfAll(
        rectOf(items.at(movedRow)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
    items[movedRow].x = pushed.x();
    items[movedRow].y = pushed.y();
}

bool DesktopLayout::tryReorderSlightOverlap(QList<Item> &items, int movedRow,
                                            const QPointF &dragOrigin, qreal viewportWidth,
                                            qreal viewportHeight) const
{
    // 轻微重叠（8px < 深度 ≤ 24px）且拖动过程中跨过对方中心时，被拖项占据对方原左上角位置，
    // 对方按拖动来向紧邻排在其右/下方或左/上方，保持 8px 间距
    if (movedRow < 0 || movedRow >= items.size() || !qIsFinite(dragOrigin.x())
        || !qIsFinite(dragOrigin.y()))
        return false;

    const QRectF movedRect = itemRect(items.at(movedRow));
    const QPointF originCenter = dragOrigin
                                 + QPointF(movedRect.width() * 0.5, movedRect.height() * 0.5);
    const QPointF movedCenter = movedRect.center();
    int targetRow = -1;
    qreal bestDepth = 0.0;
    bool targetHorizontal = false;
    bool targetAfter = false;
    for (int i = 0; i < items.size(); ++i) {
        if (i == movedRow)
            continue;
        const QRectF otherRect = itemRect(items.at(i));
        const DesktopPlacement::Overlap overlap =
            DesktopPlacement::overlap(movedRect, otherRect);
        if (!DesktopPlacement::isSlightOverlap(overlap)
            || overlap.depth() <= DesktopPlacement::kGap + 0.01)
            continue;
        const QPointF otherCenter = otherRect.center();
        const bool crossedX =
            (originCenter.x() - otherCenter.x()) * (movedCenter.x() - otherCenter.x()) < 0.0;
        const bool crossedY =
            (originCenter.y() - otherCenter.y()) * (movedCenter.y() - otherCenter.y()) < 0.0;
        if (!crossedX && !crossedY)
            continue;
        if (targetRow < 0 || overlap.depth() > bestDepth) {
            bestDepth = overlap.depth();
            targetRow = i;
            targetHorizontal = crossedX && (!crossedY || overlap.width <= overlap.height);
            targetAfter = targetHorizontal ? originCenter.x() > otherCenter.x()
                                           : originCenter.y() > otherCenter.y();
        }
    }
    if (targetRow < 0)
        return false;

    const QSizeF viewport(qMax<qreal>(0.0, viewportWidth), qMax<qreal>(0.0, viewportHeight));
    const QRectF targetOriginalRect = itemRect(items.at(targetRow));
    const QPointF targetPos(targetOriginalRect.x(), targetOriginalRect.y());
    items[movedRow].x = targetPos.x();
    items[movedRow].y = targetPos.y();
    const QRectF placedRect = itemRect(items.at(movedRow));
    if (targetHorizontal) {
        items[targetRow].y = placedRect.y();
        items[targetRow].x = targetAfter
                                 ? placedRect.x() + placedRect.width() + DesktopSnap::kGap
                                 : placedRect.x() - DesktopSnap::kGap - targetOriginalRect.width();
    } else {
        items[targetRow].x = placedRect.x();
        items[targetRow].y = targetAfter
                                 ? placedRect.y() + placedRect.height() + DesktopSnap::kGap
                                 : placedRect.y() - DesktopSnap::kGap - targetOriginalRect.height();
    }

    const QRectF movedClamped = DesktopPlacement::clampToViewport(
        itemRect(items.at(movedRow)), viewport, DesktopSnap::kGap);
    items[movedRow].x = movedClamped.x();
    items[movedRow].y = movedClamped.y();
    const QRectF targetClamped = DesktopPlacement::clampToViewport(
        itemRect(items.at(targetRow)), viewport, DesktopSnap::kGap);
    items[targetRow].x = targetClamped.x();
    items[targetRow].y = targetClamped.y();
    if (DesktopPlacement::overlap(itemRect(items.at(targetRow)), itemRect(items.at(movedRow)))
            .intersects()) {
        const QRectF pushed = DesktopPlacement::pushApart(
            itemRect(items.at(targetRow)), itemRect(items.at(movedRow)), viewport,
            DesktopSnap::kGap, DesktopSnap::kGap);
        items[targetRow].x = pushed.x();
        items[targetRow].y = pushed.y();
    }
    return true;
}

void DesktopLayout::resolveContainerOverlaps(QList<Item> &items, int containerRow,
                                             qreal viewportWidth, qreal viewportHeight)
{
    // 已有容器吸收新子项后若溢出/压到其它顶层项，移动容器自身按 8px 间距弹开
    if (containerRow < 0 || containerRow >= items.size() || !isContainer(items.at(containerRow)))
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [this](const Item &item) {
        return itemRect(item);
    };
    QList<QRectF> others;
    others.reserve(items.size());
    for (int i = 0; i < items.size(); ++i) {
        if (i != containerRow)
            others.append(rectOf(items.at(i)));
    }
    const QRectF pushed = DesktopPlacement::pushOutOfAll(
        rectOf(items.at(containerRow)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
    items[containerRow].x = pushed.x();
    items[containerRow].y = pushed.y();
}

void DesktopLayout::resolveNewContainerOverlaps(QList<Item> &items, int containerRow,
                                                qreal viewportWidth, qreal viewportHeight)
{
    // 自动创建的新容器位置固定，压到的其它顶层项逐个推离（不吸收它们）
    if (containerRow < 0 || containerRow >= items.size() || !isContainer(items.at(containerRow)))
        return;
    const QSizeF viewport(viewportWidth, viewportHeight);
    const auto rectOf = [this](const Item &item) {
        return itemRect(item);
    };
    const QRectF containerRect = rectOf(items.at(containerRow));
    for (int i = 0; i < items.size(); ++i) {
        if (i == containerRow
            || !DesktopPlacement::overlap(rectOf(items.at(i)), containerRect).intersects())
            continue;
        QList<QRectF> others;
        others.reserve(items.size() - 1);
        for (int j = 0; j < items.size(); ++j) {
            if (j != i)
                others.append(j == containerRow ? containerRect : rectOf(items.at(j)));
        }
        const QRectF pushed = DesktopPlacement::pushOutOfAll(
            rectOf(items.at(i)), others, viewport, DesktopSnap::kGap, DesktopSnap::kGap);
        items[i].x = pushed.x();
        items[i].y = pushed.y();
    }
}

void DesktopLayout::flushCommit(bool commit)
{
    if (commit && m_dirty) {
        save();
        m_dirty = false;
    }
}

QString DesktopLayout::displayNameFor(const QString &instanceId, const QString &pluginId,
                                      const QString &path) const
{
    // 带本地路径的文件/文件夹插件显示真实名称（路径失效也保留原名称），其余使用清单本地化名称
    if (!path.isEmpty() && usesFileIconFor(instanceId, pluginId)) {
        const QString fileName = QFileInfo(path).fileName();
        if (!fileName.isEmpty())
            return fileName;
    }
    const QString instanceName = m_registry->localizedInstanceName(instanceId);
    if (!instanceName.isEmpty())
        return instanceName;
    return m_registry->localizedName(pluginId);
}

QVariantMap DesktopLayout::rectToMap(const QRectF &rect)
{
    return {
        {QStringLiteral("x"), rect.x()},
        {QStringLiteral("y"), rect.y()},
        {QStringLiteral("width"), rect.width()},
        {QStringLiteral("height"), rect.height()},
    };
}

qreal DesktopLayout::cardLabelExtraHeight(const QString &instanceId, const QString &pluginId,
                                          const QString &path, qreal width, qreal height) const
{
    // 仅文件/文件夹图标卡片态（无标题栏）展示名称换行；文件夹进入列表态后名称在标题栏，不参与增高
    if (!usesFileIconFor(instanceId, pluginId)
        || titleBarVisibleFor(instanceId, pluginId, width, height))
        return 0.0;
    const QString name = displayNameFor(instanceId, pluginId, path);
    const QString key = name + QLatin1Char('\x1f') + QString::number(width);
    const auto cached = m_labelExtraCache.constFind(key);
    if (cached != m_labelExtraCache.constEnd())
        return cached.value();
    const qreal extra = wrappedCardLabelExtraHeight(name, width);
    m_labelExtraCache.insert(key, extra);
    return extra;
}

qreal DesktopLayout::effectiveHeight(const Item &item) const
{
    // 有效高度：折叠且显示标题栏时收缩为标题栏高度；图标卡片名称换行时向下增加额外行高（不改原始尺寸）
    if (item.collapsed
        && titleBarVisibleFor(item.instanceId, item.pluginId, item.width, item.height))
        return kPluginHeader;
    return item.height
           + cardLabelExtraHeight(item.instanceId, item.pluginId, item.path, item.width,
                                  item.height);
}

qreal DesktopLayout::effectiveChildHeight(const Child &child) const
{
    if (child.collapsed
        && titleBarVisibleFor(child.instanceId, child.pluginId, child.width, child.height))
        return kPluginHeader;
    return child.height
           + cardLabelExtraHeight(child.instanceId, child.pluginId, child.path, child.width,
                                  child.height);
}

QRectF DesktopLayout::itemRect(const Item &item) const
{
    return QRectF(item.x, item.y, item.width, effectiveHeight(item));
}

void DesktopLayout::load()
{
    // 加载规则：静默跳过非法/未知/缺失项；按 instanceId 查实例，旧数据缺 instanceId 时从模板安装并回写；
    // 容器不足两个子项时析构为顶层且不创建容器实例；不显示标题栏的插件清除折叠标记。
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    // 迁移回写调用 save() 时需先关闭读取句柄，避免 Windows 上 QSaveFile 替换同名文件失败
    file.close();
    if (!document.isObject())
        return;

    bool migrated = false;
    // 解析条目对应的实例：内置插件不持久化 instanceId 也不复制模板；
    // 普通插件已有 instanceId 必须存在且清单 id 与 pluginId 一致，
    // 旧数据缺 instanceId 时复制模板生成唯一实例并记录新目录名（供失败回滚与迁移回写）
    const auto resolveInstance = [this, &migrated](
                                     const QJsonObject &object, const QString &pluginId,
                                     bool allowContainer,
                                     QString *installedInstanceId) -> const PluginRegistry::PluginInfo * {
        if (installedInstanceId)
            installedInstanceId->clear();
        const PluginRegistry::PluginInfo *base = baseInfoFor(pluginId);
        if (!base || (!allowContainer && base->isContainer))
            return nullptr;
        const QString instanceId = object.value(QStringLiteral("instanceId")).toString();
        if (base->isBuiltin) {
            if (!instanceId.isEmpty())
                return nullptr;
            return base;
        }
        if (!instanceId.isEmpty()) {
            const PluginRegistry::PluginInfo *info = m_registry->instanceInfo(instanceId);
            if (!info || info->id != pluginId)
                return nullptr;
            return info;
        }
        const QString installed = m_registry->installInstance(pluginId);
        if (installed.isEmpty())
            return nullptr;
        const PluginRegistry::PluginInfo *info = m_registry->instanceInfo(installed);
        if (!info) {
            m_registry->removeInstance(installed);
            return nullptr;
        }
        migrated = true;
        if (installedInstanceId)
            *installedInstanceId = installed;
        return info;
    };
    // 容器被跳过/析构时清理其原有容器实例目录；返回是否确实移除了实例（需回写文件）
    const auto removeExistingContainerInstance = [this](const QJsonObject &object,
                                                        const QString &pluginId) {
        const QString instanceId = object.value(QStringLiteral("instanceId")).toString();
        if (instanceId.isEmpty())
            return false;
        const PluginRegistry::PluginInfo *info = m_registry->instanceInfo(instanceId);
        if (!info || info->id != pluginId || !info->isContainer)
            return false;
        m_registry->removeInstance(instanceId);
        return true;
    };

    const QJsonObject rootObject = document.object();
    // 页数由条目重新计算（旧 pageCount 字段忽略）；currentPage 缺省/负值/非数值回退 0，
    // 后续若指向空页或越界则打开末尾空页。
    const QJsonValue currentPageValue = rootObject.value(QStringLiteral("currentPage"));
    bool hasCurrentPage = false;
    int requestedCurrentPage = 0;
    if (currentPageValue.isDouble() && qIsFinite(currentPageValue.toDouble())
        && currentPageValue.toDouble() >= 0.0) {
        const double rawPage = currentPageValue.toDouble();
        hasCurrentPage = true;
        requestedCurrentPage = rawPage >= static_cast<double>(std::numeric_limits<int>::max())
                                   ? std::numeric_limits<int>::max()
                                   : qRound(rawPage);
    }

    const QJsonArray items = rootObject.value(QStringLiteral("items")).toArray();
    QHash<int, QList<Item>> loadedPages;
    const auto appendLoaded = [&loadedPages](int page, const Item &item) {
        loadedPages[page].append(item);
    };
    // 条目 page 缺省 0；负值/非数值按 0，超大值夹到 int 上限（页号仅用于升序压缩排序）
    const auto pageForObject = [](const QJsonObject &object) {
        const QJsonValue value = object.value(QStringLiteral("page"));
        if (!value.isDouble() || !qIsFinite(value.toDouble()))
            return 0;
        const double raw = value.toDouble();
        if (raw <= 0.0)
            return 0;
        if (raw >= static_cast<double>(std::numeric_limits<int>::max()))
            return std::numeric_limits<int>::max();
        return qRound(raw);
    };
    for (const QJsonValue &value : items) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        const QString pluginId = object.value(QStringLiteral("pluginId")).toString();
        const PluginRegistry::PluginInfo *baseInfo = baseInfoFor(pluginId);
        if (!baseInfo)
            continue;
        const QJsonValue xValue = object.value(QStringLiteral("x"));
        const QJsonValue yValue = object.value(QStringLiteral("y"));
        if (!xValue.isDouble() || !yValue.isDouble())
            continue;
        const qreal x = xValue.toDouble();
        const qreal y = yValue.toDouble();
        if (!qIsFinite(x) || !qIsFinite(y))
            continue;
        const int itemPage = pageForObject(object);

        if (baseInfo->isContainer) {
            QList<Child> parsedChildren;
            QStringList installedChildIds;
            const QJsonArray children = object.value(QStringLiteral("children")).toArray();
            for (const QJsonValue &childValue : children) {
                if (!childValue.isObject())
                    continue;
                const QJsonObject childObject = childValue.toObject();
                const QString childId =
                    childObject.value(QStringLiteral("pluginId")).toString();
                QString installedChildId;
                const PluginRegistry::PluginInfo *childInfo =
                    resolveInstance(childObject, childId, false, &installedChildId);
                if (!childInfo)
                    continue;
                qreal childWidth = childInfo->width;
                qreal childHeight = childInfo->height;
                if (childInfo->resizable) {
                    const QJsonValue wValue = childObject.value(QStringLiteral("width"));
                    const QJsonValue hValue = childObject.value(QStringLiteral("height"));
                    if (wValue.isDouble())
                        childWidth = clampPersistedSize(wValue.toDouble(), childInfo->width,
                                                        childInfo->minWidth, childInfo->maxWidth);
                    if (hValue.isDouble())
                        childHeight = clampPersistedSize(hValue.toDouble(), childInfo->height,
                                                         childInfo->minHeight,
                                                         childInfo->maxHeight);
                }
                Child child;
                child.pluginId = childId;
                child.instanceId = childInfo->instanceId;
                child.width = childWidth;
                child.height = childHeight;
                child.collapsed = childObject.value(QStringLiteral("collapsed")).toBool(false);
                if (!titleBarVisibleFor(child.instanceId, child.pluginId, child.width,
                                        child.height))
                    child.collapsed = false;
                child.path = childObject.value(QStringLiteral("path")).toString();
                if (childId == QStringLiteral("folder")) {
                    // 多目录优先读取 paths 数组（首项为主目录）；旧数据仅 path 时保持单目录
                    const QStringList paths = folderPathsFromJson(childObject, child.path);
                    if (!paths.isEmpty()) {
                        child.path = paths.first();
                        child.extraPaths = paths.mid(1);
                    }
                    if (childObject.value(QStringLiteral("filter")).isObject()) {
                        child.filter = folderFilterFromJson(
                            childObject.value(QStringLiteral("filter")).toObject());
                    }
                }
                if (!installedChildId.isEmpty())
                    installedChildIds.append(installedChildId);
                parsedChildren.append(child);
            }
            if (parsedChildren.isEmpty()) {
                if (removeExistingContainerInstance(object, pluginId))
                    migrated = true;
                continue;
            }
            if (parsedChildren.size() == 1) {
                // 旧数据/异常数据中的单子项容器按顶层插件恢复，位置取容器原坐标，不创建容器实例
                if (removeExistingContainerInstance(object, pluginId))
                    migrated = true;
                Item containerItem;
                containerItem.pluginId = pluginId;
                containerItem.x = x;
                containerItem.y = y;
                containerItem.children = parsedChildren;
                appendLoaded(itemPage, dissolveContainer(containerItem));
                continue;
            }
            QString installedContainerId;
            const PluginRegistry::PluginInfo *containerInfo =
                resolveInstance(object, pluginId, true, &installedContainerId);
            if (!containerInfo) {
                // 容器实例无效时不保留已为旧数据子项安装的实例，避免遗留孤儿目录
                for (const QString &childInstanceId : installedChildIds)
                    m_registry->removeInstance(childInstanceId);
                continue;
            }
            Item item;
            item.pluginId = pluginId;
            item.instanceId = containerInfo->instanceId;
            item.x = x;
            item.y = y;
            item.collapsed = object.value(QStringLiteral("collapsed")).toBool(false);
            item.children = parsedChildren;
            relayout(item);
            if (!titleBarVisibleFor(item.instanceId, item.pluginId, item.width, item.height))
                item.collapsed = false;
            appendLoaded(itemPage, item);
            continue;
        }

        QString installedInstanceId;
        const PluginRegistry::PluginInfo *info =
            resolveInstance(object, pluginId, false, &installedInstanceId);
        if (!info)
            continue;
        qreal width = info->width;
        qreal height = info->height;
        // 固定尺寸插件忽略持久化宽高，始终使用清单默认尺寸
        if (info->resizable) {
            const QJsonValue wValue = object.value(QStringLiteral("width"));
            const QJsonValue hValue = object.value(QStringLiteral("height"));
            if (wValue.isDouble())
                width = clampPersistedSize(wValue.toDouble(), info->width, info->minWidth,
                                           info->maxWidth);
            if (hValue.isDouble())
                height = clampPersistedSize(hValue.toDouble(), info->height, info->minHeight,
                                            info->maxHeight);
        }
        Item item;
        item.pluginId = pluginId;
        item.instanceId = info->instanceId;
        item.path = object.value(QStringLiteral("path")).toString();
        if (pluginId == QStringLiteral("folder")) {
            const QStringList paths = folderPathsFromJson(object, item.path);
            if (!paths.isEmpty()) {
                item.path = paths.first();
                item.extraPaths = paths.mid(1);
            }
            if (object.value(QStringLiteral("filter")).isObject()) {
                item.filter =
                    folderFilterFromJson(object.value(QStringLiteral("filter")).toObject());
            }
        }
        item.x = x;
        item.y = y;
        item.width = width;
        item.height = height;
        item.collapsed = object.value(QStringLiteral("collapsed")).toBool(false);
        if (!titleBarVisibleFor(item.instanceId, item.pluginId, width, height))
            item.collapsed = false;
        appendLoaded(itemPage, item);
    }
    // 非空旧页按 page 升序压缩为连续有插件页 0..N-1，末尾始终追加一个空页 N
    QList<int> occupiedPages;
    for (auto it = loadedPages.cbegin(); it != loadedPages.cend(); ++it) {
        if (!it.value().isEmpty())
            occupiedPages.append(it.key());
    }
    std::sort(occupiedPages.begin(), occupiedPages.end());
    QList<QList<Item>> filledPages;
    filledPages.reserve(occupiedPages.size());
    for (int oldPage : occupiedPages)
        filledPages.append(loadedPages.value(oldPage));
    const int filledCount = static_cast<int>(filledPages.size());
    int resolvedCurrentPage = 0;
    if (hasCurrentPage) {
        const int matchedIndex = occupiedPages.indexOf(requestedCurrentPage);
        // 当前页对应原非空页则映射到压缩后页号；原为空页/越界则打开末尾空页
        resolvedCurrentPage = matchedIndex >= 0 ? matchedIndex : filledCount;
    }
    m_pageCount = filledCount + 1;
    m_currentPage = qBound(0, resolvedCurrentPage, m_pageCount - 1);
    m_items = m_currentPage < filledCount ? filledPages.value(m_currentPage) : QList<Item>();
    m_inactivePages.clear();
    for (int page = 0; page < m_pageCount; ++page) {
        if (page == m_currentPage)
            continue;
        m_inactivePages.insert(page, page < filledCount ? filledPages.value(page) : QList<Item>());
    }
    if (migrated)
        save();
}

void DesktopLayout::save() const
{
    // 写 version=2；根 pageCount 为派生值（有插件页数 + 1，末尾始终一个空页），currentPage 为当前页，
    // 条目不写 page 表示第 0 页、其余仅在 page>0 时写入；容器只存 children 不存宽高（由子项推导）；
    // collapsed 仅在插件显示标题栏且为 true 时写入；文件夹多目录时写 paths 数组（首项与 path 相同）
    const auto writeFolderPaths = [](QJsonObject &object, const QString &path,
                                     const QStringList &extraPaths) {
        if (path.isEmpty() || extraPaths.isEmpty())
            return;
        QJsonArray paths;
        paths.append(path);
        for (const QString &extra : extraPaths)
            paths.append(extra);
        object.insert(QStringLiteral("paths"), paths);
    };
    QJsonArray items;
    // 当前页与其它页扁平写入同一 items 数组，依靠 page 字段区分所属桌面页
    const auto appendPageItems = [&](const QList<Item> &pageItems, int page) {
        for (const Item &item : pageItems) {
            QJsonObject object;
            object.insert(QStringLiteral("pluginId"), item.pluginId);
            if (!item.instanceId.isEmpty())
                object.insert(QStringLiteral("instanceId"), item.instanceId);
            if (page > 0)
                object.insert(QStringLiteral("page"), page);
            object.insert(QStringLiteral("x"), item.x);
            object.insert(QStringLiteral("y"), item.y);
            // 仅文件/文件夹插件持久化本地绝对路径（真实名称与系统图标来源）；文件夹额外持久化非默认过滤条件
            if (usesFileIconFor(item.instanceId, item.pluginId) && !item.path.isEmpty())
                object.insert(QStringLiteral("path"), item.path);
            if (item.pluginId == QStringLiteral("folder")) {
                writeFolderPaths(object, item.path, item.extraPaths);
                if (item.filter != FolderFilter{})
                    object.insert(QStringLiteral("filter"), folderFilterToJson(item.filter));
            }
            if (item.collapsed
                && titleBarVisibleFor(item.instanceId, item.pluginId, item.width, item.height))
                object.insert(QStringLiteral("collapsed"), true);
            if (isContainer(item)) {
                if (item.children.size() < 2)
                    continue;
                QJsonArray children;
                for (const Child &child : item.children) {
                    QJsonObject childObject;
                    childObject.insert(QStringLiteral("pluginId"), child.pluginId);
                    if (!child.instanceId.isEmpty())
                        childObject.insert(QStringLiteral("instanceId"), child.instanceId);
                    childObject.insert(QStringLiteral("width"), child.width);
                    childObject.insert(QStringLiteral("height"), child.height);
                    if (usesFileIconFor(child.instanceId, child.pluginId)
                        && !child.path.isEmpty())
                        childObject.insert(QStringLiteral("path"), child.path);
                    if (child.pluginId == QStringLiteral("folder")) {
                        writeFolderPaths(childObject, child.path, child.extraPaths);
                        if (child.filter != FolderFilter{})
                            childObject.insert(QStringLiteral("filter"),
                                               folderFilterToJson(child.filter));
                    }
                    if (child.collapsed
                        && titleBarVisibleFor(child.instanceId, child.pluginId, child.width,
                                              child.height))
                        childObject.insert(QStringLiteral("collapsed"), true);
                    children.append(childObject);
                }
                object.insert(QStringLiteral("children"), children);
            } else {
                object.insert(QStringLiteral("width"), item.width);
                object.insert(QStringLiteral("height"), item.height);
            }
            items.append(object);
        }
    };
    for (int page = 0; page < m_pageCount; ++page) {
        const QList<Item> &pageItems =
            page == m_currentPage ? m_items : m_inactivePages.value(page);
        appendPageItems(pageItems, page);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("pageCount"), m_pageCount);
    root.insert(QStringLiteral("currentPage"), m_currentPage);
    root.insert(QStringLiteral("items"), items);

    // QSaveFile 原子替换，避免写盘中断损坏 desktop.json
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.commit();
}
