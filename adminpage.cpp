#include "adminpage.h"

#include <QAbstractItemView>
#include <QDateTime>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include "repository.h"
#include "uihelpers.h"

namespace {

// 取当前选中行某一列的文本
QString selectedText(QTableWidget* table, int column) {
    const QList<QTableWidgetItem*> selected = table->selectedItems();
    if (selected.isEmpty()) return QString();
    QTableWidgetItem* item = table->item(selected.first()->row(), column);
    return item ? item->text() : QString();
}

// 一行按钮的工具条
QHBoxLayout* makeButtonRow(const QStringList& texts, QList<QPushButton*>* out,
                           QWidget* parent) {
    auto* row = new QHBoxLayout();
    row->setSpacing(10);
    for (const QString& t : texts) {
        auto* button = new QPushButton(t, parent);
        row->addWidget(button);
        if (out) *out << button;
    }
    row->addStretch();
    return row;
}

QString documentsDir() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QString timestampedName(const QString& prefix, const QString& suffix) {
    return documentsDir() + QStringLiteral("/%1_%2.%3")
                                .arg(prefix,
                                     QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"),
                                     suffix);
}

} // namespace

AdminPage::AdminPage(Repository* repo, const Account& account, QWidget* parent)
    : QWidget(parent), m_repo(repo), m_account(account) {
    buildUi();
    refresh();
}

void AdminPage::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);

    auto* header = ui::createCard(this);
    auto* headerLayout = qobject_cast<QVBoxLayout*>(header->layout());
    auto* headerRow = new QHBoxLayout();
    headerRow->addWidget(ui::pageTitle(QStringLiteral("系统管理"), header));
    headerRow->addStretch();
    auto* headerHint =
        ui::hintLabel(QStringLiteral("超级管理员拥有最高权限，请谨慎操作"), header);
    headerHint->setWordWrap(false);
    headerRow->addWidget(headerHint);
    headerLayout->addLayout(headerRow);
    root->addWidget(header);

    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildAccountTab(), QStringLiteral("账号管理"));
    tabs->addTab(buildStudentTab(), QStringLiteral("学生管理"));
    tabs->addTab(buildClassSubjectTab(), QStringLiteral("班级与科目"));
    tabs->addTab(buildLogTab(), QStringLiteral("操作日志"));
    tabs->addTab(buildDataTab(), QStringLiteral("数据与备份"));
    root->addWidget(tabs, 1);
}

// ============================================================
//  账号管理
// ============================================================
QWidget* AdminPage::buildAccountTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    // 顶部：说明 + 统计 + 全选开关
    auto* head = new QHBoxLayout();
    head->setSpacing(10);
    head->addWidget(ui::hintLabel(
        QStringLiteral("勾选需要操作的账号后可批量处理；学生 / 教师的“关联编号”需与学号 / 工号一致。"),
        page), 1);
    m_accountSummary = ui::valueLabel(QString(), page);
    head->addWidget(m_accountSummary);

    auto* checkAllButton = new QPushButton(QStringLiteral("全选"), page);
    checkAllButton->setToolTip(QStringLiteral("勾选表格中的全部账号"));
    head->addWidget(checkAllButton);

    auto* clearAllButton = new QPushButton(QStringLiteral("取消全选"), page);
    clearAllButton->setToolTip(QStringLiteral("清空所有勾选"));
    head->addWidget(clearAllButton);
    layout->addLayout(head);

    m_accountTable = ui::createTable(
        {QString(), QStringLiteral("用户名"), QStringLiteral("角色"), QStringLiteral("关联编号"),
         QStringLiteral("状态"), QStringLiteral("密码")},
        page);
    // 账号表支持多选 + 勾选框，两种方式任选
    m_accountTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_accountTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_accountTable->setColumnWidth(0, 40);
    layout->addWidget(m_accountTable, 1);

    QList<QPushButton*> buttons;
    auto* row = makeButtonRow({QStringLiteral("批量新增"), QStringLiteral("批量删除"),
                               QStringLiteral("批量禁用"), QStringLiteral("批量启用"),
                               QStringLiteral("批量重置密码"), QStringLiteral("全部重置密码")},
                              &buttons, page);
    layout->addLayout(row);

    QList<QPushButton*> singleButtons;
    auto* row2 = makeButtonRow({QStringLiteral("单个新增"), QStringLiteral("单个删除"),
                                QStringLiteral("启用 / 禁用"), QStringLiteral("修改单个角色")},
                               &singleButtons, page);
    layout->addLayout(row2);

    connect(checkAllButton, &QPushButton::clicked, this, [this]() {
        for (int r = 0; r < m_accountTable->rowCount(); ++r) {
            if (auto* item = m_accountTable->item(r, 0)) item->setCheckState(Qt::Checked);
        }
        reloadAccountSummary();
    });
    connect(clearAllButton, &QPushButton::clicked, this, [this]() {
        for (int r = 0; r < m_accountTable->rowCount(); ++r) {
            if (auto* item = m_accountTable->item(r, 0)) item->setCheckState(Qt::Unchecked);
        }
        reloadAccountSummary();
    });
    connect(m_accountTable, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem*) { reloadAccountSummary(); });

    connect(buttons.at(0), &QPushButton::clicked, this, &AdminPage::bulkAddAccounts);
    connect(buttons.at(1), &QPushButton::clicked, this, &AdminPage::bulkRemoveAccounts);
    connect(buttons.at(2), &QPushButton::clicked, this, &AdminPage::bulkDisableAccounts);
    connect(buttons.at(3), &QPushButton::clicked, this, &AdminPage::bulkEnableAccounts);
    connect(buttons.at(4), &QPushButton::clicked, this, &AdminPage::bulkResetPasswords);
    connect(buttons.at(5), &QPushButton::clicked, this, &AdminPage::resetAllPasswords);

    connect(singleButtons.at(0), &QPushButton::clicked, this, &AdminPage::addAccount);
    connect(singleButtons.at(1), &QPushButton::clicked, this, &AdminPage::removeAccount);
    connect(singleButtons.at(2), &QPushButton::clicked, this, &AdminPage::toggleAccount);
    connect(singleButtons.at(3), &QPushButton::clicked, this, &AdminPage::changeRole);
    return page;
}

