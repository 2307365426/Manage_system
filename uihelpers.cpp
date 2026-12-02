#include "uihelpers.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "model.h"
#include "repository.h"

namespace ui {

// ============================================================
//  全局样式表：统一配色与圆角，避免每个界面各写一套
// ============================================================
static const char* kStyleSheet = R"(
QWidget {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", sans-serif;
    font-size: 13px;
    color: #1f2937;
}
QMainWindow, QDialog { background: #eef2f8; }

QFrame#Card { background: #ffffff; border: 1px solid #e3e8f0; border-radius: 10px; }
QFrame#Header { background: #ffffff; border-bottom: 1px solid #e3e8f0; }
QFrame#Brand {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #2f6fed, stop:1 #6d4df2);
}

QLabel#BrandTitle { color: #ffffff; font-size: 25px; font-weight: 700; }
QLabel#BrandSub { color: rgba(255,255,255,0.86); font-size: 13px; }
QLabel#HeaderTitle { font-size: 16px; font-weight: 600; }
QLabel#PageTitle { font-size: 15px; font-weight: 600; color: #111827; }
QLabel#Key { color: #8b93a7; font-size: 12px; }
QLabel#Value { font-size: 14px; font-weight: 600; color: #111827; }
QLabel#Hint { color: #8b93a7; font-size: 12px; }
QLabel#ErrorLabel { color: #d93025; font-size: 12px; }
QLabel#Badge {
    color: #2f6fed; background: #e8f0ff; border-radius: 9px;
    padding: 2px 10px; font-size: 12px; font-weight: 600;
}

QPushButton {
    background: #ffffff; border: 1px solid #d8dee9; border-radius: 6px;
    padding: 6px 14px; color: #374151;
}
QPushButton:hover { border-color: #2f6fed; color: #2f6fed; }
QPushButton:pressed { background: #f2f6ff; }
QPushButton:disabled { color: #b6bdcb; border-color: #e6eaf1; background: #f7f9fc; }
QPushButton#Primary {
    background: #2f6fed; border: 1px solid #2f6fed; color: #ffffff; font-weight: 600;
}
QPushButton#Primary:hover { background: #245fd6; border-color: #245fd6; color: #ffffff; }
QPushButton#Primary:disabled { background: #b9cbf5; border-color: #b9cbf5; color: #ffffff; }
QPushButton#Danger { color: #c62828; border-color: #f2c9c9; }
QPushButton#Danger:hover { background: #fdf3f3; color: #c62828; border-color: #e8a8a8; }
QPushButton#Ghost {
    background: transparent; border: 1px solid rgba(255,255,255,0.55); color: #ffffff;
}
QPushButton#Ghost:hover { background: rgba(255,255,255,0.16); color: #ffffff; }

QLineEdit, QComboBox, QDoubleSpinBox {
    background: #ffffff; border: 1px solid #d8dee9; border-radius: 6px;
    padding: 6px 8px; min-height: 18px;
    selection-background-color: #2f6fed; selection-color: #ffffff;
}
QLineEdit:focus, QComboBox:focus, QDoubleSpinBox:focus { border-color: #2f6fed; }
QLineEdit#LoginEdit { padding: 9px 10px; font-size: 14px; }

QTableWidget {
    background: #ffffff; border: 1px solid #e3e8f0; border-radius: 8px;
    gridline-color: #eef1f7; alternate-background-color: #fafbfe;
    selection-background-color: #e8f0ff; selection-color: #111827;
}
QTableWidget::item { padding: 4px 8px; }
QHeaderView::section {
    background: #f7f9fc; border: none; border-bottom: 1px solid #e3e8f0;
    padding: 8px 6px; color: #5b6580; font-weight: 600;
}

QTabWidget::pane { border: 1px solid #e3e8f0; border-radius: 8px; background: #ffffff; }
QTabBar::tab {
    background: transparent; padding: 8px 18px; margin-right: 4px; color: #6b7280;
    border: 1px solid transparent;
    border-top-left-radius: 8px; border-top-right-radius: 8px;
}
QTabBar::tab:selected { color: #2f6fed; background: #ffffff; border: 1px solid #e3e8f0; }
QTabBar::tab:hover { color: #2f6fed; }

QStatusBar { color: #6b7280; }
QToolTip { color: #ffffff; background: #374151; border: none; padding: 4px 6px; }
)";

void applyStyle() {
    if (qApp) qApp->setStyleSheet(QString::fromUtf8(kStyleSheet));
}

// ============================================================
//  弹窗提示
// ============================================================
void info(QWidget* parent, const QString& text) {
    QMessageBox::information(parent, QStringLiteral("提示"), text, QMessageBox::Ok);
}

void warn(QWidget* parent, const QString& text) {
    QMessageBox::warning(parent, QStringLiteral("提示"), text, QMessageBox::Ok);
}

void error(QWidget* parent, const QString& text) {
    QMessageBox::critical(parent, QStringLiteral("操作失败"), text, QMessageBox::Ok);
}

bool confirm(QWidget* parent, const QString& text, const QString& okText) {
    QMessageBox box(QMessageBox::Question, QStringLiteral("请确认"), text,
                    QMessageBox::NoButton, parent);
    QPushButton* yes = box.addButton(okText.isEmpty() ? QStringLiteral("确定") : okText,
                                     QMessageBox::AcceptRole);
    box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    box.setDefaultButton(yes);
    box.exec();
    return box.clickedButton() == yes;
}

// ============================================================
//  表格
// ============================================================
QTableWidget* createTable(const QStringList& headers, QWidget* parent) {
    auto* table = new QTableWidget(0, headers.size(), parent);
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(32);
    table->verticalHeader()->setMinimumSectionSize(28);
    table->verticalHeader()->setStretchLastSection(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setFixedHeight(38);
    return table;
}

void appendRow(QTableWidget* table, const QStringList& values, bool center) {
    const int row = table->rowCount();
    table->insertRow(row);
    table->setRowHeight(row, 34);
    for (int col = 0; col < table->columnCount(); ++col) {
        auto* item = new QTableWidgetItem(col < values.size() ? values.at(col) : QString());
        if (center) item->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, col, item);
    }
}

void clearTable(QTableWidget* table) {
    table->setRowCount(0);
}

// ============================================================
//  卡片与标签
// ============================================================
QWidget* createCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);
    return card;
}

QLabel* pageTitle(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("PageTitle"));
    return label;
}

QLabel* hintLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("Hint"));
    label->setWordWrap(true);
    return label;
}

QLabel* keyLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("Key"));
    return label;
}

