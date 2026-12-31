#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QFont>
#include <QPushButton>
#include <QLineEdit>
#include <QtSerialPort>
#include <QIntValidator>
#include <QList>

class QFile;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();
    struct Settings {
        QString name;
        qint32 baudRate;
        QString stringBaudRate;
        QSerialPort::DataBits dataBits;
        QString stringDataBits;
        QSerialPort::Parity parity;
        QString stringParity;
        QSerialPort::StopBits stopBits;
        QString stringStopBits;
        QSerialPort::FlowControl flowControl;
        QString stringFlowControl;
        bool localEchoEnabled;
        bool sendNewLineEnabled;
        QString stringStatus;
        bool isDtr;
        bool isRts;
        bool isHexDisplay;
        bool isTimestampDisplay;
        bool isHexSend;
        bool isTimerSend;
        qint32 timerLength;
        QString sendCache;
        QString sendStringCache;
        qint32 sendNum;
        qint32 receiveNum;
    }DEF_SETTINGS = {
        "",
        QSerialPort::BaudRate::Baud115200,
        QString::number(QSerialPort::Baud115200),
        QSerialPort::DataBits::Data8,
        QString::number(QSerialPort::DataBits::Data8),
        QSerialPort::Parity::NoParity,
        QString::number(QSerialPort::Parity::NoParity),
        QSerialPort::StopBits::OneStop,
        QString::number(QSerialPort::StopBits::OneStop),
        QSerialPort::FlowControl::NoFlowControl,
        QString::number(QSerialPort::FlowControl::NoFlowControl),
        false,
        false,
        "",
        false,
        false,
        false,
        true,
        false,
        false,
        1000,
        "",
        "",
        0,
        0
    };
    Settings settings() const;

private slots:
    void checkCustomBaudRatePolicy(int idx);
    void on_openserial_pushButton_pressed();
    void on_openfile_pushButton_released();
    void on_sendfile_pushButton_released();
    void on_stop_pushButton_released();
    void handleError(QSerialPort::SerialPortError error);
    void writeData();
    void readData();
    void currentIndexChanged();
    void serialPortChanged();
    void onSendButtonRelease();
    void scanSerialPorts();

    void on_clear_pushButton_released();

    void on_hexsend_checkBox_released();

    void sendNextFileChunk();

    void onMultiSendRequested(int index);
    void onMultiLoopChanged(bool enabled);
    void onMultiLoopTimeout();
    void toggleMultiStringPanel();

private:
    Ui::MainWindow *ui;
    QStatusBar *mStatusBar;
    /** 网址 */
    QLabel *mStatusLabel;
    /** 网址 */
    QLabel *mFinallyLabel;
    /** 状态标签 */
    QLabel *mNetAddrLabel;
    /** led */
    QLabel *mLedLabel;
    QFont font;
    /** 总接收数量显示标签 */
    QLabel *mReceiveLabel;
    /** 总发送数量显示标签 */
    QLabel *mSendLabel;
    bool isOn;
    void init();
    /** 文件路径 */
    QString mFilePath;
    QPushButton *mSendButton;
    QPushButton *mSendFileButton;
    QPushButton *mOpenSerialButton;

    QLineEdit *mOpenFileLineEdit;
    QLineEdit *mTimerSendLineEdit;

    QSerialPort *serial;
    QIntValidator *intValidator;
    void fillPortsParameters();
    Settings currentSettings;
    void updateSettings();
    void updateUi(Settings p);
    void fillPortsInfo();
    void appendTimestampData(const QString &tag, const QByteArray &data);
    void ensureReceiveNewLine();
    qint32 sendSerialBytes(const QByteArray &data, bool showInReceive = true);
    void sendMultiString(int index);
    void stopMultiLoop();
    void stopFileSend(bool completed);

    bool openSerialPort();
    void closeSerialPort();
    void about();
    bool setParameter(QSerialPort *serial, Settings settings);
    Settings doSettings(bool isWrite, Settings inSettings);
    QTimer *autoSendTimer;
    QTimer *portScanTimer;
    QTimer *multiSendLoopTimer;
    QTimer *fileSendTimer;
    QFile *mSendFile;
    qint64 mFileSendTotal;
    qint64 mFileSendSent;
    bool mFileSending;
    QList<int> mMultiLoopOrder;
    int mMultiLoopPos;
    qint64 mLastRxTimestamp;
    bool mReceiveAtLineStart;
    const bool DEBUG = true;
};

#endif // MAINWINDOW_H
