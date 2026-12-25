#include "core/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>

namespace {

QString autostartFilePath()
{
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return configDir + QStringLiteral("/autostart/teakdesk.desktop");
}

} // namespace

bool AutoStart::setEnabled(bool enabled)
{
    // XDG autostart：写入 ~/.config/autostart/teakdesk.desktop；Exec 路径加引号兼容空格
    const QString path = autostartFilePath();
    if (!enabled)
        return !QFile::exists(path) || QFile::remove(path);

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return false;

    const QString exe = QCoreApplication::applicationFilePath();
    QTextStream out(&file);
    out << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=TeakDesk\n"
        << "Exec=\"" << exe << "\"\n"
        << "X-GNOME-Autostart-enabled=true\n";
    return file.flush();
}

bool AutoStart::isEnabled()
{
    return QFile::exists(autostartFilePath());
}
