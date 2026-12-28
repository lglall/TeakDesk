#include "ShellContextMenu.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QUrl>
#include <QWindow>

namespace {

QStringList existingLocalPaths(const QStringList &paths)
{
    // 菜单只处理文件系统仍存在的文件或目录，规范为绝对路径并去重（保持输入顺序）
    QStringList result;
    for (const QString &raw : paths) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty())
            continue;
        const QFileInfo info(trimmed);
        if (!info.exists() || (!info.isFile() && !info.isDir()))
            continue;
        const QString absolute = QDir::cleanPath(info.absoluteFilePath());
        if (absolute.isEmpty() || result.contains(absolute))
            continue;
        result.append(absolute);
    }
    return result;
}

} // namespace

bool ShellContextMenu::showFallback(QWindow *owner, const QStringList &paths)
{
    // macOS/Linux 共享降级菜单：不依赖 QtQuick.Controls，不引入新模块；
    // 打开/显示于文件夹复用 QDesktopServices，复制路径复用 QApplication 剪贴板
    Q_UNUSED(owner)
    const QStringList existing = existingLocalPaths(paths);
    if (existing.isEmpty())
        return false;

    QMenu menu;
    QAction *openAction =
        menu.addAction(QCoreApplication::translate("ShellContextMenu", "Open"));
    QAction *revealAction =
        menu.addAction(QCoreApplication::translate("ShellContextMenu", "Show in Folder"));
    QAction *copyPathAction =
        menu.addAction(QCoreApplication::translate("ShellContextMenu", "Copy Path"));
    QAction *chosen = menu.exec(QCursor::pos());
    if (!chosen)
        return true;
    if (chosen == openAction) {
        for (const QString &path : existing)
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        return true;
    }
    if (chosen == revealAction) {
        const QFileInfo first(existing.first());
        const QString folderPath =
            first.isDir() ? first.absoluteFilePath() : first.absolutePath();
        if (!folderPath.isEmpty())
            QDesktopServices::openUrl(QUrl::fromLocalFile(folderPath));
        return true;
    }
    if (chosen == copyPathAction) {
        if (QClipboard *clipboard = QApplication::clipboard())
            clipboard->setText(existing.join(QLatin1Char('\n')));
    }
    return true;
}
