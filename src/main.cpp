#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QApplication app(argc, argv);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QQmlApplicationEngine engine;
    engine.loadFromModule("TeakDesk", "MainWindow");
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
