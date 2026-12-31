#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "multistringpanel.h"

#include <QDebug>
#include <QAbstractItemView>
#include <QImageReader>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QDateTime>
#include <QtSerialPort/QSerialPortInfo>
#include <QSettings>
#include <QSignalBlocker>
#include <QMouseEvent>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    init();
}

/**
 * @brief getDateFromMacro
 * @param time __DATE__
 * @return
 */
static time_t getDateFromMacro(char const *time) {
    char s_month[5];
    int month, day, year;
    struct tm t;
    memset(&t, 0, sizeof(tm));
    static const char month_names[] = "JanFebMarAprMayJunJulAugSepOctNovDec";

    sscanf(time, "%s %d %d", s_month, &day, &year);

    month = (strstr(month_names, s_month)-month_names)/3;

    t.tm_mon = month;
    t.tm_mday = day;
    t.tm_year = year - 1900;
    t.tm_isdst = -1;

    return mktime(&t);
}

MainWindow::Settings MainWindow::doSettings(bool isWrite, Settings inSettings)
{
    Settings in =  inSettings;
    Settings out;
    QSettings settings("Yzs_think", "Application");
    if(isWrite) {
        settings.setValue("name", in.name);
        settings.setValue("baudRate", in.baudRate);
        settings.setValue("stringBaudRate", in.stringBaudRate);
        settings.setValue("dataBits", in.dataBits);
        settings.setValue("stringDataBits", in.stringDataBits);
        settings.setValue("parity", in.parity);
        settings.setValue("stringParity", in.stringParity);
        settings.setValue("stopBits", in.stopBits);
        settings.setValue("stringStopBits", in.stringStopBits);
        settings.setValue("flowControl", in.flowControl);
        settings.setValue("stringFlowControl", in.stringFlowControl);
        settings.setValue("sendNewLineEnabled", in.sendNewLineEnabled);
        settings.setValue("stringStatus", in.stringStatus);
        settings.setValue("isDtr", in.isDtr);
        settings.setValue("isRts", in.isRts);
        settings.setValue("isHexDisplay", in.isHexDisplay);
        settings.setValue("isTimestampDisplay", in.isTimestampDisplay);
        settings.setValue("isHexSend", in.isHexSend);
        // 和Windows版本同步，不保存定时发送开关
        settings.setValue("isTimerSend", DEF_SETTINGS.isTimerSend);
        settings.setValue("timeTimerSend", in.timerLength);
        settings.setValue("sendCache", in.sendCache);
    } else {
        out.name               = settings.value("name", DEF_SETTINGS.name).toString();
        out.baudRate           = (QSerialPort::BaudRate)settings.value("baudRate", DEF_SETTINGS.baudRate).toInt();
        out.stringBaudRate     = settings.value("stringBaudRate", DEF_SETTINGS.stringBaudRate).toString();
        out.dataBits           = (QSerialPort::DataBits)settings.value("dataBits", DEF_SETTINGS.dataBits).toInt();
        out.stringDataBits     = settings.value("stringDataBits", DEF_SETTINGS.stringDataBits).toString();
        out.parity             = (QSerialPort::Parity)settings.value("parity", DEF_SETTINGS.parity).toInt();
        out.stringParity       = settings.value("stringParity", DEF_SETTINGS.stringParity).toString();
        out.stopBits           = (QSerialPort::StopBits)settings.value("stopBits", DEF_SETTINGS.stopBits).toInt();
        out.stringStopBits     = settings.value("stringStopBits", DEF_SETTINGS.stringStopBits).toString();
        out.flowControl        = (QSerialPort::FlowControl)settings.value("flowControl", DEF_SETTINGS.flowControl).toInt();
        out.stringFlowControl  = settings.value("stringFlowControl", DEF_SETTINGS.stringFlowControl).toString();
        out.sendNewLineEnabled = settings.value("sendNewLineEnabled", DEF_SETTINGS.sendNewLineEnabled).toBool();
        out.stringStatus       = settings.value("stringStatus", DEF_SETTINGS.stringStatus).toString();
        out.isDtr              = settings.value("isDtr", DEF_SETTINGS.isDtr).toBool();
        out.isRts              = settings.value("isRts", DEF_SETTINGS.isRts).toBool();
        out.isHexDisplay       = settings.value("isHexDisplay", DEF_SETTINGS.isHexDisplay).toBool();
        out.isTimestampDisplay = settings.value("isTimestampDisplay", DEF_SETTINGS.isTimestampDisplay).toBool();
        out.isHexSend          = settings.value("isHexSend", DEF_SETTINGS.isHexSend).toBool();
        out.isTimerSend        = settings.value("isTimerSend", DEF_SETTINGS.isTimerSend).toBool();
        out.timerLength        = settings.value("timeTimerSend", DEF_SETTINGS.timerLength).toInt();
        out.sendCache          = settings.value("sendCache", DEF_SETTINGS.sendCache).toString();
        out.sendNum            = 0;
        out.receiveNum         = 0;
    }

    return out;
}

