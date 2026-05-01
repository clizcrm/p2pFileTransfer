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

signals:
    void deviceDiscovered(const QString &name, const QString &ip);

private slots:
    void onReadyRead();

private:
    QString getLocalIP() const;

    QUdpSocket *m_socket;
    quint16 m_port;
    QString m_hostname;
};

#endif // UDPDISCOVERY_H
