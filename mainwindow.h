#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QTimer>
#include <QHostAddress>

class UdpDiscovery;
class FileTransfer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onConnectClicked();
    void onSelectClicked();
    void onRefreshClicked();
    void onSendClicked();
    void switchToConnectedStatus(quint16 port,QHostAddress ip);
private:
    void setupUI();


    QListWidget *m_deviceList;
    QPushButton *m_refreshBtn;
    QPushButton *m_connectBtn;
    QLabel      *m_fileNameLabel;
    QPushButton *m_selectBtn;
    QPushButton *m_sendBtn;
    QProgressBar *m_sendProgressBar;
    QLabel      *m_sendProgressLabel;
    QProgressBar *m_recvProgressBar;
    QLabel      *m_recvProgressLabel;

    UdpDiscovery *m_discovery;
    QTimer       *m_discoveryTimer;
    FileTransfer *m_fileTransfer;
    bool          m_collecting;
    bool          m_connected;

    quint16     peerPort;
    QHostAddress peerIp;
};
#endif // MAINWINDOW_H
