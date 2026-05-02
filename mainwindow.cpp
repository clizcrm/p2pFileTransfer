#include "mainwindow.h"
#include "udpdiscovery.h"
#include "filetransfer.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QFileInfo>
#include <QDebug>

static QString formatSize(qint64 bytes)
{
    if (bytes < 1024)
        return QString::number(bytes) + QStringLiteral(" B");
    if (bytes < 1024 * 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + QStringLiteral(" KB");
    if (bytes < 1024LL * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" MB");
    return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2) + QStringLiteral(" GB");
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_discovery(nullptr)
    , m_discoveryTimer(nullptr)
    , m_fileTransfer(nullptr)
    , m_collecting(false)
    , m_connected(false)
{
    setupUI();
}

MainWindow::~MainWindow()
{
}

void MainWindow::setupUI()
{
    setWindowTitle(QStringLiteral("P2P 文件传输"));
    resize(500, 350);

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *mainLayout = new QVBoxLayout(central);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    // Row 1: Device list (each device shown as a row, click to select)
    m_deviceList = new QListWidget(this);
    m_deviceList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_deviceList->setMinimumHeight(100);
    m_deviceList->setMaximumHeight(130);
    mainLayout->addWidget(m_deviceList);

    // Row 2: Refresh button (left) and Connect button (right)
    QHBoxLayout *row2 = new QHBoxLayout();
    m_refreshBtn = new QPushButton(QStringLiteral("刷新"), this);
    m_connectBtn = new QPushButton(QStringLiteral("连接"), this);
    m_connectBtn->setFixedWidth(100);
    row2->addWidget(m_refreshBtn);
    row2->addStretch();
    row2->addWidget(m_connectBtn);
    mainLayout->addLayout(row2);

    // UdpDiscovery for LAN device discovery
    m_discovery = new UdpDiscovery(this);
    m_discoveryTimer = new QTimer(this);
    m_discoveryTimer->setSingleShot(true);

    // TCP server for incoming file transfers
    m_fileTransfer = new FileTransfer(this);
    m_fileTransfer->startServer(0);
    qDebug() << "TCP server listening on port:" << m_fileTransfer->serverPort();

    connect(m_discovery, &UdpDiscovery::deviceDiscovered, this, [this](const QString &name, const QString &ip) {
        if (m_collecting) {
            auto *item = new QListWidgetItem(name + " (" + ip + ")");
            item->setData(Qt::UserRole, ip);
            m_deviceList->addItem(item);
        }
    });
    connect(m_discoveryTimer, &QTimer::timeout, this, [this]() {
        m_collecting = false;
    });
    connect(m_discovery, &UdpDiscovery::deviceConnected, this, [this](quint16 port, const QHostAddress &ip) {
        QMessageBox::information(this, QStringLiteral("连接成功"),
            QStringLiteral("已成功连接到 %1").arg(ip.toString()));
        switchToConnectedStatus(port, ip);
    });
    connect(m_discovery, &UdpDiscovery::connectionRefused, this, [this](const QHostAddress &ip) {
        QMessageBox::warning(this, QStringLiteral("连接失败"),
            QStringLiteral("对方 %1 拒绝了连接请求").arg(ip.toString()));
    });
    connect(m_discovery, &UdpDiscovery::connectRequested, this,
            [this](const QString &hostname, quint16 peerTcpPort,
                   const QHostAddress &peerIp, quint16 peerUdpPort) {
        auto btn = QMessageBox::question(this,
            QStringLiteral("来自 %1 的连接请求").arg(hostname),
            QStringLiteral("是否建立连接？"),
            QMessageBox::Yes | QMessageBox::No);

        m_discovery->sendConnectResponse(btn == QMessageBox::Yes,
                                         peerIp, peerUdpPort,
                                         m_fileTransfer->serverPort());

        if (btn == QMessageBox::Yes) {
            switchToConnectedStatus(peerTcpPort, peerIp);
        }
    });
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::onRefreshClicked);

    // ── FileTransfer signal connections ──
    // Sending progress
    connect(m_fileTransfer, &FileTransfer::sendProgress, this,
            [this](qint64 sent, qint64 total) {
        if (total > 0) {
            m_sendProgressBar->setMaximum(static_cast<int>(total));
            m_sendProgressBar->setValue(static_cast<int>(sent));
        }
        QString text = QStringLiteral("已发送 %1 / %2")
            .arg(formatSize(sent)).arg(formatSize(total));
        m_sendProgressLabel->setText(text);
    });
    connect(m_fileTransfer, &FileTransfer::sendComplete, this,
            [this](const QString &filePath) {
        QFileInfo fi(filePath);
        m_sendProgressBar->setValue(m_sendProgressBar->maximum());
        m_sendProgressLabel->setText(QStringLiteral("文件发送完成: %1").arg(fi.fileName()));
        QMessageBox::information(this, QStringLiteral("发送完成"),
            QStringLiteral("文件 %1 发送成功").arg(fi.fileName()));
    });
    connect(m_fileTransfer, &FileTransfer::sendFailed, this,
            [this](const QString &errorMsg) {
        m_sendProgressLabel->setText(QStringLiteral("发送失败: %1").arg(errorMsg));
        QMessageBox::warning(this, QStringLiteral("发送失败"), errorMsg);
    });

    // Receiving progress
    connect(m_fileTransfer, &FileTransfer::receiveStarted, this,
            [this](const QString &fileName, qint64 fileSize) {
        qDebug()<<"receive started";
        m_recvProgressBar->setValue(0);
        m_recvProgressBar->setMaximum(static_cast<int>(fileSize));
        m_recvProgressLabel->setText(QStringLiteral("正在接收: %1").arg(fileName));
    });
    connect(m_fileTransfer, &FileTransfer::receiveProgress, this,
            [this](qint64 received, qint64 total) {
        if (total > 0) {
            m_recvProgressBar->setMaximum(static_cast<int>(total));
            m_recvProgressBar->setValue(static_cast<int>(received));
        }
        m_recvProgressLabel->setText(QStringLiteral("已接收 %1 / %2")
            .arg(formatSize(received)).arg(formatSize(total)));
    });
    connect(m_fileTransfer, &FileTransfer::receiveComplete, this,
            [this](const QString &savePath) {
        QFileInfo fi(savePath);
        m_recvProgressBar->setValue(m_recvProgressBar->maximum());
        m_recvProgressLabel->setText(QStringLiteral("文件接收完成: %1").arg(fi.fileName()));
        QMessageBox::information(this, QStringLiteral("接收完成"),
            QStringLiteral("文件已保存到: %1").arg(savePath));
    });
    connect(m_fileTransfer, &FileTransfer::receiveFailed, this,
            [this](const QString &errorMsg) {
        m_recvProgressLabel->setText(QStringLiteral("接收失败: %1").arg(errorMsg));
        QMessageBox::warning(this, QStringLiteral("接收失败"), errorMsg);
    });

    // Row 3: Selected file name display
    m_fileNameLabel = new QLabel(QStringLiteral("未选择文件"), this);
    m_fileNameLabel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    m_fileNameLabel->setMinimumHeight(30);
    mainLayout->addWidget(m_fileNameLabel);

    // Row 4: Select file button (left) and Send button (right)
    QHBoxLayout *row4 = new QHBoxLayout();
    m_selectBtn = new QPushButton(QStringLiteral("选择文件"), this);
    m_sendBtn = new QPushButton(QStringLiteral("发送"), this);
    m_sendBtn->setFixedWidth(100);
    row4->addWidget(m_selectBtn);
    row4->addStretch();
    row4->addWidget(m_sendBtn);
    mainLayout->addLayout(row4);

    // Row 5: Send progress bar
    m_sendProgressBar = new QProgressBar(this);
    m_sendProgressBar->setValue(0);
    mainLayout->addWidget(m_sendProgressBar);

    // Row 6: Send progress text
    m_sendProgressLabel = new QLabel(QStringLiteral("未发送文件"), this);
    mainLayout->addWidget(m_sendProgressLabel);

    // Row 7: Receive progress bar
    m_recvProgressBar = new QProgressBar(this);
    m_recvProgressBar->setValue(0);
    mainLayout->addWidget(m_recvProgressBar);

    // Row 8: Receive progress text
    m_recvProgressLabel = new QLabel(QStringLiteral("未接收文件"), this);
    mainLayout->addWidget(m_recvProgressLabel);

    // Stretch at the bottom
    mainLayout->addStretch();

    // Connect signals
    connect(m_connectBtn, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(m_selectBtn, &QPushButton::clicked, this, &MainWindow::onSelectClicked);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSendClicked);

    emit m_refreshBtn->clicked();
}

