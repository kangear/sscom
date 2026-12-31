#include "multistringpanel.h"

#include <QAbstractItemView>
#include <algorithm>
#include <QCheckBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextCodec>
#include <QTimer>
#include <QVBoxLayout>

MultiStringPanel::MultiStringPanel(QWidget *parent) :
    QWidget(parent),
    m_table(nullptr),
    m_loopCheck(nullptr),
    m_saveTimer(nullptr),
    m_activeIndex(-1),
    m_loading(true)
{
    buildUi();

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    connect(m_saveTimer, SIGNAL(timeout()), this, SLOT(saveSettings()));

    loadSettings();
    m_loading = false;
}

MultiStringPanel::~MultiStringPanel()
{
    if (m_saveTimer)
        m_saveTimer->stop();
    saveSettings();
}

MultiStringPanel::Entry MultiStringPanel::defaultEntry(int index)
{
    Entry e;
    e.isHex = false;
    e.data = QString();
    e.comment = QString();
    e.order = index + 1;
    e.delayMs = 1000;

    // 与 Windows SSCOM sscom51.ini 的默认 N1..N3 / N101..N103 保持一致
    if (index == 0) {
        e.isHex = true;
        e.data = "13 00 FF 88";
        e.comment = QString::fromUtf8("十六进制数据串1");
        e.order = 1;
    } else if (index == 1) {
        e.isHex = false;
        e.data = "output string";
        e.comment = QString::fromUtf8("字符串1");
        e.order = 3;
    } else if (index == 2) {
        e.isHex = false;
        e.data = QString::fromUtf8("欢迎您使用SSCOM!");
        e.comment = QString::fromUtf8("欢迎语");
        e.order = 2;
    } else {
        e.order = 0;
        e.comment = QString::fromUtf8("%1无注释").arg(index + 1);
    }
    return e;
}

