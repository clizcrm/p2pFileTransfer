#include "mainwindow.h"

#include <QApplication>
#include <QNetworkProxy>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    // VPN 等软件会在系统安装代理配置，导致 QTcpSocket 报 "proxy is invalid"
    QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);
    MainWindow w;
    w.show();
    return a.exec();
}