void MainWindow::init()
{
    // 初始化定时发送定时器
    autoSendTimer = new QTimer(this);
    //将定时器超时信号与槽(功能函数)联系起来
    connect( autoSendTimer,SIGNAL(timeout()), this, SLOT(writeData()) );

    // 初始化串口热插拔扫描定时器
    portScanTimer = new QTimer(this);
    connect(portScanTimer, SIGNAL(timeout()), this, SLOT(scanSerialPorts()));

    // 多字符串循环发送定时器（每条发送后按该行延时等待）
    multiSendLoopTimer = new QTimer(this);
    multiSendLoopTimer->setSingleShot(true);
    connect(multiSendLoopTimer, SIGNAL(timeout()), this, SLOT(onMultiLoopTimeout()));

    // 文件分块发送定时器，按串口缓冲区空闲情况继续发送
    fileSendTimer = new QTimer(this);
    fileSendTimer->setInterval(1);
    connect(fileSendTimer, SIGNAL(timeout()), this, SLOT(sendNextFileChunk()));

    //读出上次保存Settings
    currentSettings = doSettings(false, Settings());

    mStatusBar = ui->statusBar;
    mSendButton = ui->send_pushButton;
    mSendFileButton = ui->sendfile_pushButton;
    mOpenSerialButton = ui->openserial_pushButton;
    mLedLabel = ui->led_label;
    mOpenFileLineEdit = ui->openfile_lineEdit;
    mTimerSendLineEdit = ui->timer_lineEdit;

    intValidator = new QIntValidator(0, 4000000, this);
    ui->baudRateBox->setInsertPolicy(QComboBox::NoInsert);

    // 字体大小
    font = QFont( "Arial", 8);

    // 只能输入数字的正则
    QValidator *numberOnlyValidator; //检验器，只允许输入数字
    QRegExp regx("[0-9]+$"); //设置输入范围0～9
    numberOnlyValidator = new QRegExpValidator(regx, mTimerSendLineEdit);

    // 设置窗口标题
    QDateTime dt = QDateTime::fromTime_t( (uint)getDateFromMacro(__DATE__));
    this->setWindowTitle("sscom for Linux/Mac 0.4, github/kangear/sscom " + dt.toString("yyyy/MM")); //

    // 状态
    isOn = false;
    mLastRxTimestamp = 0;
    mReceiveAtLineStart = true;
    mMultiLoopPos = 0;
    mSendFile = nullptr;
    mFileSendTotal = 0;
    mFileSendSent = 0;
    mFileSending = false;
    mLedLabel->setPixmap(QPixmap(":/led/off"));
    mOpenFileLineEdit->setText(tr("文件名"));
    mFilePath = ui->openfile_lineEdit->text();
    mTimerSendLineEdit->setValidator(numberOnlyValidator);

    // 网址
    mNetAddrLabel = new QLabel;
    mNetAddrLabel->setMinimumSize(80, 14); // 设置标签最小大小
    mNetAddrLabel->setText("www.daxia.com");
    mNetAddrLabel->setAlignment(Qt::AlignHCenter);
    mNetAddrLabel->setFont(font);

    // 发送数量
    mSendLabel = new QLabel;
    mSendLabel->setMinimumSize(60, 14); // 设置标签最小大小
    mSendLabel->setText("S:0");
    mSendLabel->setAlignment(Qt::AlignLeft);
    mSendLabel->setFont(font);

    // 接收数量
    mReceiveLabel = new QLabel;
    mReceiveLabel->setMinimumSize(60, 14); // 设置标签最小大小
    mReceiveLabel->setText("R:0");
    mReceiveLabel->setAlignment(Qt::AlignLeft);
    mReceiveLabel->setFont(font);

    // 状态栏
    mStatusLabel = new QLabel;
    mStatusLabel->setMinimumSize(240, 14); // 设置标签最小大小
    mStatusLabel->setAlignment(Qt::AlignLeft);
    mStatusLabel->setFont(font);

    // mFinallyLabel TODO:弄清楚意思后去实现它
    mFinallyLabel = new QLabel;
    mFinallyLabel->setMinimumSize(160, 14); // 设置标签最小大小
    mFinallyLabel->setAlignment(Qt::AlignLeft);
    mFinallyLabel->setText("CTS:0  DSR:0  RLSD:0 ");
    mFinallyLabel->setFont(font);

    mStatusBar->addWidget(mNetAddrLabel);
    mStatusBar->addWidget(mReceiveLabel);
    mStatusBar->addWidget(mSendLabel);
    mStatusBar->addWidget(mStatusLabel);
    mStatusBar->addWidget(mFinallyLabel);

    // 2.更新文字
    mOpenSerialButton->setText("打开串口");
    // 3.使能发送按键
    mSendButton->setDisabled(true);
    // 4.使能发送文件按键
    mSendFileButton->setDisabled(true);

    //! [1]
    serial = new QSerialPort(this);


    connect(serial, SIGNAL(error(QSerialPort::SerialPortError)), this,
            SLOT(handleError(QSerialPort::SerialPortError)));

//! [2]
    connect(serial, SIGNAL(readyRead()), this, SLOT(readData()));
//! [2]
    connect(mSendButton, SIGNAL(released()), this, SLOT(onSendButtonRelease()));

    // 多字符串面板默认隐藏，点击“多字符串”按钮后再展开
    ui->multiStringPanel->setVisible(false);
    connect(ui->multiStringPanel, SIGNAL(sendRequested(int)),
            this, SLOT(onMultiSendRequested(int)));
    connect(ui->multiStringPanel, SIGNAL(loopSendChanged(bool)),
            this, SLOT(onMultiLoopChanged(bool)));
    connect(ui->ext_pushButton, SIGNAL(clicked()),
            this, SLOT(toggleMultiStringPanel()));
//! [3]

    // 1.先填充参数
    fillPortsParameters();
    fillPortsInfo();
    updateSettings();

    // 每秒扫描一次串口，自动发现新插入或已拔出的设备
    portScanTimer->start(1000);

    // 2.连接改变事件，一定要在填充参数之后进行连接，否则会出现无法填充已经保存参数
    connect(ui->serialPortInfoListBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(serialPortChanged()));
    connect(ui->baudRateBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(checkCustomBaudRatePolicy(int)));
    connect(ui->dataBitsBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->stopBitsBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->parityBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->flowControlBox, SIGNAL(currentIndexChanged(int)),
            this, SLOT(currentIndexChanged()));

    connect(ui->dtr_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->rts_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->timersend_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->hexdisplay_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->timestamp_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->hexsend_checkBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->newLineCheckBox, SIGNAL(stateChanged(int)),
            this, SLOT(currentIndexChanged()));
    connect(ui->timer_lineEdit, SIGNAL(textChanged(const QString &)),
            this, SLOT(currentIndexChanged()));
    connect(ui->sendLineEdit, SIGNAL(textChanged(const QString &)),
            this, SLOT(currentIndexChanged()));
}