// ============================================================
//  学生管理
// ============================================================
QWidget* AdminPage::buildStudentTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    layout->addWidget(ui::hintLabel(
        QStringLiteral("删除学生会同时清理其成绩与关联账号，操作不可撤销。"), page));

    m_studentTable = ui::createTable(
        {QStringLiteral("学号"), QStringLiteral("姓名"), QStringLiteral("性别"),
         QStringLiteral("年级"), QStringLiteral("班级"), QStringLiteral("联系方式")},
        page);
    layout->addWidget(m_studentTable, 1);

    QList<QPushButton*> buttons;
    auto* row = makeButtonRow(
        {QStringLiteral("新增学生"), QStringLiteral("编辑信息"), QStringLiteral("删除学生")},
        &buttons, page);
    layout->addLayout(row);

    connect(buttons.at(0), &QPushButton::clicked, this, &AdminPage::addStudent);
    connect(buttons.at(1), &QPushButton::clicked, this, &AdminPage::editStudent);
    connect(buttons.at(2), &QPushButton::clicked, this, &AdminPage::removeStudent);
    return page;
}

// ============================================================
//  班级与科目
// ============================================================
QWidget* AdminPage::buildClassSubjectTab() {
    auto* page = new QWidget(this);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(16);

    // 左：班级
    auto* classCard = ui::createCard(page);
    auto* classLayout = qobject_cast<QVBoxLayout*>(classCard->layout());
    classLayout->addWidget(ui::pageTitle(QStringLiteral("班级"), classCard));
    m_classTable = ui::createTable({QStringLiteral("班级"), QStringLiteral("年级")}, classCard);
    classLayout->addWidget(m_classTable, 1);
    {
        QList<QPushButton*> buttons;
        classLayout->addLayout(
            makeButtonRow({QStringLiteral("新增班级"), QStringLiteral("删除班级")}, &buttons,
                          classCard));
        connect(buttons.at(0), &QPushButton::clicked, this, &AdminPage::addClass);
        connect(buttons.at(1), &QPushButton::clicked, this, &AdminPage::removeClass);
    }
    layout->addWidget(classCard, 1);

    // 右：科目
    auto* subjectCard = ui::createCard(page);
    auto* subjectLayout = qobject_cast<QVBoxLayout*>(subjectCard->layout());
    subjectLayout->addWidget(ui::pageTitle(QStringLiteral("科目"), subjectCard));
    m_subjectTable =
        ui::createTable({QStringLiteral("科目"), QStringLiteral("满分")}, subjectCard);
    subjectLayout->addWidget(m_subjectTable, 1);
    {
        QList<QPushButton*> buttons;
        subjectLayout->addLayout(
            makeButtonRow({QStringLiteral("新增科目"), QStringLiteral("删除科目")}, &buttons,
                          subjectCard));
        connect(buttons.at(0), &QPushButton::clicked, this, &AdminPage::addSubject);
        connect(buttons.at(1), &QPushButton::clicked, this, &AdminPage::removeSubject);
    }
    layout->addWidget(subjectCard, 1);

    return page;
}