QLabel* valueLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("Value"));
    return label;
}

// ============================================================
//  会话辅助：从 A 的数据层取“当前登录人”的展示信息
// ============================================================
QString personName(Repository& repo, const Account& account) {
    if (account.role == Role::Student) {
        if (Student* s = repo.findStudent(account.linkId)) return s->name;
    } else if (account.role == Role::Teacher) {
        if (Teacher* t = repo.findTeacher(account.linkId)) return t->name;
    }
    return account.username;
}

QString personExtra(Repository& repo, const Account& account) {
    if (account.role == Role::Student) {
        if (Student* s = repo.findStudent(account.linkId)) return s->className;
    } else if (account.role == Role::Teacher) {
        if (Teacher* t = repo.findTeacher(account.linkId)) return t->className;
    }
    return QStringLiteral("系统管理");
}

QString roleBadge(const Account& account) {
    return roleName(account.role);
}

// ============================================================
//  待 C 业务层接入的功能
// ============================================================
void pendingFeature(QWidget* parent, const QString& feature) {
    QMessageBox box(QMessageBox::Information, QStringLiteral("功能待接入"),
                    QStringLiteral("「%1」属于业务层功能（排名统计 / 图表 / 日志）。\n"
                                   "界面入口与数据接口已经预留，等 C 同学的业务层接入后即可启用。")
                        .arg(feature),
                    QMessageBox::Ok, parent);
    box.button(QMessageBox::Ok)->setText(QStringLiteral("知道了"));
    box.exec();
}

// ============================================================
//  通用表单对话框
// ============================================================
FormDialog::FormDialog(const QString& title, QWidget* parent) : QDialog(parent) {
    setWindowTitle(title);
    setModal(true);
    setMinimumWidth(400);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    root->addWidget(pageTitle(title, this));

    m_form = new QFormLayout();
    m_form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_form->setHorizontalSpacing(14);
    m_form->setVerticalSpacing(10);
    root->addLayout(m_form);

    m_hint = hintLabel(QString(), this);
    m_hint->hide();
    root->addWidget(m_hint);

    m_buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    m_buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("Primary"));
    m_buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(m_buttons);
}

void FormDialog::addText(const QString& label, const QString& value, const QString& placeholder) {
    auto* edit = new QLineEdit(value, this);
    if (!placeholder.isEmpty()) edit->setPlaceholderText(placeholder);
    m_form->addRow(keyLabel(label, this), edit);
    m_widgets << edit;
    m_kinds << KText;
}

void FormDialog::addPassword(const QString& label, const QString& value) {
    auto* edit = new QLineEdit(value, this);
    edit->setEchoMode(QLineEdit::Password);
    m_form->addRow(keyLabel(label, this), edit);
    m_widgets << edit;
    m_kinds << KPassword;
}

void FormDialog::addSpin(const QString& label, double value, double min, double max,
                         int decimals, const QString& suffix) {
    auto* spin = new QDoubleSpinBox(this);
    spin->setRange(min, max);
    spin->setDecimals(decimals);
    spin->setValue(value);
    if (!suffix.isEmpty()) spin->setSuffix(suffix);
    m_form->addRow(keyLabel(label, this), spin);
    m_widgets << spin;
    m_kinds << KSpin;
}

void FormDialog::addCombo(const QString& label, const QStringList& items, int current) {
    auto* combo = new QComboBox(this);
    combo->addItems(items);
    if (current >= 0 && current < items.size()) combo->setCurrentIndex(current);
    m_form->addRow(keyLabel(label, this), combo);
    m_widgets << combo;
    m_kinds << KCombo;
}

void FormDialog::setHint(const QString& text) {
    m_hint->setText(text);
    m_hint->setVisible(!text.isEmpty());
}

QString FormDialog::text(int index) const {
    if (index < 0 || index >= m_widgets.size()) return QString();
    if (auto* edit = qobject_cast<QLineEdit*>(m_widgets.at(index))) return edit->text().trimmed();
    return QString();
}

double FormDialog::number(int index) const {
    if (index < 0 || index >= m_widgets.size()) return 0.0;
    if (auto* spin = qobject_cast<QDoubleSpinBox*>(m_widgets.at(index))) return spin->value();
    return 0.0;
}

int FormDialog::comboIndex(int index) const {
    if (index < 0 || index >= m_widgets.size()) return 0;
    if (auto* combo = qobject_cast<QComboBox*>(m_widgets.at(index))) return combo->currentIndex();
    return 0;
}

QWidget* FormDialog::fieldAt(int index) const {
    if (index < 0 || index >= m_widgets.size()) return nullptr;
    return m_widgets.at(index);
}

} // namespace ui