/**
 * @brief MainWindow::serialPortChanged
 * @param idx
 * handle StopBitsBox dataBitsBox stopBitsBox parityBox flowControlBox
 */
void MainWindow::serialPortChanged()
{
    if(serial->isOpen())
        closeSerialPort();
    updateSettings();
}

/** 将hex(61 62 63 64 65 66 67) to String(abcdefg) */
static QString hexToQString(bool isDebug, QString hexStr) {
    if(isDebug) qDebug() << __func__ << ": " << hexStr;
    QString ret;
    QStringList list = hexStr.split(" ", QString::SkipEmptyParts);
    for(QString qs:list) {
        bool bStatus = false;
        int a = qs.toInt(&bStatus, 16);
        if(bStatus && (qs.length() == 2)) {
            QString sA = QString(QChar(a));
            if(isDebug) qDebug() << "a:" << a << "sA:" << sA << "qs:" + qs;
            ret.append(sA);
        } else {/* 转换失败，使用默认字体串 */
            if(isDebug) qDebug() << "error!!!";
//            ret = "abcdefg";
            break;
        }
    }
    return ret;
}

/** 将String(abcdefg) to Hex(61 62 63 64 65 66 67) */
static QString stringToHex(bool isDebug, QString str) {
    if(isDebug) qDebug() << __func__ << ": " << str;
    QString ret;
    /* 将String(abcdefg) to Hex */
    for(int i=0; i<str.length(); i++) {
        /* 将字符串中字符转换成QChar */
        QChar random = str.at(i).toLatin1();
        QString hex;
        QString str1;
        /* 将QChar转换成unicode */
        hex.setNum(random.unicode(), 16);
        /**
         * 由于unicode位数随机，所以需要根据情况进行格式化
         * 只保留末两位，如果不够两位补0
         */
        if(hex.length() >= 2) {
            if(isDebug) qDebug() << "hex.length() >= 2 hex:" << hex;
            str1 = hex.mid(hex.length() - 2, hex.length());
        } else if(hex.length() == 1) {
            if(isDebug) qDebug() << "hex.length() == 1 hex:" << hex;
            str1 = hex.prepend("0");
        } else {
            if(isDebug) qDebug() << "else";
            str1 = "";
        }
        ret.append(str1.toUpper() + " ");
    }
    return ret;
}

/**
 * @brief MainWindow::currentIndexChanged
 * @param idx
 * handle StopBitsBox dataBitsBox stopBitsBox parityBox flowControlBox
 */
void MainWindow::currentIndexChanged()
{
    // qDebug() << __func__;
    Settings old = currentSettings;
    updateSettings();
    Settings now = currentSettings;
    if(serial->isOpen())
        setParameter(serial, currentSettings);

    // 更新显示方式
    if(old.isHexDisplay != now.isHexDisplay) {
        qDebug() << "is need hexDisplay:" << now.isHexDisplay;
        mLastRxTimestamp = 0;
    }

    // 切换时间戳/分包显示模式时，下一条接收数据重新开始显示
    if(old.isTimestampDisplay != now.isTimestampDisplay) {
        mLastRxTimestamp = 0;
    }

    // 输入框文字发生改变，更新缓存 解决第一次启动时缓存为空问题
    if(currentSettings.sendStringCache == "" ||
            QString::compare(old.sendCache, now.sendCache, Qt::CaseInsensitive) != 0) {
        currentSettings.sendStringCache = now.sendCache;
        /* 如果是16进制状态，需要将16进制数转换成字符串 */
        if(now.isHexSend) {
            currentSettings.sendStringCache = hexToQString(false, now.sendCache);
        }
        /* 将小写换成大写 */
        ui->sendLineEdit->setText(ui->sendLineEdit->text().toUpper());
    }

    // 更新发送方式
    if(old.isHexSend != now.isHexSend) {
        /* 需要将输入框内容有字体串改为16进制显示 */
        QString inputStr = ui->sendLineEdit->text();
        if(now.isHexSend) {
            /* 将原数据保存 */
            currentSettings.sendCache = stringToHex(false, inputStr);
            currentSettings.sendStringCache = inputStr;
        } else {
            /* 将数据保存 */
            QString tmp = hexToQString(false ,inputStr);
            currentSettings.sendCache = tmp;
            currentSettings.sendStringCache = tmp;
        }
        // qDebug() << "sendStringCache:" << currentSettings.sendStringCache;
        ui->sendLineEdit->setText(currentSettings.sendCache);
    }

    if(DEBUG) qDebug() << "sendStringCache:" << stringToHex(false, currentSettings.sendStringCache);

    // 更新AutoSend Qtimer
    if(old.isTimerSend != now.isTimerSend) {
        if(now.isTimerSend) {
            // 禁用timerLength编辑
            ui->timer_lineEdit->setDisabled(true);
            // 停止运行定时器
            if (autoSendTimer->isActive() )
                autoSendTimer->stop();
            //开始运行定时器，定时时间间隔为1000ms
            autoSendTimer->start(now.timerLength);
        } else {
            // 启用timerLength编辑
            ui->timer_lineEdit->setDisabled(false);
            // 停止运行定时器
            if (autoSendTimer->isActive() )
                autoSendTimer->stop();
        }
    }
}

void MainWindow::checkCustomBaudRatePolicy(int idx)
{
    bool isCustomBaudRate = !ui->baudRateBox->itemData(idx).isValid();
    ui->baudRateBox->setEditable(isCustomBaudRate);
    if (isCustomBaudRate) {
        ui->baudRateBox->clearEditText();
        QLineEdit *edit = ui->baudRateBox->lineEdit();
        edit->setValidator(intValidator);
    }
    updateSettings();
    if(serial->isOpen())
        setParameter(serial, currentSettings);
}

