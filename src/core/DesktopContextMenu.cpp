#include "DesktopContextMenu.h"

#include <QAction>
#include <QCoreApplication>
#include <QCursor>
#include <QHash>
#include <QMenu>
#include <QWindow>

DesktopContextMenuResult DesktopContextMenu::show(QWindow *owner,
                                                  const QList<SystemNewType> &newTypes)
{
    Q_UNUSED(owner)
    QMenu menu;
    QAction *refreshAction =
        menu.addAction(QCoreApplication::translate("DesktopContextMenu", "Refresh"));
    QMenu *newMenu = menu.addMenu(QCoreApplication::translate("DesktopContextMenu", "New"));
    QAction *folderAction =
        newMenu->addAction(QCoreApplication::translate("DesktopContextMenu", "Folder"));

    QHash<QAction *, SystemNewType> fileActions;
    if (!newTypes.isEmpty()) {
        newMenu->addSeparator();
        for (const SystemNewType &type : newTypes) {
            const QString label = QStringLiteral("%1 (.%2)").arg(type.displayName).arg(type.extension);
            QAction *action = newMenu->addAction(label);
            fileActions.insert(action, type);
        }
    }

    QAction *settingsAction =
        menu.addAction(QCoreApplication::translate("DesktopContextMenu", "Settings"));

    QAction *chosen = menu.exec(QCursor::pos());
    DesktopContextMenuResult result;
    if (!chosen)
        return result;
    if (chosen == refreshAction) {
        result.action = DesktopContextMenuResult::Action::Refresh;
    } else if (chosen == folderAction) {
        result.action = DesktopContextMenuResult::Action::NewFolder;
    } else if (fileActions.contains(chosen)) {
        const SystemNewType type = fileActions.value(chosen);
        result.action = DesktopContextMenuResult::Action::NewFile;
        result.extension = type.extension;
        result.displayName = type.displayName;
    } else if (chosen == settingsAction) {
        result.action = DesktopContextMenuResult::Action::Settings;
    }
    return result;
}