void MultiStringPanel::buildUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    QHBoxLayout *topLayout = new QHBoxLayout;
    QPushButton *importButton = new QPushButton(tr("导入INI"), this);
    QPushButton *exportButton = new QPushButton(tr("导出INI"), this);
    QPushButton *helpButton = new QPushButton(tr("帮助"), this);
    m_loopCheck = new QCheckBox(tr("循环发送"), this);

    QLabel *titleLabel = new QLabel(tr("多字符串"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    importButton->setToolTip(tr("导入 Windows SSCOM 的 sscom.ini / sscom51.ini"));
    exportButton->setToolTip(tr("导出为 Windows SSCOM 可识别的 INI 文件"));
    m_loopCheck->setToolTip(tr("按顺序号从小到大循环发送；顺序号为 0 的行不参与发送"));

    topLayout->addWidget(titleLabel);
    topLayout->addWidget(m_loopCheck);
    topLayout->addStretch(1);
    topLayout->addWidget(importButton);
    topLayout->addWidget(exportButton);
    topLayout->addWidget(helpButton);
    mainLayout->addLayout(topLayout);

    m_table = new QTableWidget(MaxItems, 5, this);
    m_table->setHorizontalHeaderLabels(
                QStringList() << tr("HEX") << tr("字符串")
                << tr("发送(注释)") << tr("顺序") << tr("延时(ms)"));
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setDefaultSectionSize(24);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeaderItem(1)->setToolTip(tr("单击直接编辑字符串；双击修改发送按钮上的注释"));
    m_table->horizontalHeaderItem(2)->setToolTip(tr("按钮文字为该行的注释，单击按钮立即发送该行"));
    m_table->setColumnWidth(0, 38);
    m_table->setColumnWidth(2, 104);
    m_table->setColumnWidth(3, 48);
    m_table->setColumnWidth(4, 70);
    mainLayout->addWidget(m_table);

    m_rows.resize(MaxItems);
    m_comments.clear();

    for (int i = 0; i < MaxItems; ++i) {
        const Entry def = defaultEntry(i);
        RowWidgets row;

        row.hexCheck = new QCheckBox(m_table);
        row.hexCheck->setChecked(def.isHex);

        row.dataEdit = new QLineEdit(m_table);
        row.dataEdit->setText(def.data);
        row.dataEdit->setCursorPosition(0);
        row.dataEdit->setProperty("rowIndex", i);
        row.dataEdit->setPlaceholderText(tr("双击可填写注释"));
        row.dataEdit->setToolTip(tr("单击直接编辑字符串；双击修改注释"));
        row.dataEdit->installEventFilter(this);

        row.orderSpin = new QSpinBox(m_table);
        row.orderSpin->setRange(0, 999);
        row.orderSpin->setValue(def.order);

        row.delaySpin = new QSpinBox(m_table);
        row.delaySpin->setRange(0, 600000);
        row.delaySpin->setSingleStep(100);
        row.delaySpin->setValue(def.delayMs);

        row.sendButton = new QPushButton(m_table);
        row.sendButton->setToolTip(tr("单击发送该行字符串"));

        m_comments << def.comment;

        QWidget *hexContainer = new QWidget(m_table);
        QHBoxLayout *hexLayout = new QHBoxLayout(hexContainer);
        hexLayout->setContentsMargins(0, 0, 0, 0);
        hexLayout->addWidget(row.hexCheck, 0, Qt::AlignCenter);

        m_table->setCellWidget(i, 0, hexContainer);
        m_table->setCellWidget(i, 1, row.dataEdit);
        m_table->setCellWidget(i, 2, row.sendButton);
        m_table->setCellWidget(i, 3, row.orderSpin);
        m_table->setCellWidget(i, 4, row.delaySpin);

        m_rows[i] = row;
        updateSendButtonText(i);

        connect(row.hexCheck, SIGNAL(toggled(bool)), this, SLOT(onAnyChanged()));
        connect(row.dataEdit, SIGNAL(textChanged(const QString &)), this, SLOT(onAnyChanged()));
        connect(row.orderSpin, SIGNAL(valueChanged(int)), this, SLOT(onAnyChanged()));
        connect(row.delaySpin, SIGNAL(valueChanged(int)), this, SLOT(onAnyChanged()));
        connect(row.sendButton, SIGNAL(clicked()), this, SLOT(onSendButtonClicked()));
    }

    connect(importButton, SIGNAL(clicked()), this, SLOT(onImportIniClicked()));
    connect(exportButton, SIGNAL(clicked()), this, SLOT(onExportIniClicked()));
    connect(helpButton, SIGNAL(clicked()), this, SLOT(onHelpClicked()));
    connect(m_loopCheck, SIGNAL(toggled(bool)), this, SLOT(onLoopToggled(bool)));
}

void MultiStringPanel::updateSendButtonText(int index)
{
    if (index < 0 || index >= m_rows.size())
        return;

    QString comment = m_comments.value(index).trimmed();
    QString label = comment.isEmpty() ? QString::number(index + 1) : comment;
    QString escaped = label;
    escaped.replace("&", "&&");
    m_rows[index].sendButton->setText(escaped);
    m_rows[index].sendButton->setToolTip(label);
}

void MultiStringPanel::applyEntry(int index, const Entry &e)
{
    if (index < 0 || index >= m_rows.size())
        return;

    RowWidgets &row = m_rows[index];
    {
        QSignalBlocker b1(row.hexCheck);
        QSignalBlocker b2(row.dataEdit);
        QSignalBlocker b3(row.orderSpin);
        QSignalBlocker b4(row.delaySpin);
        row.hexCheck->setChecked(e.isHex);
        row.dataEdit->setText(e.data);
        row.dataEdit->setCursorPosition(0);
        row.orderSpin->setValue(qBound(0, e.order, 999));
        row.delaySpin->setValue(qBound(0, e.delayMs, 600000));
    }
    m_comments[index] = e.comment;
    updateSendButtonText(index);
}

MultiStringPanel::Entry MultiStringPanel::entry(int index) const
{
    Entry e;
    e.isHex = false;
    e.data = QString();
    e.comment = QString();
    e.order = 0;
    e.delayMs = 1000;
    if (index < 0 || index >= m_rows.size())
        return e;

    const RowWidgets &row = m_rows.at(index);
    e.isHex = row.hexCheck->isChecked();
    e.data = row.dataEdit->text();
    e.comment = m_comments.value(index);
    e.order = row.orderSpin->value();
    e.delayMs = row.delaySpin->value();
    return e;
}

QList<int> MultiStringPanel::orderedEntryIndexes() const
{
    QList<int> indexes;
    for (int i = 0; i < m_rows.size(); ++i) {
        const Entry e = entry(i);
        if (e.order > 0 && !e.data.trimmed().isEmpty())
            indexes.append(i);
    }

    std::sort(indexes.begin(), indexes.end(), [this](int a, int b) {
        const Entry ea = entry(a);
        const Entry eb = entry(b);
        if (ea.order != eb.order)
            return ea.order < eb.order;
        return a < b;
    });
    return indexes;
}

void MultiStringPanel::setActiveIndex(int index)
{
    if (index < 0 || index >= m_rows.size())
        index = -1;

    if (m_activeIndex >= 0 && m_activeIndex < m_rows.size())
        m_rows[m_activeIndex].sendButton->setStyleSheet(QString());

    m_activeIndex = index;
    if (m_activeIndex >= 0)
        m_rows[m_activeIndex].sendButton->setStyleSheet("color: red;");
}

bool MultiStringPanel::isLoopChecked() const
{
    return m_loopCheck && m_loopCheck->isChecked();
}

void MultiStringPanel::setLoopChecked(bool checked)
{
    if (m_loopCheck)
        m_loopCheck->setChecked(checked);
}

bool MultiStringPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonDblClick) {
        const int index = watched->property("rowIndex").toInt();
        if (index >= 0 && index < m_rows.size() &&
                watched == m_rows.at(index).dataEdit) {
            editComment(index);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void MultiStringPanel::editComment(int index)
{
    if (index < 0 || index >= m_rows.size())
        return;

    bool ok = false;
    const QString oldComment = m_comments.value(index);
    const QString comment = QInputDialog::getText(
                this, tr("修改注释"),
                tr("第 %1 条字符串的注释（显示在发送按钮上）：").arg(index + 1),
                QLineEdit::Normal, oldComment, &ok);
    if (!ok || comment == oldComment)
        return;

    m_comments[index] = comment;
    updateSendButtonText(index);
    onAnyChanged();
}

void MultiStringPanel::onSendButtonClicked()
{
    QObject *senderObject = sender();
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).sendButton == senderObject) {
            emit sendRequested(i);
            return;
        }
    }
}

