#ifndef MULTISTRINGPANEL_H
#define MULTISTRINGPANEL_H

#include <QWidget>
#include <QVector>
#include <QStringList>

class QTableWidget;
class QCheckBox;
class QPushButton;
class QLineEdit;
class QSpinBox;
class QTimer;

/**
 * SSCOM 风格的“多字符串”面板。
 *
 * 每行包含：HEX 勾选框、字符串、发送按钮、发送顺序、发送后延时(ms)。
 * 发送按钮上显示该行的注释；没有注释时显示行号。
 * 支持 99 条，与 Windows SSCOM 的 N1..N99 / N101..N199 配置格式兼容。
 */
class MultiStringPanel : public QWidget
{
    Q_OBJECT

public:
    static const int MaxItems = 99;

    struct Entry {
        bool isHex;
        QString data;
        QString comment;
        int order;
        int delayMs;
    };

    explicit MultiStringPanel(QWidget *parent = nullptr);
    ~MultiStringPanel();

    Entry entry(int index) const;
    QList<int> orderedEntryIndexes() const;
    void setActiveIndex(int index);
    bool isLoopChecked() const;
    void setLoopChecked(bool checked);

    bool importIni(const QString &path, QString *error = nullptr);
    bool exportIni(const QString &path, QString *error = nullptr) const;

signals:
    void sendRequested(int index);
    void loopSendChanged(bool enabled);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void loadSettings();
    void saveSettings();
    void onAnyChanged();
    void onSendButtonClicked();
    void onImportIniClicked();
    void onExportIniClicked();
    void onLoopToggled(bool checked);
    void onHelpClicked();

private:
    struct RowWidgets {
        QCheckBox *hexCheck;
        QLineEdit *dataEdit;
        QSpinBox *orderSpin;
        QSpinBox *delaySpin;
        QPushButton *sendButton;
    };

    QTableWidget *m_table;
    QVector<RowWidgets> m_rows;
    QStringList m_comments;
    QCheckBox *m_loopCheck;
    QTimer *m_saveTimer;
    int m_activeIndex;
    bool m_loading;

    static Entry defaultEntry(int index);
    static QString decodeIni(const QByteArray &raw);

    void buildUi();
    void applyEntry(int index, const Entry &e);
    void updateSendButtonText(int index);
    void editComment(int index);
};

#endif // MULTISTRINGPANEL_H
