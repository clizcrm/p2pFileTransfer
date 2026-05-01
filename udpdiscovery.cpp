#include "udpdiscovery.h"

#include <QByteArray>
#include <QHostAddress>

static constexpr quint16 DISCOVERY_PORT = 45678;
static const QByteArray REQ_PREFIX("P2P_DISCOVER_REQ:");
static const QByteArray RESP_PREFIX("P2P_DISCOVER_RESP:");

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
    QByteArray payload = REQ_PREFIX + m_hostname.toUtf8();
    m_socket->writeDatagram(payload, QHostAddress::Broadcast, m_port);

    // Also send directly to local IP so other instances on the same machine
    // can receive it (Windows does not loop back 255.255.255.255 broadcasts).
    QString localIP = getLocalIP();
    if (!localIP.isEmpty()) {
        m_socket->writeDatagram(payload, QHostAddress(localIP), m_port);
    }
}

void UdpDiscovery::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray buffer;
        buffer.resize(static_cast<int>(m_socket->pendingDatagramSize()));
        QHostAddress senderAddr;
        quint16 senderPort;

        m_socket->readDatagram(buffer.data(), buffer.size(), &senderAddr, &senderPort);

        if (buffer.startsWith(REQ_PREFIX)) {
            // Received a discovery request — send our info back to the requester
            QString localIP = getLocalIP();
            if (localIP.isEmpty()) {
                continue;
            }
            QByteArray response = RESP_PREFIX + m_hostname.toUtf8() + ":" + localIP.toUtf8();
            m_socket->writeDatagram(response, senderAddr, senderPort);
        } else if (buffer.startsWith(RESP_PREFIX)) {
            // Received a discovery response — extract name and IP
            QByteArray payload = buffer.mid(RESP_PREFIX.size());
            int colonPos = payload.lastIndexOf(':');
            if (colonPos > 0) {
                QString name = QString::fromUtf8(payload.left(colonPos));
                QString ip = QString::fromUtf8(payload.mid(colonPos + 1));

                // Don't add ourselves (match by hostname + IP tuple,
                // so same-machine instances with different hostnames are not filtered out)
                if (!(name == m_hostname && ip == getLocalIP())) {
                    emit deviceDiscovered(name, ip);
                }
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