void setCurrentIndex(QComboBox *comboBox, QString text)
{
    int index = comboBox->findText(text); //use default exact match
    if(index >= 0)
         comboBox->setCurrentIndex(index);
}

void MainWindow::fillPortsParameters()
{
    // fill baud rate (is not the entire list of available values,
    // desired values??, add your independently)
    ui->baudRateBox->addItem(QStringLiteral("9600"), QSerialPort::Baud9600);
    ui->baudRateBox->addItem(QStringLiteral("19200"), QSerialPort::Baud19200);
    ui->baudRateBox->addItem(QStringLiteral("38400"), QSerialPort::Baud38400);
    ui->baudRateBox->addItem(QStringLiteral("115200"), QSerialPort::Baud115200);
    ui->baudRateBox->addItem(QStringLiteral("Custom"));

    // fill data bits
    ui->dataBitsBox->addItem(QStringLiteral("5"), QSerialPort::Data5);
    ui->dataBitsBox->addItem(QStringLiteral("6"), QSerialPort::Data6);
    ui->dataBitsBox->addItem(QStringLiteral("7"), QSerialPort::Data7);
    ui->dataBitsBox->addItem(QStringLiteral("8"), QSerialPort::Data8);

    // fill parity
    ui->parityBox->addItem(QStringLiteral("None"), QSerialPort::NoParity);
    ui->parityBox->addItem(QStringLiteral("Even"), QSerialPort::EvenParity);
    ui->parityBox->addItem(QStringLiteral("Odd"), QSerialPort::OddParity);
    ui->parityBox->addItem(QStringLiteral("Mark"), QSerialPort::MarkParity);
    ui->parityBox->addItem(QStringLiteral("Space"), QSerialPort::SpaceParity);

    // fill stop bits
    ui->stopBitsBox->addItem(QStringLiteral("1"), QSerialPort::OneStop);
#ifdef Q_OS_WIN
    ui->stopBitsBox->addItem(QStringLiteral("1.5"), QSerialPort::OneAndHalfStop);
#endif
    ui->stopBitsBox->addItem(QStringLiteral("2"), QSerialPort::TwoStop);

    // fill flow control
    ui->flowControlBox->addItem(QStringLiteral("None"), QSerialPort::NoFlowControl);
    ui->flowControlBox->addItem(QStringLiteral("Hardware"), QSerialPort::HardwareControl);
    ui->flowControlBox->addItem(QStringLiteral("Software"), QSerialPort::SoftwareControl);

    // 还原上次保存的参数
    setCurrentIndex(ui->baudRateBox,    currentSettings.stringBaudRate);
    setCurrentIndex(ui->dataBitsBox,    currentSettings.stringDataBits);
    setCurrentIndex(ui->stopBitsBox,    currentSettings.stringStopBits);
    setCurrentIndex(ui->parityBox,      currentSettings.stringParity);
    setCurrentIndex(ui->flowControlBox, currentSettings.stringFlowControl);

    ui->dtr_checkBox->setChecked(currentSettings.isDtr);
    ui->rts_checkBox->setChecked(currentSettings.isRts);
    ui->hexdisplay_checkBox->setChecked(currentSettings.isHexDisplay);
    ui->timestamp_checkBox->setChecked(currentSettings.isTimestampDisplay);
    ui->hexsend_checkBox->setChecked(currentSettings.isHexSend);
    ui->newLineCheckBox->setChecked(currentSettings.sendNewLineEnabled);
    ui->timersend_checkBox->setChecked(currentSettings.isTimerSend);
    ui->timer_lineEdit->setText(QString::number(currentSettings.timerLength));
    ui->sendLineEdit->setText(currentSettings.sendCache);

    /* 启动后第一次更新 */
    currentIndexChanged();
}

MainWindow::~MainWindow()
{
    // 更新最终设置并保存
    updateSettings();
    doSettings(true, currentSettings);
    // 防止没有关闭串口
    closeSerialPort();
    // 删除申请的对象
    delete portScanTimer;
    delete autoSendTimer;
    delete multiSendLoopTimer;
    delete serial;
    delete ui;

}

void MainWindow::on_openserial_pushButton_pressed()
{
    if(serial->isOpen())
        closeSerialPort();
    else
        openSerialPort();
    currentIndexChanged();
}

void MainWindow::on_openfile_pushButton_released()
{
    // 判断目前是否已经打开过的路径
    if((mFilePath == nullptr || mFilePath.length() == 0) && !QDir(mFilePath).exists()) {
        // 如果没有打开过，或者目录不存在，那么将打开应用所在目录
        mFilePath = ".";
    }

    // 打开新文件
    mFilePath = QFileDialog::getOpenFileName(this, tr("打开"), mFilePath, tr("All Files(*.* *.**)"));
    if(mFilePath.length() != 0) {
        mOpenFileLineEdit->setText(mFilePath);
    }

}

void MainWindow::on_sendfile_pushButton_released()
{
    if (!serial->isOpen()) {
        ui->statusBar->showMessage(tr("请先打开串口"), 3000);
        return;
    }
    if (mFileSending)
        return;

    const QString path = mOpenFileLineEdit->text().trimmed();
    if (path.isEmpty() || path == tr("文件名")) {
        QMessageBox::warning(this, tr("发送文件"), tr("请先选择要发送的文件"));
        return;
    }

    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        QMessageBox::warning(this, tr("发送文件"),
                             tr("文件不存在或不是普通文件：\n%1").arg(path));
        return;
    }

    QFile *file = new QFile(path, this);
    if (!file->open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("发送文件"),
                             tr("无法打开文件：\n%1\n%2").arg(path, file->errorString()));
        delete file;
        return;
    }

    if (file->size() <= 0) {
        file->close();
        delete file;
        ui->statusBar->showMessage(tr("文件为空，没有可发送的数据"), 3000);
        return;
    }

    mFilePath = path;
    mSendFile = file;
    mFileSendTotal = file->size();
    mFileSendSent = 0;
    mFileSending = true;

    ui->openfile_pushButton->setDisabled(true);
    mSendFileButton->setDisabled(true);
    ui->statusBar->showMessage(tr("正在发送文件：%1").arg(info.fileName()));

    fileSendTimer->start();
    sendNextFileChunk();
}

