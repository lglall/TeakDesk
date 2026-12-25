#include "core/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace {

constexpr auto kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto kValueName = "TeakDesk";

} // namespace

bool AutoStart::setEnabled(bool enabled)
{
    // 仅操作当前用户 HKCU 的 Run 键，避免修改系统级注册表；路径加引号兼容空格
    QSettings run(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    if (enabled) {
        const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        run.setValue(QString::fromLatin1(kValueName), QStringLiteral("\"%1\"").arg(exe));
    } else {
        run.remove(QString::fromLatin1(kValueName));
    }
    run.sync();
    return run.status() == QSettings::NoError;
}

bool AutoStart::isEnabled()
{
    QSettings run(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    return run.contains(QString::fromLatin1(kValueName));
}