// ============================================================
//  操作日志（数据来自 A 的 Repository::logs）
// ============================================================
QWidget* AdminPage::buildLogTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    auto* head = new QHBoxLayout();
    auto* logHint = ui::hintLabel(
        QStringLiteral("系统自动记录登录与各类操作；日志的采集规则与审计策略由业务层（C）统一完善。"),
        page);
    logHint->setWordWrap(false);
    head->addWidget(logHint);
    head->addStretch();
    auto* refreshButton = new QPushButton(QStringLiteral("刷新"), page);
    head->addWidget(refreshButton);
    layout->addLayout(head);

    m_logTable = ui::createTable(
        {QStringLiteral("时间"), QStringLiteral("操作者"), QStringLiteral("操作内容")}, page);
    layout->addWidget(m_logTable, 1);

    connect(refreshButton, &QPushButton::clicked, this, &AdminPage::reloadLogs);
    return page;
}

// ============================================================
//  数据与备份
// ============================================================
QWidget* AdminPage::buildDataTab() {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(14);

    auto* infoCard = ui::createCard(page);
    auto* infoLayout = qobject_cast<QVBoxLayout*>(infoCard->layout());
    infoLayout->addWidget(ui::pageTitle(QStringLiteral("数据概览"), infoCard));
    m_dataInfo = ui::hintLabel(QString(), infoCard);
    infoLayout->addWidget(m_dataInfo);
    layout->addWidget(infoCard);

    auto* opCard = ui::createCard(page);
    auto* opLayout = qobject_cast<QVBoxLayout*>(opCard->layout());
    opLayout->addWidget(ui::pageTitle(QStringLiteral("批量操作"), opCard));

    QList<QPushButton*> buttons;
    opLayout->addLayout(makeButtonRow({QStringLiteral("备份数据"), QStringLiteral("从备份还原")},
                                      &buttons, opCard));
    connect(buttons.at(0), &QPushButton::clicked, this, &AdminPage::backup);
    connect(buttons.at(1), &QPushButton::clicked, this, &AdminPage::restore);

    QList<QPushButton*> importButtons;
    opLayout->addLayout(makeButtonRow({QStringLiteral("导入学生名单"), QStringLiteral("导入成绩")},
                                      &importButtons, opCard));
    connect(importButtons.at(0), &QPushButton::clicked, this, &AdminPage::importStudents);
    connect(importButtons.at(1), &QPushButton::clicked, this, &AdminPage::importScores);

    QList<QPushButton*> exportButtons;
    opLayout->addLayout(makeButtonRow({QStringLiteral("导出全部学生"), QStringLiteral("导出全部成绩")},
                                      &exportButtons, opCard));
    connect(exportButtons.at(0), &QPushButton::clicked, this, &AdminPage::exportStudents);
    connect(exportButtons.at(1), &QPushButton::clicked, this, &AdminPage::exportScores);

    opLayout->addWidget(ui::hintLabel(
        QStringLiteral("导入文件格式为 CSV：学生 → 学号,姓名,性别,年级,班级,联系方式；"
                       "成绩 → 学号,科目,成绩。备份与还原会复制整个 data 目录。"),
        opCard));
    layout->addWidget(opCard);
    layout->addStretch();

    return page;
}

// ============================================================
//  刷新
// ============================================================
void AdminPage::refresh() {
    reloadAccounts();
    reloadStudents();
    reloadClasses();
    reloadSubjects();
    reloadLogs();
    updateDataInfo();
}

void AdminPage::reloadAccounts() {
    // 重新填充时 itemChanged 会反复触发，先断开避免刷屏
    const bool oldBlocked = m_accountTable->blockSignals(true);
    ui::clearTable(m_accountTable);
    for (const Account& a : m_repo->accounts()) {
        const int row = m_accountTable->rowCount();
        m_accountTable->insertRow(row);
        m_accountTable->setRowHeight(row, 34);
        auto* check = new QTableWidgetItem();
        check->setCheckState(Qt::Unchecked);
        check->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        m_accountTable->setItem(row, 0, check);

        const QStringList values = {a.username, roleName(a.role), a.linkId,
                                    a.enabled ? QStringLiteral("正常")
                                              : QStringLiteral("已禁用"),
                                    QString(6, QChar(0x25CF))};
        for (int i = 0; i < values.size(); ++i) {
            m_accountTable->setItem(row, i + 1, new QTableWidgetItem(values.at(i)));
        }
    }
    m_accountTable->blockSignals(oldBlocked);
    reloadAccountSummary();
}

void AdminPage::reloadAccountSummary() {
    const int total = m_accountTable->rowCount();
    int checked = 0, disabled = 0;
    for (int r = 0; r < total; ++r) {
        if (auto* item = m_accountTable->item(r, 0)) {
            if (item->checkState() == Qt::Checked) ++checked;
        }
        if (auto* state = m_accountTable->item(r, 4)) {
            if (state->text() == QStringLiteral("已禁用")) ++disabled;
        }
    }
    m_accountSummary->setText(
        QStringLiteral("共 %1 个账号（禁用 %2）· 已勾选 %3")
            .arg(total).arg(disabled).arg(checked));
}

