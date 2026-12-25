#include "core/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {

constexpr auto kLaunchAgentLabel = "com.teakdesk.TeakDesk";

QString plistFilePath()
{
    return QDir::homePath() + QStringLiteral("/Library/LaunchAgents/%1.plist")
                                  .arg(QString::fromLatin1(kLaunchAgentLabel));
}

} // namespace

bool AutoStart::setEnabled(bool enabled)
{
    // LaunchAgent 按用户级 plist 注册；禁用即删除文件，重复禁用也视为成功
    const QString path = plistFilePath();
    if (!enabled)
        return !QFile::exists(path) || QFile::remove(path);

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    const QString exe = QCoreApplication::applicationFilePath().toHtmlEscaped();
    const QByteArray content =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
        "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n"
        "<dict>\n"
        "    <key>Label</key>\n"
        "    <string>com.teakdesk.TeakDesk</string>\n"
        "    <key>ProgramArguments</key>\n"
        "    <array>\n"
        "        <string>" + exe.toUtf8() + "</string>\n"
        "    </array>\n"
        "    <key>RunAtLoad</key>\n"
        "    <true/>\n"
        "    <key>KeepAlive</key>\n"
        "    <false/>\n"
        "</dict>\n"
        "</plist>\n";
    return file.write(content) == content.size();
}

bool AutoStart::isEnabled()
{
    return QFile::exists(plistFilePath());
}