void MainWindow::on_stop_pushButton_released()
{
    stopFileSend(false);
}

void MainWindow::sendNextFileChunk()
{
    if (!mFileSending || !mSendFile)
        return;
    if (!serial->isOpen()) {
        stopFileSend(false);
        return;
    }

    // 控制 QSerialPort 内部写缓冲大小，避免一次把大文件全部读入内存
    const qint64 maxBuffer = 8192;
    if (serial->bytesToWrite() >= maxBuffer)
        return;

    if (mFileSendSent >= mFileSendTotal) {
        // 等待串口把缓冲中的数据全部写出后再提示完成
        if (serial->bytesToWrite() == 0)
            stopFileSend(true);
        return;
    }

    const qint64 remain = mFileSendTotal - mFileSendSent;
    const qint64 room = qMax<qint64>(0, maxBuffer - serial->bytesToWrite());
    const qint64 toRead = qMin<qint64>(qMin<qint64>(remain, 4096), room);
    if (toRead <= 0)
        return;

    QByteArray chunk = mSendFile->read(toRead);
    if (chunk.isEmpty()) {
        ui->statusBar->showMessage(
                    tr("读取文件失败：%1").arg(mSendFile->errorString()), 5000);
        stopFileSend(false);
        return;
    }

    const qint32 written = sendSerialBytes(chunk, false);
    if (written <= 0) {
        if (!serial->isOpen())
            stopFileSend(false);
        return;
    }

    if (written < chunk.size()) {
        // 串口只接受了一部分数据，回退文件读取位置，下次继续发送剩余部分
        mSendFile->seek(mSendFile->pos() - (chunk.size() - written));
    }
    mFileSendSent += written;
    ui->statusBar->showMessage(
                tr("正在发送文件：%1/%2 字节（%3%）")
                .arg(mFileSendSent)
                .arg(mFileSendTotal)
                .arg(mFileSendTotal > 0 ? (mFileSendSent * 100 / mFileSendTotal) : 100));
}

void MainWindow::stopFileSend(bool completed)
{
    const bool wasSending = mFileSending;
    mFileSending = false;
    if (fileSendTimer)
        fileSendTimer->stop();
    if (mSendFile) {
        mSendFile->close();
        delete mSendFile;
        mSendFile = nullptr;
    }

    if (ui) {
        ui->openfile_pushButton->setDisabled(false);
        if (mSendFileButton)
            mSendFileButton->setDisabled(!serial || !serial->isOpen());

        if (wasSending) {
            if (completed) {
                ui->statusBar->showMessage(
                            tr("文件发送完成，共 %1 字节").arg(mFileSendSent), 5000);
            } else {
                ui->statusBar->showMessage(
                            tr("文件发送已停止，已发送 %1/%2 字节")
                            .arg(mFileSendSent).arg(mFileSendTotal), 5000);
            }
        }
    }

    // 手动停止或异常中断时丢弃串口输出缓冲中尚未发送的文件数据
    if (!completed && serial && serial->isOpen())
        serial->clear(QSerialPort::Output);
}

void MainWindow::fillPortsInfo()
{
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    static const QString blankString = QObject::tr("N/A");

    QString currentName = ui->serialPortInfoListBox->currentText();
    if (currentName.isEmpty())
        currentName = currentSettings.name;

    // 检查当前已打开的串口是否还在设备列表中
    QString openPortName = serial->portName();
    bool openPortPresent = true;
    if (serial->isOpen()) {
        openPortPresent = false;
        foreach (const QSerialPortInfo &info, ports) {
            if (info.portName() == openPortName ||
                    info.systemLocation() == openPortName) {
                openPortPresent = true;
                break;
            }
        }
    }

    QList<QStringList> rows;
    foreach (const QSerialPortInfo &info, ports) {
        QStringList list;
        const QString description = info.description();
        const QString manufacturer = info.manufacturer();
        list << info.portName()
             << (!description.isEmpty() ? description : blankString)
             << (!manufacturer.isEmpty() ? manufacturer : blankString)
             << info.systemLocation()
             << (info.vendorIdentifier() ? QString::number(info.vendorIdentifier(), 16) : blankString)
             << (info.productIdentifier() ? QString::number(info.productIdentifier(), 16) : blankString);
        rows.append(list);
    }

    // 列表没有变化时不要重建，避免下拉框闪烁或打断用户选择
    bool same = (ui->serialPortInfoListBox->count() == rows.size());
    for (int i = 0; same && i < rows.size(); ++i) {
        same = ui->serialPortInfoListBox->itemText(i) == rows.at(i).first() &&
               ui->serialPortInfoListBox->itemData(i).toStringList() == rows.at(i);
    }

    // 用户正在展开下拉列表时不要重建控件，否则弹出列表会被关闭
    const bool popupVisible = ui->serialPortInfoListBox->view() &&
            ui->serialPortInfoListBox->view()->isVisible();
    if (!same && !popupVisible) {
        // 重建列表时屏蔽 currentIndexChanged，避免误触发串口关闭
        QSignalBlocker blocker(ui->serialPortInfoListBox);
        ui->serialPortInfoListBox->clear();
        foreach (const QStringList &list, rows) {
            ui->serialPortInfoListBox->addItem(list.first(), list);
        }
        int index = ui->serialPortInfoListBox->findText(currentName);
        if (index < 0 && ui->serialPortInfoListBox->count() > 0)
            index = 0;
        if (index >= 0)
            ui->serialPortInfoListBox->setCurrentIndex(index);
    }

    // 运行中设备被拔出：自动关闭串口并提示
    if (serial->isOpen() && !openPortPresent) {
        closeSerialPort();
        ui->statusBar->showMessage(tr("串口 %1 已断开").arg(openPortName), 3000);
    }
}

