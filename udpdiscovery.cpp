#include "udpdiscovery.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QHostAddress>
#include <QDebug>

static constexpr quint16 DISCOVERY_PORT = 45678;
static const QByteArray DIS_REQ_PREFIX("P2P_DISCOVER_REQ:");
static const QByteArray DIS_RESP_PREFIX("P2P_DISCOVER_RESP:");
static const QByteArray CON_REQ_PREFIX("P2P_CONNECT_REQ:");
static const QByteArray CON_RESP_PREFIX("P2P_CONNECT_RESP:");

UdpDiscovery::UdpDiscovery(QObject *parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    , m_port(DISCOVERY_PORT)
    , m_hostname(QHostInfo::localHostName())
{
    // Bind to the discovery port to receive broadcasts
    m_socket->bind(m_port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);

    connect(m_socket, &QUdpSocket::readyRead, this, &UdpDiscovery::onReadyRead);
}

UdpDiscovery::~UdpDiscovery()
{
}

void UdpDiscovery::sendDiscoveryBroadcast()
{
    QByteArray payload = DIS_REQ_PREFIX + m_hostname.toUtf8();
    m_socket->writeDatagram(payload, QHostAddress::Broadcast, m_port);
    // Send to loopback so local instances (or self) can discover each other
    m_socket->writeDatagram(payload, QHostAddress::LocalHost, m_port);
}

void UdpDiscovery::sendConnectReq(const QString &ip, quint16 tcpPort)
{
    // Format: CON_REQ:<hostname>:<tcpPort>
    QByteArray payload = CON_REQ_PREFIX + m_hostname.toUtf8() + ":" + QByteArray::number(tcpPort);
    m_socket->writeDatagram(payload, QHostAddress(ip), m_port);
}

void UdpDiscovery::sendConnectResponse(bool accept, const QHostAddress &peerIp, quint16 peerUdpPort, quint16 tcpPort)
{
    QByteArray response = CON_RESP_PREFIX;

    if (accept) {
        response += "accept:" + QByteArray::number(tcpPort);
    } else {
        response += "refuse";
    }

    m_socket->writeDatagram(response, peerIp, peerUdpPort);
}

void UdpDiscovery::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray buffer;
        buffer.resize(static_cast<int>(m_socket->pendingDatagramSize()));
        QHostAddress senderAddr;
        quint16 senderPort;

        m_socket->readDatagram(buffer.data(), buffer.size(), &senderAddr, &senderPort);

        if (buffer.startsWith(DIS_REQ_PREFIX)) {
            // Received a discovery request — send our info back to the requester
            QString localIP = getLocalIP();

            if (localIP.isEmpty()) {
                continue;
            }
            qDebug() << "received discovery req from" << senderAddr.toString();
            QByteArray response = DIS_RESP_PREFIX + m_hostname.toUtf8() + ":" + localIP.toUtf8();
            m_socket->writeDatagram(response, senderAddr, senderPort);
        } else if (buffer.startsWith(DIS_RESP_PREFIX)) {
            // Received a discovery response — extract name and IP
            QByteArray payload = buffer.mid(DIS_RESP_PREFIX.size());
            qDebug() << "received discovery resp";
            int colonPos = payload.lastIndexOf(':');
            if (colonPos > 0) {
                QString name = QString::fromUtf8(payload.left(colonPos));
                QString ip = QString::fromUtf8(payload.mid(colonPos + 1));

                emit deviceDiscovered(name, ip);
            }
        } else if (buffer.startsWith(CON_REQ_PREFIX)) {
            // Received a connect request — notify MainWindow to let user decide
            // Format: <hostname>:<tcpPort>
            QByteArray payload = buffer.mid(CON_REQ_PREFIX.size());
            int colonPos = payload.lastIndexOf(':');
            if (colonPos > 0) {
                QString hostname = QString::fromUtf8(payload.left(colonPos));
                quint16 peerTcpPort = static_cast<quint16>(
                    QByteArrayView(payload.mid(colonPos + 1)).toUInt());
                emit connectRequested(hostname, peerTcpPort, senderAddr, senderPort);
            }
        } else if (buffer.startsWith(CON_RESP_PREFIX)) {
            // Received a connect response
            QByteArray payload = buffer.mid(CON_RESP_PREFIX.size());
            if (payload.startsWith("accept:")) {
                // Format: accept:<tcpPort>
                quint16 peerTcpPort = static_cast<quint16>(
                    QByteArrayView(payload.mid(7)).toUInt());
                emit deviceConnected(peerTcpPort, senderAddr);
                qDebug() << "connection accepted, peer TCP port:" << peerTcpPort;
            } else {
                emit connectionRefused(senderAddr);
                qDebug() << "connection refused by" << senderAddr.toString();
            }
        }
    }
}

QString UdpDiscovery::getLocalIP() const
{
    const QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress &addr : addresses) {
        if (addr != QHostAddress::LocalHost && addr.protocol() == QAbstractSocket::IPv4Protocol) {
            return addr.toString();
        }
    }
    return QString();
}