void MultiStringPanel::onAnyChanged()
{
    if (m_loading)
        return;
    if (m_saveTimer)
        m_saveTimer->start(300);
}

void MultiStringPanel::onLoopToggled(bool checked)
{
    emit loopSendChanged(checked);
}

void MultiStringPanel::loadSettings()
{
    const bool oldLoading = m_loading;
    m_loading = true;

    QSettings settings("Yzs_think", "Application");
    const int count = settings.beginReadArray("multiStrings");
    for (int i = 0; i < MaxItems; ++i) {
        Entry e = defaultEntry(i);
        if (i < count) {
            settings.setArrayIndex(i);
            e.isHex = settings.value("isHex", e.isHex).toBool();
            e.data = settings.value("data", e.data).toString();
            e.comment = settings.value("comment", e.comment).toString();
            e.order = settings.value("order", e.order).toInt();
            e.delayMs = settings.value("delayMs", e.delayMs).toInt();
        }
        applyEntry(i, e);
    }
    settings.endArray();

    m_loading = oldLoading;
}

void MultiStringPanel::saveSettings()
{
    if (m_loading)
        return;

    QSettings settings("Yzs_think", "Application");
    settings.beginWriteArray("multiStrings", MaxItems);
    for (int i = 0; i < MaxItems; ++i) {
        const Entry e = entry(i);
        settings.setArrayIndex(i);
        settings.setValue("isHex", e.isHex);
        settings.setValue("data", e.data);
        settings.setValue("comment", e.comment);
        settings.setValue("order", e.order);
        settings.setValue("delayMs", e.delayMs);
    }
    settings.endArray();
    settings.sync();
}

QString MultiStringPanel::decodeIni(const QByteArray &raw)
{
    QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
    QTextCodec::ConverterState state;
    QString text = utf8->toUnicode(raw.constData(), raw.size(), &state);
    if (state.invalidChars > 0) {
        QTextCodec *gbk = QTextCodec::codecForName("GB18030");
        if (gbk)
            text = gbk->toUnicode(raw);
    }
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    return text;
}