void MainWindow::switchToConnectedStatus(quint16 port, QHostAddress ip)
{
    // Normalize IPv6-mapped IPv4 addresses (::ffff:x.x.x.x) back to plain IPv4,
    // otherwise QTcpServer listening on AnyIPv4 won't receive connections
    if (ip.protocol() == QAbstractSocket::IPv6Protocol) {
        ip = QHostAddress(ip.toIPv4Address());
    }

    peerPort = port;
    peerIp = ip;

    m_connected = true;
    m_connectBtn->setText(QStringLiteral("断连"));
    m_refreshBtn->hide();

    m_deviceList->clear();
    m_deviceList->addItem(QStringLiteral("已连接到对象设备：") + ip.toString());
    m_deviceList->setEnabled(false);
}

void MainWindow::onConnectClicked()
{
    if (m_connected) {
        // Disconnect
        m_connected = false;
        m_connectBtn->setText(QStringLiteral("连接"));
        m_refreshBtn->show();

        m_deviceList->clear();
        m_deviceList->setEnabled(true);
    } else {
        // Connect
        QListWidgetItem *current = m_deviceList->currentItem();
        if (!current) {
            return;
        }
        QString ip = current->data(Qt::UserRole).toString();
        if (ip.isEmpty()) {
            return;
        }
        m_discovery->sendConnectReq(ip, m_fileTransfer->serverPort());
    }
}

void MainWindow::onRefreshClicked()
{
    m_deviceList->clear();
    m_collecting = true;
    m_discovery->sendDiscoveryBroadcast();
    m_discoveryTimer->start(2000);
}

void MainWindow::onSelectClicked()
{
    QString filePath = QFileDialog::getOpenFileName(this, QStringLiteral("选择要发送的文件"));
    if (!filePath.isEmpty()) {
        m_fileNameLabel->setText(filePath);
    }
}

void MainWindow::onSendClicked()
{
    if (!m_connected) {
        QMessageBox::warning(this, QStringLiteral("未连接"),
            QStringLiteral("请先连接到一台设备"));
        return;
    }

    QString filePath = m_fileNameLabel->text();
    if (filePath.isEmpty() || filePath == QStringLiteral("未选择文件")) {
        QMessageBox::warning(this, QStringLiteral("未选择文件"),
            QStringLiteral("请先选择要发送的文件"));
        return;
    }

    QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        QMessageBox::warning(this, QStringLiteral("文件无效"),
            QStringLiteral("文件不存在或无效: %1").arg(filePath));
        return;
    }

    m_sendProgressBar->setValue(0);
    m_sendProgressLabel->setText(QStringLiteral("正在发送: %1").arg(fi.fileName()));
    m_fileTransfer->sendFile(peerIp.toString(), peerPort, filePath);
}
