#include "filetransfer.h"

#include <QDataStream>
#include <QtEndian>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>

static constexpr qint64 CHUNK_SIZE = 64 * 1024; // 64 KB

FileTransfer::FileTransfer(QObject *parent)
    : QObject(parent)
    , m_server(new QTcpServer(this))
{
    connect(m_server, &QTcpServer::newConnection, this, &FileTransfer::onNewConnection);
}

FileTransfer::~FileTransfer()
{
    abortSending();
    abortReceiving();
}

void FileTransfer::startServer(quint16 port)
{
    bool ok = m_server->listen(QHostAddress::AnyIPv4, port);
    qDebug() << "FileTransfer::startServer - listen on port" << m_server->serverPort()
             << (ok ? "SUCCESS" : "FAILED");
}

quint16 FileTransfer::serverPort() const
{
    quint16 port = m_server->serverPort();
    qDebug() << "FileTransfer::serverPort returning" << port;
    return port;
}

void FileTransfer::sendFile(const QString &peerIp, quint16 peerPort, const QString &filePath)
{
    if (m_sendSocket) {
        emit sendFailed(QStringLiteral("已有发送任务在进行中"));
        return;
    }

    QFile *file = new QFile(filePath);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        emit sendFailed(QStringLiteral("无法打开文件: %1").arg(filePath));
        return;
    }

    m_sendFile = file;
    m_sendFilePath = filePath;
    m_sendTotal = file->size();
    m_sentBytes = 0;

    m_sendSocket = new QTcpSocket(this);
    connect(m_sendSocket, &QTcpSocket::connected, this, &FileTransfer::onSendConnected);
    connect(m_sendSocket, &QTcpSocket::bytesWritten, this, &FileTransfer::onSendBytesWritten);
    connect(m_sendSocket, &QTcpSocket::disconnected, this, [this]() {
        if (m_sendFile && m_sentBytes < m_sendTotal) {
            emit sendFailed(QStringLiteral("连接异常断开"));
            abortSending();
        }
    });
    connect(m_sendSocket, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit sendFailed(m_sendSocket->errorString());
        abortSending();
    });

    qDebug() << "FileTransfer::sendFile - connecting to" << peerIp << peerPort;
    m_sendSocket->connectToHost(peerIp, peerPort);
}

void FileTransfer::abortSending()
{
    if (m_sendSocket) {
        m_sendSocket->disconnect();
        m_sendSocket->deleteLater();
        m_sendSocket = nullptr;
    }
    if (m_sendFile) {
        m_sendFile->close();
        m_sendFile->deleteLater();
        m_sendFile = nullptr;
    }
    m_sendBuffer.clear();
    m_sendFilePath.clear();
    m_sendTotal = 0;
    m_sentBytes = 0;
}

void FileTransfer::abortReceiving()
{
    if (m_recvSocket) {
        m_recvSocket->disconnect();
        m_recvSocket->deleteLater();
        m_recvSocket = nullptr;
    }
    if (m_recvFile) {
        m_recvFile->close();
        m_recvFile->deleteLater();
        m_recvFile = nullptr;
    }
    m_recvFileName.clear();
    m_recvSavePath.clear();
    m_recvStage = RecvNameLen;
    m_recvNameLen = 0;
    m_recvFileSize = 0;
    m_recvBytes = 0;
}

// ── Server side: accept incoming connection ──

void FileTransfer::onNewConnection()
{
    qDebug() << "FileTransfer::onNewConnection - new incoming connection";
    // Only handle one transfer at a time; reject extra connections
    if (m_recvSocket) {
        qDebug() << "  -> already busy, rejecting";
        QTcpSocket *reject = m_server->nextPendingConnection();
        reject->close();
        reject->deleteLater();
        return;
    }

    m_recvSocket = m_server->nextPendingConnection();
    qDebug() << "  -> accepted, peer:" << m_recvSocket->peerAddress().toString()
             << "local port:" << m_recvSocket->localPort();
    connect(m_recvSocket, &QTcpSocket::readyRead, this, &FileTransfer::onReceiveReadyRead);
    connect(m_recvSocket, &QTcpSocket::disconnected, this, [this]() {
        if (m_recvStage != RecvNameLen && m_recvBytes < m_recvFileSize) {
            emit receiveFailed(QStringLiteral("发送方连接异常断开"));
            abortReceiving();
        }
    });
}

// ── Sender side: connected, send header ──