void MainWindow::scanSerialPorts()
{
    // 下拉列表展开期间暂停热插拔刷新，避免打断用户选择串口
    if (ui->serialPortInfoListBox->view() &&
            ui->serialPortInfoListBox->view()->isVisible())
        return;

    fillPortsInfo();

    // 只有串口选择或打开状态变化时才刷新设置，避免每秒重复刷新界面
    const QString selected = ui->serialPortInfoListBox->currentText();
    const bool uiSaysOpen = (currentSettings.stringStatus == "已打开");
    if (selected != currentSettings.name || uiSaysOpen != serial->isOpen())
        updateSettings();
}

void MainWindow::updateSettings()
{
    if(serial->isOpen())
        currentSettings.stringStatus = "已打开";
    else
        currentSettings.stringStatus = "已关闭";

    currentSettings.name = ui->serialPortInfoListBox->currentText();

    // Baud Rate
    if (ui->baudRateBox->currentIndex() == 4) {
        // custom baud rate
        currentSettings.baudRate = ui->baudRateBox->currentText().toInt();
    } else {
        // standard baud rate
        currentSettings.baudRate = static_cast<QSerialPort::BaudRate>(
                    ui->baudRateBox->itemData(ui->baudRateBox->currentIndex()).toInt());
    }
    currentSettings.stringBaudRate = QString::number(currentSettings.baudRate);

    // Data bits
    currentSettings.dataBits = static_cast<QSerialPort::DataBits>(
                ui->dataBitsBox->itemData(ui->dataBitsBox->currentIndex()).toInt());
    currentSettings.stringDataBits = ui->dataBitsBox->currentText();

    // Parity
    currentSettings.parity = static_cast<QSerialPort::Parity>(
                ui->parityBox->itemData(ui->parityBox->currentIndex()).toInt());
    currentSettings.stringParity = ui->parityBox->currentText();

    // Stop bits
    currentSettings.stopBits = static_cast<QSerialPort::StopBits>(
                ui->stopBitsBox->itemData(ui->stopBitsBox->currentIndex()).toInt());
    currentSettings.stringStopBits = ui->stopBitsBox->currentText();

    // Flow control
    currentSettings.flowControl = static_cast<QSerialPort::FlowControl>(
                ui->flowControlBox->itemData(ui->flowControlBox->currentIndex()).toInt());
    currentSettings.stringFlowControl = ui->flowControlBox->currentText();

    // Additional options
    currentSettings.localEchoEnabled = false; //ui->localEchoCheckBox->isChecked();

    // new line
    currentSettings.sendNewLineEnabled = ui->newLineCheckBox->isChecked();

    currentSettings.isDtr = ui->dtr_checkBox->isChecked();
    currentSettings.isRts = ui->rts_checkBox->isChecked();
    currentSettings.isHexDisplay = ui->hexdisplay_checkBox->isChecked();
    currentSettings.isTimestampDisplay = ui->timestamp_checkBox->isChecked();
    currentSettings.isHexSend = ui->hexsend_checkBox->isChecked();
    currentSettings.sendNewLineEnabled = ui->newLineCheckBox->isChecked();
    currentSettings.isTimerSend = ui->timersend_checkBox->isChecked();
    currentSettings.timerLength = ui->timer_lineEdit->text().toInt();
    currentSettings.sendCache = ui->sendLineEdit->text();

    // 更新状态栏
    updateUi(currentSettings);
}

void MainWindow::updateUi(Settings p)
{
    // 更新状态栏
    mStatusLabel->setText(tr("%1 %2 %3bps,%4,%5, %6, %7")
                          .arg(p.name).arg(p.stringStatus).arg(p.stringBaudRate).arg(p.stringDataBits)
                          .arg(p.stringStopBits).arg(p.stringParity).arg(p.stringFlowControl));

    // 更新接收发送总量
    if(DEBUG) qDebug() <<"p.receiveNum:" << p.receiveNum;
    if(DEBUG) qDebug() <<"p.sendNum:" << p.sendNum;
    mReceiveLabel->setText(tr("R:%1").arg(p.receiveNum));
    mSendLabel->setText(tr("S:%1").arg(p.sendNum));
}

bool MainWindow::setParameter(QSerialPort *serial, Settings settings)
{
    bool ret;
    Settings p = settings;
    if (serial->setBaudRate(p.baudRate)
            && serial->setDataBits(p.dataBits)
            && serial->setParity(p.parity)
            && serial->setStopBits(p.stopBits)
            && serial->setFlowControl(p.flowControl)) {
        ret = true;
    } else
        ret = false;
    return ret;
}

//! [4]
bool MainWindow::openSerialPort()
{
    bool ret = false;
    Settings p = currentSettings;
    serial->setPortName(p.name);
    if (serial->open(QIODevice::ReadWrite)) {
        if (setParameter(serial, p)) {
            mLedLabel->setPixmap(QPixmap(":/led/on"));
            // 2.更新文字
            mOpenSerialButton->setText("关闭串口");
            // 3.使能发送按键
            mSendButton->setDisabled(false);
            // 4.使能发送文件按键
            mSendFileButton->setDisabled(false);
            ret = true;
        } else {
            serial->close();
            QMessageBox::critical(this, tr("Error"), serial->errorString());
            ui->statusBar->showMessage(tr("Open error"));
        }
    } else {
        QMessageBox::critical(this, tr("Error"), serial->errorString());

        ui->statusBar->showMessage(tr("Configure error"));
    }

    return ret;
}
//! [4]

