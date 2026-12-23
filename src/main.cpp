#include <QApplication>
#include <QIcon>
#include <QQmlEngine>
#include <QQuickStyle>

#include "app/AppController.h"
#include "app/SingleInstanceGuard.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/icons/app_64.png")));

    SingleInstanceGuard guard;
    if (!guard.tryAcquire())
        return 0;

    QQmlEngine engine;
    AppController controller(&engine, &guard);
    controller.start();

    return app.exec();
}
