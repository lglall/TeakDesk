#include "DeskSdkFile.h"

#include "DeskSdkUtils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QVariantList>

DeskSdkFile::DeskSdkFile(QObject *parent)
    : QObject(parent)
{
}

QVariantMap DeskSdkFile::exists(const QString &path) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("exists"), QFileInfo::exists(resolved));
    return result;
}

QVariantMap DeskSdkFile::stat(const QString &path) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("path"), resolved);
    const QFileInfo info(resolved);
    const bool exists = info.exists();
    result.insert(QStringLiteral("exists"), exists);
    if (!exists)
        return result;

    result.insert(QStringLiteral("name"), info.fileName());
    result.insert(QStringLiteral("suffix"), info.suffix());
    result.insert(QStringLiteral("isFile"), info.isFile());
    result.insert(QStringLiteral("isDir"), info.isDir());
    result.insert(QStringLiteral("isSymlink"), info.isSymLink());
    result.insert(QStringLiteral("size"), info.size());
    result.insert(QStringLiteral("lastModified"), info.lastModified().toString(Qt::ISODate));
    result.insert(QStringLiteral("readable"), info.isReadable());
    result.insert(QStringLiteral("writable"), info.isWritable());
    return result;
}

QVariantMap DeskSdkFile::readText(const QString &path) const
{
    return readText(path, DeskSdkLimits::kDefaultReadBytes);
}

QVariantMap DeskSdkFile::readText(const QString &path, int maxBytes) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    const QFileInfo info(resolved);
    if (!info.exists())
        return DeskSdkUtils::makeError(tr("File does not exist: %1").arg(resolved));
    if (!info.isFile())
        return DeskSdkUtils::makeError(tr("Path is not a regular file: %1").arg(resolved));

    const int limit = DeskSdkUtils::clampInt(maxBytes, 1, DeskSdkLimits::kMaxReadBytes);
    if (info.size() > limit) {
        return DeskSdkUtils::makeError(
            tr("File is too large (%1 bytes, limit %2 bytes).").arg(info.size()).arg(limit));
    }

    QFile file(resolved);
    if (!file.open(QIODevice::ReadOnly)) {
        return DeskSdkUtils::makeError(
            tr("Failed to open file for reading: %1").arg(file.errorString()));
    }
    // 多读 1 字节用于检测读取期间文件增长导致的超限，避免一次性把超大文件读入内存
    const QByteArray data = file.read(static_cast<qint64>(limit) + 1);
    file.close();
    if (data.size() > limit) {
        return DeskSdkUtils::makeError(
            tr("File is too large (%1 bytes, limit %2 bytes).").arg(data.size()).arg(limit));
    }

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("text"), QString::fromUtf8(data));
    result.insert(QStringLiteral("size"), data.size());
    result.insert(QStringLiteral("path"), resolved);
    return result;
}

QVariantMap DeskSdkFile::writeText(const QString &path, const QString &text) const
{
    return writeText(path, text, true);
}

QVariantMap DeskSdkFile::writeText(const QString &path, const QString &text, bool createDirectories) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    const QFileInfo targetInfo(resolved);
    if (targetInfo.exists() && targetInfo.isDir())
        return DeskSdkUtils::makeError(tr("Path is a directory: %1").arg(resolved));

    const QByteArray data = text.toUtf8();
    if (data.size() > DeskSdkLimits::kMaxWriteBytes) {
        return DeskSdkUtils::makeError(
            tr("Text is too large to write (%1 bytes, limit %2 bytes).")
                .arg(data.size())
                .arg(DeskSdkLimits::kMaxWriteBytes));
    }

    const QString parentPath = targetInfo.absolutePath();
    const QDir parentDir(parentPath);
    if (!parentDir.exists()) {
        if (!createDirectories) {
            return DeskSdkUtils::makeError(
                tr("Parent directory does not exist: %1").arg(parentPath));
        }
        if (!QDir().mkpath(parentPath)) {
            return DeskSdkUtils::makeError(
                tr("Failed to create parent directory: %1").arg(parentPath));
        }
    }

    QSaveFile saveFile(resolved);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        return DeskSdkUtils::makeError(
            tr("Failed to open file for writing: %1").arg(saveFile.errorString()));
    }
    const qint64 written = saveFile.write(data);
    if (written != data.size()) {
        const QString writeError = saveFile.errorString();
        saveFile.cancelWriting();
        return DeskSdkUtils::makeError(
            tr("Failed to write file: %1").arg(writeError));
    }
    if (!saveFile.commit()) {
        return DeskSdkUtils::makeError(
            tr("Failed to commit file: %1").arg(saveFile.errorString()));
    }

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("bytesWritten"), written);
    result.insert(QStringLiteral("path"), resolved);
    return result;
}