void FileTransfer::onSendConnected()
{
    qDebug() << "FileTransfer::onSendConnected - connected to"
             << m_sendSocket->peerAddress().toString() << m_sendSocket->peerPort();
    QFileInfo info(*m_sendFile);
    QByteArray nameUtf8 = info.fileName().toUtf8();

    // Build header: [nameLen:4][name:variable][fileSize:8], all big-endian
    QByteArray header;
    QDataStream ds(&header, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::BigEndian);
    ds << static_cast<quint32>(nameUtf8.size());
    header.append(nameUtf8);
    ds.device()->seek(header.size());
    ds << static_cast<qint64>(m_sendTotal);

    m_sendSocket->write(header);

    // Read entire file into send buffer
    m_sendBuffer = m_sendFile->readAll();
    m_sendFile->close();
    m_sendFile->deleteLater();
    m_sendFile = nullptr;
}

void FileTransfer::onSendBytesWritten(qint64 bytes)
{
    Q_UNUSED(bytes);
    qDebug() << "onSendBytesWritten - buffer remaining:" << m_sendBuffer.size()
             << "sent:" << m_sentBytes << "total:" << m_sendTotal;

    if (m_sendBuffer.isEmpty()) {
        m_sendSocket->disconnectFromHost();
        emit sendComplete(m_sendFilePath);
        abortSending();
        return;
    }

    qint64 chunkSize = qMin(m_sendBuffer.size(), CHUNK_SIZE);
    m_sentBytes += chunkSize;
    m_sendSocket->write(m_sendBuffer.left(chunkSize));
    m_sendBuffer.remove(0, chunkSize);

    emit sendProgress(m_sentBytes, m_sendTotal);
}

// ── Receiver side: read header + file data ──

void FileTransfer::onReceiveReadyRead()
{
    qDebug() << "FileTransfer::onReceiveReadyRead - bytesAvailable:"
             << m_recvSocket->bytesAvailable() << "stage:" << m_recvStage;
    while (true) {
        switch (m_recvStage) {
        case RecvNameLen: {
            if (m_recvSocket->bytesAvailable() < static_cast<qint64>(sizeof(quint32)))
                return;
            quint32 nameLen;
            m_recvSocket->read(reinterpret_cast<char *>(&nameLen), sizeof(quint32));
            m_recvNameLen = qFromBigEndian(nameLen);
            m_recvStage = RecvName;
            break;
        }
        case RecvName: {
            if (m_recvSocket->bytesAvailable() < static_cast<qint64>(m_recvNameLen))
                return;
            QByteArray nameData = m_recvSocket->read(m_recvNameLen);
            m_recvFileName = QString::fromUtf8(nameData);
            m_recvStage = RecvSize;
            break;
        }
        case RecvSize: {
            if (m_recvSocket->bytesAvailable() < static_cast<qint64>(sizeof(qint64)))
                return;
            quint64 fileSize;
            m_recvSocket->read(reinterpret_cast<char *>(&fileSize), sizeof(qint64));
            m_recvFileSize = static_cast<qint64>(qFromBigEndian(fileSize));

            // Prepare save directory
            QString saveDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
            if (saveDir.isEmpty())
                saveDir = QCoreApplication::applicationDirPath() + QStringLiteral("/downloads");
            QDir().mkpath(saveDir);

            // Handle duplicate file names
            m_recvSavePath = saveDir + QStringLiteral("/") + m_recvFileName;
            if (QFile::exists(m_recvSavePath)) {
                int dot = m_recvFileName.lastIndexOf('.');
                QString base = (dot > 0) ? m_recvFileName.left(dot) : m_recvFileName;
                QString ext  = (dot > 0) ? m_recvFileName.mid(dot) : QString();
                m_recvSavePath = saveDir + QStringLiteral("/") + base
                    + QStringLiteral("_") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"))
                    + ext;
            }

            m_recvFile = new QFile(m_recvSavePath, this);
            if (!m_recvFile->open(QIODevice::WriteOnly)) {
                emit receiveFailed(QStringLiteral("无法创建文件: %1").arg(m_recvSavePath));
                abortReceiving();
                return;
            }

            m_recvBytes = 0;
            m_recvStage = RecvData;
            emit receiveStarted(m_recvFileName, m_recvFileSize);
            break;
        }
        case RecvData: {
            QByteArray data = m_recvSocket->readAll();
            m_recvFile->write(data);
            m_recvBytes += data.size();
            emit receiveProgress(m_recvBytes, m_recvFileSize);

            if (m_recvBytes >= m_recvFileSize) {
                m_recvFile->close();
                qDebug() << "file received, saved to:" << m_recvSavePath;
                emit receiveComplete(m_recvSavePath);
                abortReceiving();
            }
            return; // exit loop after processing incoming data
        }
        }
    }
}
