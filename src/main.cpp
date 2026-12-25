#include <QApplication>
#include <QIcon>
#include <QQmlEngine>

#include "app/AppController.h"
#include "app/SingleInstanceGuard.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationName(QStringLiteral("TeakDesk"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QApplication app(argc, argv);
    // 关闭主窗口只隐藏到托盘，因此最后一个窗口关闭时不能退出进程
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/icons/app_64.png")));

    // 单实例守卫：已有实例时通过本地套接字激活它并直接退出当前进程
    SingleInstanceGuard guard;
    if (!guard.tryAcquire())
        return 0;

    QQmlEngine engine;
    // AppController 持有全部 C++ 服务并完成信号接线，生命周期与引擎一致
    AppController controller(&engine, &guard);
    controller.start();

    return app.exec();
}