// 勾选框优先；没勾选时退化为“选中的行”
QList<Account> AdminPage::checkedAccounts() const {
    QList<Account> out;
    for (int r = 0; r < m_accountTable->rowCount(); ++r) {
        auto* check = m_accountTable->item(r, 0);
        if (!check || check->checkState() != Qt::Checked) continue;
        auto* name = m_accountTable->item(r, 1);
        if (!name) continue;
        if (Account* a = m_repo->findAccount(name->text())) out << *a;
    }
    return out;
}

QList<Account> AdminPage::selectedAccounts() const {
    QList<Account> out;
    for (QTableWidgetItem* item : m_accountTable->selectedItems()) {
        if (!item || item->column() != 1) continue;
        if (Account* a = m_repo->findAccount(item->text())) out << *a;
    }
    return out;
}

QStringList AdminPage::targetUsernames() {
    QList<Account> list = checkedAccounts();
    if (list.isEmpty()) list = selectedAccounts();

    // 去重
    QStringList names;
    for (const Account& a : list) {
        if (!names.contains(a.username)) names << a.username;
    }
    return names;
}

void AdminPage::reloadStudents() {
    ui::clearTable(m_studentTable);
    for (const Student& s : m_repo->students()) {
        ui::appendRow(m_studentTable, {s.id, s.name, s.gender, s.grade, s.className, s.phone});
    }
}

void AdminPage::reloadClasses() {
    ui::clearTable(m_classTable);
    for (const ClassRoom& c : m_repo->classes()) {
        ui::appendRow(m_classTable, {c.name, c.grade}, true);
    }
}

void AdminPage::reloadSubjects() {
    ui::clearTable(m_subjectTable);
    for (const Subject& s : m_repo->subjects()) {
        ui::appendRow(m_subjectTable, {s.name, QString::number(s.fullScore, 'f', 0)}, true);
    }
}

void AdminPage::reloadLogs() {
    ui::clearTable(m_logTable);
    const std::vector<LogRecord>& logs = m_repo->logs();
    // 最新的记录排在最前面，方便管理员查看
    for (auto it = logs.rbegin(); it != logs.rend(); ++it) {
        ui::appendRow(m_logTable, {it->time, it->user, it->action});
    }
}

void AdminPage::updateDataInfo() {
    m_dataInfo->setText(
        QStringLiteral("数据目录：%1\n学生 %2 人 · 班级 %3 个 · 科目 %4 门 · 账号 %5 个 · 日志 %6 条")
            .arg(m_repo->dataDir())
            .arg(m_repo->students().size())
            .arg(m_repo->classes().size())
            .arg(m_repo->subjects().size())
            .arg(m_repo->accounts().size())
            .arg(m_repo->logs().size()));
}

// ============================================================
//  账号操作
// ============================================================
void AdminPage::addAccount() {
    ui::FormDialog dialog(QStringLiteral("新增账号"), this);
    dialog.addText(QStringLiteral("用户名"), QString(), QStringLiteral("学生填学号，教师填工号"));
    dialog.addPassword(QStringLiteral("初始密码"), QStringLiteral("123456"));
    dialog.addCombo(QStringLiteral("角色"),
                    {QStringLiteral("学生"), QStringLiteral("教师"), QStringLiteral("超级管理员")});
    dialog.addText(QStringLiteral("关联编号"), QString(), QStringLiteral("学生学号 / 教师工号"));
    dialog.setHint(QStringLiteral("只创建登录账号；学生档案请在「学生管理」中建档。"));
    if (dialog.exec() != QDialog::Accepted) return;

    Account account;
    account.username = dialog.text(0);
    account.password = dialog.text(1);
    account.role = static_cast<Role>(dialog.comboIndex(2));
    account.linkId = dialog.text(3);
    if (account.password.isEmpty()) account.password = QStringLiteral("123456");

    if (account.username.isEmpty()) {
        ui::warn(this, QStringLiteral("用户名不能为空"));
        return;
    }
    if (!m_repo->addAccount(account)) {
        ui::warn(this, QStringLiteral("用户名已存在：") + account.username);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("新增账号 %1").arg(account.username));
    ui::info(this, QStringLiteral("账号已创建"));
    refresh();
}

