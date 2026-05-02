#ifndef FILETRANSFER_H
#define FILETRANSFER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QFile>

class FileTransfer : public QObject
{
    Q_OBJECT

public:
    explicit FileTransfer(QObject *parent = nullptr);
    ~FileTransfer();

    void startServer(quint16 port);
    quint16 serverPort() const;
    void sendFile(const QString &peerIp, quint16 peerPort, const QString &filePath);
    void abortSending();

signals:
    void sendProgress(qint64 sentBytes, qint64 totalBytes);
    void sendComplete(const QString &filePath);
    void sendFailed(const QString &errorMsg);

    void receiveStarted(const QString &fileName, qint64 fileSize);
    void receiveProgress(qint64 receivedBytes, qint64 totalBytes);
    void receiveComplete(const QString &savePath);
    void receiveFailed(const QString &errorMsg);

private slots:
    void onNewConnection();
    void onSendConnected();
    void onSendBytesWritten(qint64 bytes);
    void onReceiveReadyRead();

private:
    void abortReceiving();

    QTcpServer *m_server;

    // Send state
    QTcpSocket *m_sendSocket = nullptr;
    QFile *m_sendFile = nullptr;
    QByteArray m_sendBuffer;
    QString m_sendFilePath;
    qint64 m_sendTotal = 0;
    qint64 m_sentBytes = 0;

    // Receive state machine
    enum RecvStage { RecvNameLen, RecvName, RecvSize, RecvData };

    QTcpSocket *m_recvSocket = nullptr;
    QFile *m_recvFile = nullptr;
    RecvStage m_recvStage = RecvNameLen;
    QString m_recvFileName;
    QString m_recvSavePath;
    quint32 m_recvNameLen = 0;
    qint64 m_recvFileSize = 0;
    qint64 m_recvBytes = 0;
};

#endif // FILETRANSFER_H
