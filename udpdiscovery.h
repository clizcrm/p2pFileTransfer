#ifndef UDPDISCOVERY_H
#define UDPDISCOVERY_H

#include <QObject>
#include <QUdpSocket>
#include <QHostInfo>
#include <QNetworkInterface>

class UdpDiscovery : public QObject
{
    Q_OBJECT

public:
    explicit UdpDiscovery(QObject *parent = nullptr);
    ~UdpDiscovery();

    void sendDiscoveryBroadcast();
    void sendConnectReq(const QString &ip, quint16 tcpPort);
    void sendConnectResponse(bool accept, const QHostAddress &peerIp, quint16 peerUdpPort, quint16 tcpPort);

signals:
    void deviceDiscovered(const QString &name, const QString &ip);
    // port: 对端的 TCP 监听端口, ip: 对端的 IP 地址
    void deviceConnected(quint16 port, const QHostAddress &ip);
    void connectionRefused(const QHostAddress &ip);
    void connectRequested(const QString &hostname, quint16 peerTcpPort,
                          const QHostAddress &peerIp, quint16 peerUdpPort);

private slots:
    void onReadyRead();

private:
    QString getLocalIP() const;

    QUdpSocket *m_socket;
    quint16 m_port;
    QString m_hostname;
};

#endif // UDPDISCOVERY_H
