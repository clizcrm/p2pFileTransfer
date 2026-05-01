#include "mainwindow.h"
#include "udpdiscovery.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_discovery(nullptr)
    , m_discoveryTimer(nullptr)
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

    connect(m_discovery, &UdpDiscovery::deviceDiscovered, this, [this](const QString &name, const QString &ip) {
        if (m_collecting) {
            m_deviceList->addItem(name + " (" + ip + ")");
        }
    });
    connect(m_discoveryTimer, &QTimer::timeout, this, [this]() {
        m_collecting = false;
    });
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::onRefreshClicked);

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
        QString selected = current->text();

        m_connected = true;
        m_connectBtn->setText(QStringLiteral("断连"));
        m_refreshBtn->hide();

        m_deviceList->clear();
        m_deviceList->addItem(QStringLiteral("已连接到对象设备：") + selected);
        m_deviceList->setEnabled(false);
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