void AdminPage::removeAccount() {
    const QString username = selectedText(m_accountTable, 1);
    if (username.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个账号"));
        return;
    }
    if (username == m_account.username) {
        ui::warn(this, QStringLiteral("不能删除当前登录的账号"));
        return;
    }
    if (!ui::confirm(this, QStringLiteral("确定删除账号「%1」吗？").arg(username),
                     QStringLiteral("删除"))) {
        return;
    }
    if (!m_repo->removeAccount(username)) {
        ui::error(this, QStringLiteral("删除失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("删除账号 %1").arg(username));
    refresh();
}

void AdminPage::toggleAccount() {
    const QString username = selectedText(m_accountTable, 1);
    if (username.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个账号"));
        return;
    }
    Account* account = m_repo->findAccount(username);
    if (!account) return;
    const bool target = !account->enabled;
    if (!m_repo->setEnabled(username, target)) {
        ui::error(this, QStringLiteral("操作失败"));
        return;
    }
    m_repo->log(m_account.username,
                QStringLiteral("%1账号 %2").arg(target ? QStringLiteral("启用")
                                                       : QStringLiteral("禁用"),
                                                 username));
    refresh();
}

void AdminPage::resetPassword() {
    const QString username = selectedText(m_accountTable, 1);
    if (username.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个账号"));
        return;
    }
    ui::FormDialog dialog(QStringLiteral("重置密码"), this);
    dialog.addText(QStringLiteral("账号"), username);
    dialog.addPassword(QStringLiteral("新密码"), QStringLiteral("123456"));
    dialog.setHint(QStringLiteral("重置后请提醒该用户尽快修改密码。"));
    if (dialog.exec() != QDialog::Accepted) return;

    const QString password = dialog.text(1);
    if (password.isEmpty()) {
        ui::warn(this, QStringLiteral("密码不能为空"));
        return;
    }
    if (!m_repo->setPassword(username, password)) {
        ui::error(this, QStringLiteral("重置失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("重置账号 %1 的密码").arg(username));
    ui::info(this, QStringLiteral("密码已重置"));
}

void AdminPage::changeRole() {
    const QString username = selectedText(m_accountTable, 1);
    if (username.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个账号"));
        return;
    }
    Account* account = m_repo->findAccount(username);
    if (!account) return;

    ui::FormDialog dialog(QStringLiteral("修改角色"), this);
    dialog.addText(QStringLiteral("账号"), username);
    dialog.addCombo(QStringLiteral("角色"),
                    {QStringLiteral("学生"), QStringLiteral("教师"), QStringLiteral("超级管理员")},
                    static_cast<int>(account->role));
    dialog.setHint(QStringLiteral("修改角色会立即改变该账号登录后可见的界面。"));
    if (dialog.exec() != QDialog::Accepted) return;

    const Role role = static_cast<Role>(dialog.comboIndex(1));
    if (!m_repo->setRole(username, role)) {
        ui::error(this, QStringLiteral("修改失败"));
        return;
    }
    m_repo->log(m_account.username,
                QStringLiteral("将账号 %1 的角色改为 %2").arg(username, roleName(role)));
    ui::info(this, QStringLiteral("角色已修改，该账号下次登录生效"));
    refresh();
}

// ============================================================
//  账号批量操作（全局账号管理）
//  统一约定：优先用勾选框选中的账号，没有勾选则用表格里选中的行；
//  都为空时提示用户去选。
// ============================================================
void AdminPage::bulkAddAccounts() {
    ui::FormDialog dialog(QStringLiteral("批量新增账号"), this);
    dialog.addCombo(QStringLiteral("为谁建号"),
                    {QStringLiteral("全体学生（按学号）"), QStringLiteral("全体教师（按工号）"),
                     QStringLiteral("缺失账号的学生"), QStringLiteral("缺失账号的教师")},
                    0);
    dialog.addPassword(QStringLiteral("初始密码"), QStringLiteral("123456"));
    dialog.setHint(QStringLiteral("只会为还没有账号的人建号，已有账号的不会重复创建。"));
    if (dialog.exec() != QDialog::Accepted) return;

    const int mode = dialog.comboIndex(0);
    QString password = dialog.text(1);
    if (password.isEmpty()) password = QStringLiteral("123456");

    std::vector<Account> batch;
    int skipped = 0;

    if (mode == 0 || mode == 2) {   // 学生
        for (const Student& s : m_repo->students()) {
            if (m_repo->findAccount(s.id)) { ++skipped; continue; }
            Account a;
            a.username = s.id;
            a.role = Role::Student;
            a.password = password;
            a.linkId = s.id;
            batch.push_back(a);
        }
    } else {                        // 教师
        for (const Teacher& t : m_repo->teachers()) {
            if (m_repo->findAccount(t.id)) { ++skipped; continue; }
            Account a;
            a.username = t.id;
            a.role = Role::Teacher;
            a.password = password;
            a.linkId = t.id;
            batch.push_back(a);
        }
    }

    if (batch.empty()) {
        ui::info(this, QStringLiteral("没有需要新建的账号（已有账号 %1 个，已跳过）")
                           .arg(skipped));
        return;
    }
    if (!ui::confirm(this,
                     QStringLiteral("将为 %1 个对象创建账号，初始密码 %2。\n已有账号 %3 个将跳过，继续？")
                         .arg(batch.size())
                         .arg(password)
                         .arg(skipped),
                     QStringLiteral("创建"))) {
        return;
    }

    const int added = m_repo->addAccounts(batch);
    m_repo->log(m_account.username,
                QStringLiteral("批量新增账号 %1 个").arg(added));
    ui::info(this, QStringLiteral("已新增 %1 个账号，跳过 %2 个已有账号")
                       .arg(added).arg(skipped));
    refresh();
}

void AdminPage::bulkRemoveAccounts() {
    const QStringList names = targetUsernames();
    if (names.isEmpty()) {
        ui::warn(this, QStringLiteral("请先勾选或选中要删除的账号"));
        return;
    }
    if (names.contains(m_account.username)) {
        ui::warn(this, QStringLiteral("所选账号中包含当前登录的账号，请取消勾选后再试"));
        return;
    }
    if (!ui::confirm(this,
                     QStringLiteral("确定批量删除这 %1 个账号吗？\n%2")
                         .arg(names.size())
                         .arg(names.join(QStringLiteral("、"))),
                     QStringLiteral("删除"))) {
        return;
    }
    const int removed = m_repo->removeAccounts(names);
    m_repo->log(m_account.username,
                QStringLiteral("批量删除账号 %1 个").arg(removed));
    ui::info(this, QStringLiteral("已删除 %1 个账号").arg(removed));
    refresh();
}

void AdminPage::bulkDisableAccounts() {
    const QStringList names = targetUsernames();
    if (names.isEmpty()) {
        ui::warn(this, QStringLiteral("请先勾选或选中要禁用的账号"));
        return;
    }
    if (names.contains(m_account.username)) {
        ui::warn(this, QStringLiteral("不能禁用当前登录的账号，请取消勾选后再试"));
        return;
    }
    if (!ui::confirm(this, QStringLiteral("确定禁用这 %1 个账号吗？禁用后无法登录。")
                               .arg(names.size()),
                     QStringLiteral("禁用"))) {
        return;
    }
    const int changed = m_repo->setEnabledBatch(names, false);
    m_repo->log(m_account.username,
                QStringLiteral("批量禁用账号 %1 个").arg(changed));
    ui::info(this, QStringLiteral("已禁用 %1 个账号").arg(changed));
    refresh();
}

void AdminPage::bulkEnableAccounts() {
    const QStringList names = targetUsernames();
    if (names.isEmpty()) {
        ui::warn(this, QStringLiteral("请先勾选或选中要启用的账号"));
        return;
    }
    const int changed = m_repo->setEnabledBatch(names, true);
    m_repo->log(m_account.username,
                QStringLiteral("批量启用账号 %1 个").arg(changed));
    ui::info(this, QStringLiteral("已启用 %1 个账号").arg(changed));
    refresh();
}

void AdminPage::bulkResetPasswords() {
    const QStringList names = targetUsernames();
    if (names.isEmpty()) {
        ui::warn(this, QStringLiteral("请先勾选或选中要重置密码的账号"));
        return;
    }
    ui::FormDialog dialog(QStringLiteral("批量重置密码"), this);
    dialog.addText(QStringLiteral("账号数量"), QString::number(names.size()));
    dialog.addPassword(QStringLiteral("新密码"), QStringLiteral("123456"));
    dialog.setHint(QStringLiteral("这 %1 个账号的密码会统一改为新密码。").arg(names.size()));
    if (dialog.exec() != QDialog::Accepted) return;

    QString password = dialog.text(1);
    if (password.isEmpty()) {
        ui::warn(this, QStringLiteral("密码不能为空"));
        return;
    }
    const int changed = m_repo->resetPasswords(names, password);
    m_repo->log(m_account.username,
                QStringLiteral("批量重置 %1 个账号的密码").arg(changed));
    ui::info(this, QStringLiteral("已重置 %1 个账号的密码").arg(changed));
    refresh();
}

void AdminPage::resetAllPasswords() {
    ui::FormDialog dialog(QStringLiteral("全部重置密码"), this);
    dialog.addText(QStringLiteral("账号总数"),
                   QString::number(m_repo->accounts().size()));
    dialog.addPassword(QStringLiteral("统一密码"), QStringLiteral("123456"));
    dialog.setHint(QStringLiteral("系统内所有账号（含当前管理员）的密码都会改为统一密码。"));
    if (dialog.exec() != QDialog::Accepted) return;

    QString password = dialog.text(1);
    if (password.isEmpty()) {
        ui::warn(this, QStringLiteral("密码不能为空"));
        return;
    }
    if (!ui::confirm(this,
                     QStringLiteral("将重置全部 %1 个账号的密码，包括当前登录的账号。\n"
                                    "重置后下次登录须使用新密码，确定继续？")
                         .arg(m_repo->accounts().size()),
                     QStringLiteral("全部重置"))) {
        return;
    }
    const int changed = m_repo->resetAllPasswords(password);
    m_repo->log(m_account.username,
                QStringLiteral("初始化全部 %1 个账号的密码").arg(changed));
    ui::info(this, QStringLiteral("已重置全部 %1 个账号的密码").arg(changed));
    refresh();
}

// ============================================================
//  学生操作
// ============================================================
void AdminPage::addStudent() {
    QStringList classNames;
    for (const ClassRoom& c : m_repo->classes()) classNames << c.name;
    if (classNames.isEmpty()) classNames << QStringLiteral("软件2501");

    ui::FormDialog dialog(QStringLiteral("新增学生"), this);
    dialog.addText(QStringLiteral("学号"));
    dialog.addText(QStringLiteral("姓名"));
    dialog.addCombo(QStringLiteral("性别"), {QStringLiteral("男"), QStringLiteral("女")});
    dialog.addText(QStringLiteral("年级"), QStringLiteral("2025"));
    dialog.addCombo(QStringLiteral("班级"), classNames, 0);
    dialog.addText(QStringLiteral("联系方式"));
    dialog.setHint(QStringLiteral("建档后如需登录，请在「账号管理」中用该学号创建账号。"));
    if (dialog.exec() != QDialog::Accepted) return;

    Student student;
    student.id = dialog.text(0);
    student.name = dialog.text(1);
    student.gender = dialog.comboIndex(2) == 1 ? QStringLiteral("女") : QStringLiteral("男");
    student.grade = dialog.text(3);
    student.className = classNames.value(dialog.comboIndex(4));
    student.phone = dialog.text(5);

    if (student.id.isEmpty() || student.name.isEmpty()) {
        ui::warn(this, QStringLiteral("学号与姓名不能为空"));
        return;
    }
    if (!m_repo->addStudent(student)) {
        ui::warn(this, QStringLiteral("学号已存在：") + student.id);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("新增学生 %1").arg(student.id));
    ui::info(this, QStringLiteral("学生档案已创建"));
    refresh();
}

void AdminPage::editStudent() {
    const QString studentId = selectedText(m_studentTable, 0);
    if (studentId.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一名学生"));
        return;
    }
    Student* student = m_repo->findStudent(studentId);
    if (!student) return;

    QStringList classNames;
    for (const ClassRoom& c : m_repo->classes()) classNames << c.name;
    int classIndex = 0;
    for (int i = 0; i < classNames.size(); ++i) {
        if (classNames.at(i) == student->className) classIndex = i;
    }
    if (classNames.isEmpty()) classNames << student->className;

    ui::FormDialog dialog(QStringLiteral("编辑学生信息"), this);
    dialog.addText(QStringLiteral("学号"), student->id);
    dialog.addText(QStringLiteral("姓名"), student->name);
    dialog.addCombo(QStringLiteral("性别"), {QStringLiteral("男"), QStringLiteral("女")},
                    student->gender == QStringLiteral("女") ? 1 : 0);
    dialog.addText(QStringLiteral("年级"), student->grade);
    dialog.addCombo(QStringLiteral("班级"), classNames, classIndex);
    dialog.addText(QStringLiteral("联系方式"), student->phone);
    if (dialog.exec() != QDialog::Accepted) return;

    if (dialog.text(1).isEmpty()) {
        ui::warn(this, QStringLiteral("姓名不能为空"));
        return;
    }
    Student updated = *student;
    updated.name = dialog.text(1);
    updated.gender = dialog.comboIndex(2) == 1 ? QStringLiteral("女") : QStringLiteral("男");
    updated.grade = dialog.text(3);
    updated.className = classNames.value(dialog.comboIndex(4));
    updated.phone = dialog.text(5);

    if (!m_repo->updateStudent(updated)) {
        ui::error(this, QStringLiteral("保存失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("修改学生 %1 的信息").arg(updated.id));
    refresh();
}

void AdminPage::removeStudent() {
    const QString studentId = selectedText(m_studentTable, 0);
    if (studentId.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一名学生"));
        return;
    }
    Student* student = m_repo->findStudent(studentId);
    const QString name = student ? student->name : studentId;
    if (!ui::confirm(this,
                     QStringLiteral("删除学生「%1 %2」将同时删除其成绩与登录账号，确定继续？")
                         .arg(name, studentId),
                     QStringLiteral("删除"))) {
        return;
    }
    if (!m_repo->removeStudent(studentId)) {
        ui::error(this, QStringLiteral("删除失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("删除学生 %1").arg(studentId));
    refresh();
}

// ============================================================
//  班级 / 科目
// ============================================================
void AdminPage::addClass() {
    ui::FormDialog dialog(QStringLiteral("新增班级"), this);
    dialog.addText(QStringLiteral("班级名称"), QString(), QStringLiteral("如 软件2502"));
    dialog.addText(QStringLiteral("年级"), QStringLiteral("2025"));
    if (dialog.exec() != QDialog::Accepted) return;

    ClassRoom classroom;
    classroom.name = dialog.text(0);
    classroom.grade = dialog.text(1);
    if (classroom.name.isEmpty()) {
        ui::warn(this, QStringLiteral("班级名称不能为空"));
        return;
    }
    if (!m_repo->addClass(classroom)) {
        ui::warn(this, QStringLiteral("班级已存在：") + classroom.name);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("新增班级 %1").arg(classroom.name));
    refresh();
}

void AdminPage::removeClass() {
    const QString className = selectedText(m_classTable, 0);
    if (className.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个班级"));
        return;
    }
    const int count = static_cast<int>(m_repo->studentsOfClass(className).size());
    if (count > 0) {
        ui::warn(this,
                 QStringLiteral("班级「%1」下还有 %2 名学生，请先调整学生所属班级后再删除。")
                     .arg(className, QString::number(count)));
        return;
    }
    if (!ui::confirm(this, QStringLiteral("确定删除班级「%1」吗？").arg(className),
                     QStringLiteral("删除"))) {
        return;
    }
    if (!m_repo->removeClass(className)) {
        ui::error(this, QStringLiteral("删除失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("删除班级 %1").arg(className));
    refresh();
}

void AdminPage::addSubject() {
    ui::FormDialog dialog(QStringLiteral("新增科目"), this);
    dialog.addText(QStringLiteral("科目名称"), QString(), QStringLiteral("如 生物"));
    dialog.addSpin(QStringLiteral("满分"), 100.0, 1.0, 1000.0, 0, QStringLiteral(" 分"));
    if (dialog.exec() != QDialog::Accepted) return;

    Subject subject;
    subject.name = dialog.text(0);
    subject.fullScore = dialog.number(1);
    if (subject.name.isEmpty()) {
        ui::warn(this, QStringLiteral("科目名称不能为空"));
        return;
    }
    if (!m_repo->addSubject(subject)) {
        ui::warn(this, QStringLiteral("科目已存在：") + subject.name);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("新增科目 %1").arg(subject.name));
    refresh();
}

void AdminPage::removeSubject() {
    const QString subjectName = selectedText(m_subjectTable, 0);
    if (subjectName.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在列表中选择一个科目"));
        return;
    }
    if (!ui::confirm(this,
                     QStringLiteral("删除科目「%1」会同时删除该科目的所有成绩，确定继续？")
                         .arg(subjectName),
                     QStringLiteral("删除"))) {
        return;
    }
    if (!m_repo->removeSubject(subjectName)) {
        ui::error(this, QStringLiteral("删除失败"));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("删除科目 %1").arg(subjectName));
    refresh();
}

// ============================================================
//  数据备份 / 导入导出
// ============================================================
void AdminPage::backup() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择备份存放目录"), documentsDir());
    if (dir.isEmpty()) return;

    QString message;
    if (!m_repo->backupTo(dir, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("备份数据到 %1").arg(dir));
    ui::info(this, message);
}

void AdminPage::restore() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择备份目录（包含 backup_ 子目录的上级目录）"), documentsDir());
    if (dir.isEmpty()) return;
    if (!ui::confirm(this, QStringLiteral("还原会用备份数据覆盖当前数据，确定继续？"),
                     QStringLiteral("还原"))) {
        return;
    }

    QString message;
    if (!m_repo->restoreFrom(dir, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("从 %1 还原数据").arg(dir));
    ui::info(this, message);
    refresh();
}

void AdminPage::importStudents() {
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择学生名单文件"), documentsDir(),
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*.*)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->importStudentsCsv(file, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导入学生名单 %1").arg(file));
    ui::info(this, message);
    refresh();
}

void AdminPage::importScores() {
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择成绩文件"), documentsDir(),
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*.*)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->importScoresCsv(file, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导入成绩 %1").arg(file));
    ui::info(this, message);
    refresh();
}

void AdminPage::exportStudents() {
    const QString path =
        QFileDialog::getSaveFileName(this, QStringLiteral("导出全部学生"),
                                     timestampedName(QStringLiteral("学生名单_全部"), QStringLiteral("csv")),
                                     QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) return;

    QString message;
    if (!m_repo->exportStudentsCsv(path, QString(), &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出学生名单"));
    ui::info(this, message + QStringLiteral("\n文件：") + path);
}

void AdminPage::exportScores() {
    const QString path =
        QFileDialog::getSaveFileName(this, QStringLiteral("导出全部成绩"),
                                     timestampedName(QStringLiteral("成绩单_全部"), QStringLiteral("csv")),
                                     QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) return;

    QString message;
    if (!m_repo->exportScoresCsv(path, QString(), &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出全部成绩"));
    ui::info(this, message + QStringLiteral("\n文件：") + path);
}