QVariantMap DeskSdkFile::list(const QString &path) const
{
    return list(path, DeskSdkLimits::kDefaultListEntries);
}

QVariantMap DeskSdkFile::list(const QString &path, int maxEntries) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    const QFileInfo info(resolved);
    if (!info.exists())
        return DeskSdkUtils::makeError(tr("Directory does not exist: %1").arg(resolved));
    if (!info.isDir())
        return DeskSdkUtils::makeError(tr("Path is not a directory: %1").arg(resolved));

    const int limit = DeskSdkUtils::clampInt(maxEntries, 1, DeskSdkLimits::kMaxListEntries);
    const QDir dir(resolved);
    const QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

    QVariantList items;
    const int count = qMin(entries.size(), limit);
    items.reserve(count);
    for (int i = 0; i < count; ++i) {
        const QFileInfo &entry = entries.at(i);
        QVariantMap item;
        item.insert(QStringLiteral("name"), entry.fileName());
        item.insert(QStringLiteral("path"), entry.absoluteFilePath());
        item.insert(QStringLiteral("isDir"), entry.isDir());
        item.insert(QStringLiteral("isFile"), entry.isFile());
        item.insert(QStringLiteral("size"), entry.size());
        item.insert(QStringLiteral("lastModified"), entry.lastModified().toString(Qt::ISODate));
        items.append(item);
    }

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("path"), resolved);
    result.insert(QStringLiteral("entries"), items);
    result.insert(QStringLiteral("count"), count);
    result.insert(QStringLiteral("truncated"), entries.size() > limit);
    return result;
}

QVariantMap DeskSdkFile::mkdir(const QString &path) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    const QFileInfo info(resolved);
    if (info.exists()) {
        if (!info.isDir())
            return DeskSdkUtils::makeError(tr("Path exists and is not a directory: %1").arg(resolved));
        QVariantMap result = DeskSdkUtils::makeOk();
        result.insert(QStringLiteral("created"), false);
        result.insert(QStringLiteral("path"), resolved);
        return result;
    }

    if (!QDir().mkpath(resolved))
        return DeskSdkUtils::makeError(tr("Failed to create directory: %1").arg(resolved));

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("created"), true);
    result.insert(QStringLiteral("path"), resolved);
    return result;
}

QVariantMap DeskSdkFile::remove(const QString &path) const
{
    return remove(path, false);
}

QVariantMap DeskSdkFile::remove(const QString &path, bool recursive) const
{
    QString resolved;
    QString error;
    if (!DeskSdkUtils::resolveLocalPath(path, &resolved, &error))
        return DeskSdkUtils::makeError(error);

    // 根目录保护：任何情况下都不允许删除磁盘/文件系统根
    if (QDir(resolved).isRoot())
        return DeskSdkUtils::makeError(tr("Refusing to remove a filesystem root directory."));

    const QFileInfo info(resolved);
    const bool exists = QFileInfo::exists(resolved);
    // 断链符号链接 exists() 为 false，但 isSymLink() 可能为 true，需允许删除链接本身
    if (!exists && !info.isSymLink())
        return DeskSdkUtils::makeError(tr("Path does not exist: %1").arg(resolved));

    if (info.isDir() && !info.isSymLink()) {
        if (recursive) {
            QDir target(resolved);
            if (!target.removeRecursively())
                return DeskSdkUtils::makeError(tr("Failed to remove directory: %1").arg(resolved));
        } else if (!QDir().rmdir(resolved)) {
            return DeskSdkUtils::makeError(
                tr("Failed to remove directory (it may not be empty): %1").arg(resolved));
        }
    } else if (!QFile::remove(resolved)) {
        return DeskSdkUtils::makeError(tr("Failed to remove file: %1").arg(resolved));
    }

    return DeskSdkUtils::makeOk();
}
