#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QTimer>

class UdpDiscovery;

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
    bool          m_collecting;
    bool          m_connected;
};
#endif // MAINWINDOW_H