//! [5]
void MainWindow::closeSerialPort()
{
    // 串口关闭时停止文件发送和多字符串循环发送，避免重新打开串口后意外继续发送
    stopFileSend(false);
    stopMultiLoop();
    if (ui->multiStringPanel->isLoopChecked())
        ui->multiStringPanel->setLoopChecked(false);

    mLedLabel->setPixmap(QPixmap(":/led/off"));
    // 2.更新文字
    mOpenSerialButton->setText("打开串口");
    // 3.使能发送按键
    mSendFileButton->setDisabled(true);
    // 4.使能发送文件按键
    mSendButton->setDisabled(true);
    serial->close();
}
//! [5]

void MainWindow::about()
{
    QMessageBox::about(this, tr("About Simple Terminal"),
                       tr("The <b>Simple Terminal</b> example demonstrates how to "
                          "use the Qt Serial Port module in modern GUI applications "
                          "using Qt, with a menu bar, toolbars, and a status bar."));
}

void MainWindow::onSendButtonRelease()
{
    currentIndexChanged();
    writeData();
}

/**
 * bytesToHex
 * @brief bytesToHex
 * @param array
 * @return
 */
static QString bytesToHex(QByteArray array) {
    QString hex = array.toHex().toUpper();
    return hex.replace(QRegularExpression("(.{2})"), "\\1 ");
}

/** 按当前显示模式格式化一串数据 */
static QString formatDisplayData(const QByteArray &data, bool isHexDisplay)
{
    if (isHexDisplay) {
        return bytesToHex(data);
    }
    QString text = QString::fromLatin1(data.constData(), data.size());
    // 禁用 ascii terminal color
    QRegExp rx("\u001B\\[[;\\d]*m");
    text.remove(rx);
    return text;
}

/** 保证接收区当前在新行开头 */
void MainWindow::ensureReceiveNewLine()
{
    if (!mReceiveAtLineStart) {
        ui->receive_textBrowser->moveCursor(QTextCursor::End);
        ui->receive_textBrowser->insertPlainText("\n");
        mReceiveAtLineStart = true;
    }
}

/** 在接收区追加数据；开启“加时间戳与分包显示”时带时间戳和方向标识 */
void MainWindow::appendTimestampData(const QString &tag, const QByteArray &data)
{
    QString text = formatDisplayData(data, currentSettings.isHexDisplay);

    // 关闭时间戳与分包显示时，直接连续追加，不换行也不加时间戳
    if (!currentSettings.isTimestampDisplay) {
        ui->receive_textBrowser->moveCursor(QTextCursor::End);
        ui->receive_textBrowser->insertPlainText(text);
        ui->receive_textBrowser->moveCursor(QTextCursor::End);
        mReceiveAtLineStart = text.endsWith('\n') || text.endsWith('\r');
        return;
    }

    ensureReceiveNewLine();

    QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");

    ui->receive_textBrowser->moveCursor(QTextCursor::End);
    ui->receive_textBrowser->insertPlainText(
                QString("[%1]%2 ").arg(timestamp, tag));
    ui->receive_textBrowser->insertPlainText(text);
    ui->receive_textBrowser->moveCursor(QTextCursor::End);

    mReceiveAtLineStart = text.endsWith('\n') || text.endsWith('\r');
}

/** 向串口写入数据，并在接收区留下发送记录 */
qint32 MainWindow::sendSerialBytes(const QByteArray &data, bool showInReceive)
{
    if (!serial || !serial->isOpen() || data.isEmpty())
        return 0;

    if (showInReceive)
        qDebug() << "writeData: " << bytesToHex(data);
    qint32 len = serial->write(data);
    if (len > 0) {
        currentSettings.sendNum += len;
        if (showInReceive)
            appendTimestampData("发->", data.left(len));
        // 发送后下一次接收另起一行并重新打时间戳
        mLastRxTimestamp = 0;
        updateUi(currentSettings);
    }
    if(DEBUG) qDebug() <<"currentSettings.sendNum:" << currentSettings.sendNum;
    return len;
}

/** 发送数据 */
void MainWindow::writeData()
{
    if(!serial->isOpen()) {
        return;
    }

    QString text = currentSettings.sendStringCache;
    if(DEBUG) qDebug() << __func__ << ":" << text;
    if(text.length() !=0 && currentSettings.sendNewLineEnabled)
        text += "\r\n";

    QByteArray data = text.toLatin1();
    if (data.isEmpty())
        return;
    sendSerialBytes(data);
}

/** 发送多字符串中的某一条 */
void MainWindow::sendMultiString(int index)
{
    if (!serial->isOpen()) {
        ui->statusBar->showMessage(tr("请先打开串口"), 3000);
        return;
    }

    const MultiStringPanel::Entry e = ui->multiStringPanel->entry(index);
    QByteArray data;

    if (e.isHex) {
        QString hex = e.data;
        hex.remove(QRegExp("\\s+"));
        hex.remove(QRegExp("0[xX]"));
        if (hex.isEmpty())
            return;
        if (!QRegExp("^[0-9A-Fa-f]+$").exactMatch(hex) || (hex.size() % 2) != 0) {
            ui->statusBar->showMessage(
                        tr("多字符串第 %1 条 HEX 格式错误").arg(index + 1), 3000);
            return;
        }
        data = QByteArray::fromHex(hex.toLatin1());
    } else {
        // 多字符串默认包含中文示例，按本机编码发送，避免中文变成 '?'
        data = e.data.toLocal8Bit();
        if (data.isEmpty())
            return;
        if (currentSettings.sendNewLineEnabled)
            data += "\r\n";
    }

    sendSerialBytes(data);
}