bool MultiStringPanel::importIni(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    const QString text = decodeIni(file.readAll());
    file.close();

    QVector<Entry> entries;
    entries.reserve(MaxItems);
    for (int i = 0; i < MaxItems; ++i)
        entries.append(defaultEntry(i));

    bool found = false;
    const QStringList lines = text.split(QRegularExpression("[\r\n]+"),
                                         QString::SkipEmptyParts);
    foreach (const QString &rawLine, lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(';'))
            continue;

        const int eq = line.indexOf('=');
        if (eq <= 0)
            continue;

        const QString key = line.left(eq).trimmed().toUpper();
        const QString value = line.mid(eq + 1).trimmed();
        if (!key.startsWith('N'))
            continue;

        bool okNumber = false;
        const int number = key.mid(1).toInt(&okNumber);
        if (!okNumber)
            continue;

        // N1..N99: 每条数据的内容，格式 H,xx xx 或 A,字符串
        if (number >= 1 && number <= MaxItems) {
            const int index = number - 1;
            const int comma = value.indexOf(',');
            QString type = "A";
            QString data = value;
            if (comma >= 0) {
                type = value.left(comma).trimmed().toUpper();
                data = value.mid(comma + 1);
            }
            entries[index].isHex = (type == "H");
            entries[index].data = data;
            found = true;
            continue;
        }

        // N101..N199: 顺序, 注释(可含逗号), 延时(ms)
        if (number >= 101 && number <= 100 + MaxItems) {
            const int index = number - 101;
            if (value.isEmpty())
                continue;
            const QStringList parts = value.split(',');
            if (parts.size() >= 3) {
                bool okOrder = false;
                bool okDelay = false;
                const int order = parts.first().trimmed().toInt(&okOrder);
                const int delay = parts.last().trimmed().toInt(&okDelay);
                if (okOrder)
                    entries[index].order = order;
                if (okDelay)
                    entries[index].delayMs = delay;
                entries[index].comment = parts.mid(1, parts.size() - 2).join(",");
            } else if (parts.size() == 2) {
                bool okOrder = false;
                bool okDelay = false;
                const int order = parts.at(0).trimmed().toInt(&okOrder);
                const int delay = parts.at(1).trimmed().toInt(&okDelay);
                if (okOrder)
                    entries[index].order = order;
                if (okDelay)
                    entries[index].delayMs = delay;
            } else {
                bool okOrder = false;
                const int order = parts.first().trimmed().toInt(&okOrder);
                if (okOrder)
                    entries[index].order = order;
            }
            found = true;
        }
    }

    if (!found) {
        if (error)
            *error = tr("INI 文件中没有找到 N1..N99 或 N101..N199 配置");
        return false;
    }

    const bool oldLoading = m_loading;
    m_loading = true;
    for (int i = 0; i < MaxItems; ++i)
        applyEntry(i, entries.at(i));
    m_loading = oldLoading;
    saveSettings();
    return true;
}

bool MultiStringPanel::exportIni(const QString &path, QString *error) const
{
    QStringList lines;
    lines << QString::fromUtf8(";SSCOM 多字符串配置");
    lines << QString::fromUtf8(";N1..N99 为数据，N101..N199 为顺序、注释、延时(ms)");
    lines << QString();
    for (int i = 0; i < MaxItems; ++i) {
        const Entry e = entry(i);
        lines << QString("N%1=%2,%3,%4")
                 .arg(101 + i)
                 .arg(e.order)
                 .arg(e.comment)
                 .arg(e.delayMs);
        lines << QString("N%1=%2,%3")
                 .arg(i + 1)
                 .arg(e.isHex ? "H" : "A")
                 .arg(e.data);
        lines << QString();
    }

    const QString text = lines.join("\r\n");
    QTextCodec *codec = QTextCodec::codecForName("GB18030");
    const QByteArray bytes = codec ? codec->fromUnicode(text) : text.toUtf8();

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    const qint64 written = file.write(bytes);
    file.close();
    if (written != bytes.size()) {
        if (error)
            *error = tr("写入文件失败");
        return false;
    }
    return true;
}

void MultiStringPanel::onImportIniClicked()
{
    const QString path = QFileDialog::getOpenFileName(
                this, tr("导入 SSCOM INI"), QString(),
                tr("INI 文件 (*.ini);;所有文件 (*)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!importIni(path, &error)) {
        QMessageBox::warning(this, tr("导入失败"),
                             tr("导入 INI 失败：%1").arg(error));
        return;
    }
    QMessageBox::information(this, tr("导入成功"),
                             tr("已导入 SSCOM 多字符串配置"));
}

void MultiStringPanel::onExportIniClicked()
{
    const QString path = QFileDialog::getSaveFileName(
                this, tr("导出 SSCOM INI"), "sscom51.ini",
                tr("INI 文件 (*.ini);;所有文件 (*)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!exportIni(path, &error)) {
        QMessageBox::warning(this, tr("导出失败"),
                             tr("导出 INI 失败：%1").arg(error));
        return;
    }
    QMessageBox::information(this, tr("导出成功"),
                             tr("已导出为 SSCOM 格式 INI 文件"));
}

void MultiStringPanel::onHelpClicked()
{
    QMessageBox::information(
                this, tr("多条字符串帮助"),
                tr("1. 单击“字符串”输入框直接编辑内容。\n"
                   "2. 双击“字符串”输入框可修改该行注释，注释显示在发送按钮上。\n"
                   "3. 勾选 HEX 表示按十六进制解析，格式如：12 00 FF 88。\n"
                   "4. 单击每行右侧的发送按钮立即发送该行。\n"
                   "5. “顺序”为循环发送顺序，从小到大发送；填 0 不参与循环。\n"
                   "6. 勾选“循环发送”后，发送完一条会等待该行“延时(ms)”再发送下一条。\n"
                   "7. 正在发送的行，其发送按钮文字会变红。\n"
                   "8. “回车换行”只对非 HEX 字符串生效，HEX 数据不追加换行。\n"
                   "9. 支持 99 条字符串，兼容 Windows SSCOM 的 N1..N99 / N101..N199 格式 INI。"));
}