void MainWindow::stopMultiLoop()
{
    if (multiSendLoopTimer)
        multiSendLoopTimer->stop();
    mMultiLoopOrder.clear();
    mMultiLoopPos = 0;
    if (ui && ui->multiStringPanel)
        ui->multiStringPanel->setActiveIndex(-1);
}

void MainWindow::onMultiSendRequested(int index)
{
    sendMultiString(index);
}

void MainWindow::onMultiLoopChanged(bool enabled)
{
    if (!enabled) {
        stopMultiLoop();
        return;
    }

    if (!serial->isOpen()) {
        ui->statusBar->showMessage(tr("请先打开串口再循环发送"), 3000);
        ui->multiStringPanel->setLoopChecked(false);
        return;
    }

    if (ui->multiStringPanel->orderedEntryIndexes().isEmpty()) {
        ui->statusBar->showMessage(
                    tr("没有可循环发送的多字符串（顺序不能为0且内容不能为空）"), 3000);
        ui->multiStringPanel->setLoopChecked(false);
        return;
    }

    stopMultiLoop();
    onMultiLoopTimeout();
}

void MainWindow::onMultiLoopTimeout()
{
    if (!serial->isOpen() || !ui->multiStringPanel->isLoopChecked()) {
        stopMultiLoop();
        return;
    }

    const QList<int> order = ui->multiStringPanel->orderedEntryIndexes();
    if (order.isEmpty()) {
        ui->statusBar->showMessage(
                    tr("没有可循环发送的多字符串（顺序不能为0且内容不能为空）"), 3000);
        ui->multiStringPanel->setLoopChecked(false);
        return;
    }

    if (mMultiLoopOrder != order) {
        mMultiLoopOrder = order;
        mMultiLoopPos = 0;
    }
    if (mMultiLoopPos < 0 || mMultiLoopPos >= mMultiLoopOrder.size())
        mMultiLoopPos = 0;

    const int index = mMultiLoopOrder.at(mMultiLoopPos++);
    sendMultiString(index);
    ui->multiStringPanel->setActiveIndex(index);

    const int delay = qMax(1, ui->multiStringPanel->entry(index).delayMs);
    multiSendLoopTimer->start(delay);
}

void MainWindow::toggleMultiStringPanel()
{
    const bool show = !ui->multiStringPanel->isVisible();
    ui->multiStringPanel->setVisible(show);
    if (show) {
        if (width() < 1082)
            resize(1082, height());
    } else {
        if (width() > 620)
            resize(620, height());
    }
}

//! [6]
//! [7]
void MainWindow::readData()
{
    QByteArray data = serial->readAll();
    if (data.isEmpty())
        return;

    if (!currentSettings.isTimestampDisplay) {
        // 关闭时间戳与分包显示：收到的数据不分行，直接连续追加
        appendTimestampData("收<-", data);
        mLastRxTimestamp = 0;
    } else {
        // 距离上次接收超过 100ms 视为新的一包/新的一行，否则继续显示在当前行
        qint64 timestamp = QDateTime::currentDateTime().toMSecsSinceEpoch();
        bool newBurst = (mLastRxTimestamp == 0 ||
                         (timestamp - mLastRxTimestamp) > 100);
        mLastRxTimestamp = timestamp;

        if (newBurst) {
            appendTimestampData("收<-", data);
        } else {
            QString text = formatDisplayData(data, currentSettings.isHexDisplay);
            ui->receive_textBrowser->moveCursor(QTextCursor::End);
            ui->receive_textBrowser->insertPlainText(text);
            ui->receive_textBrowser->moveCursor(QTextCursor::End);
            mReceiveAtLineStart = text.endsWith('\n') || text.endsWith('\r');
        }
    }

    // 更新接收计数
    qint32 len = data.length();
    if(DEBUG) qDebug() <<"len:" << len;
    if(len > 0) {
        currentSettings.receiveNum += len;
        currentIndexChanged();
    }
}
//! [7]

//! [8]
//! 添加除错功能，解决强制拔出时程序崩溃。
void MainWindow::handleError(QSerialPort::SerialPortError error)
{
    QString errStr = "NO ERROR";
    switch(error) {
    case QSerialPort::DeviceNotFoundError:
        errStr = "DeviceNotFoundError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::PermissionError:
        errStr = "PermissionError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::OpenError:
        errStr = "OpenError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::ParityError:
        errStr = "ParityError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::FramingError:
        errStr = "FramingError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::BreakConditionError:
        errStr = "BreakConditionError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::WriteError:
        errStr = "WriteError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::ReadError:
        errStr = "ReadError";
        closeSerialPort();
        break;
    case QSerialPort::ResourceError:
        errStr = "ResourceError";
        qDebug() << errStr;
        on_openserial_pushButton_pressed();
        break;
    case QSerialPort::UnsupportedOperationError:
        errStr = "UnsupportedOperationError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::UnknownError:
        // do nothing!!!
        errStr = "UnknownError";
        qDebug() << errStr;
//        on_openserial_pushButton_pressed();
        break;
    case QSerialPort::TimeoutError:
        errStr = "TimeoutError";
        qDebug() << errStr;
        closeSerialPort();
        break;
    case QSerialPort::NotOpenError:
        // do nothing.
        errStr = "NotOpenError";
        qDebug() << errStr;
//        closeSerialPort();
        break;
    default:
        qDebug() << errStr;
        break;
    }
    if (error == QSerialPort::ResourceError) {
        QMessageBox::critical(this, tr("Critical Error"), serial->errorString());
        //closeSerialPort();
    }
}
//! [8]
/**
 * @brief MainWindow::on_clear_pushButton_released
 * 清除接收区内容
 */
void MainWindow::on_clear_pushButton_released()
{
    ui->receive_textBrowser->clear();
    mLastRxTimestamp = 0;
    mReceiveAtLineStart = true;
    currentIndexChanged();
}

/** 16进制发送 checkbox按下时 */
void MainWindow::on_hexsend_checkBox_released()
{
}
