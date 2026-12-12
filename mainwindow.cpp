#include "mainwindow.h"

#include <QCloseEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QVBoxLayout>

#include "adminpage.h"
#include "business.h"
#include "logservice.h"
#include "repository.h"
#include "studentpage.h"
#include "teacherpage.h"
#include "uihelpers.h"

MainWindow::MainWindow(Repository* repo, BusinessService* business, LogService* logs,
                       const Account& account, QWidget* parent)
    : QMainWindow(parent), m_repo(repo), m_business(business), m_logs(logs), m_account(account) {
    buildUi();
}

void MainWindow::buildUi() {
    resize(1200, 780);
    setMinimumSize(980, 640);

    const QString displayName = ui::personName(*m_repo, m_account);
    const QString extra = ui::personExtra(*m_repo, m_account);
    setWindowTitle(QStringLiteral("学生成绩管理系统 — %1（%2）")
                       .arg(displayName, ui::roleBadge(m_account)));

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---------------- 顶部信息栏 ----------------
    auto* header = new QFrame(central);
    header->setObjectName(QStringLiteral("Header"));
    header->setFixedHeight(66);
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 0, 20, 0);
    headerLayout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("学生成绩管理系统"), header);
    title->setObjectName(QStringLiteral("HeaderTitle"));
    headerLayout->addWidget(title);

    auto* badge = new QLabel(ui::roleBadge(m_account), header);
    badge->setObjectName(QStringLiteral("Badge"));
    badge->setAlignment(Qt::AlignCenter);
    badge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    headerLayout->addWidget(badge, 0, Qt::AlignVCenter);
    headerLayout->addStretch();

    m_userLabel = new QLabel(
        QStringLiteral("%1 · %2").arg(displayName, extra), header);
    m_userLabel->setObjectName(QStringLiteral("Value"));
    headerLayout->addWidget(m_userLabel);

    auto* changePwdButton = new QPushButton(QStringLiteral("修改密码"), header);
    changePwdButton->setCursor(Qt::PointingHandCursor);
    changePwdButton->setToolTip(QStringLiteral("修改当前账号的登录密码"));
    headerLayout->addWidget(changePwdButton);

    auto* logoutButton = new QPushButton(QStringLiteral("注销"), header);
    logoutButton->setCursor(Qt::PointingHandCursor);
    logoutButton->setToolTip(QStringLiteral("退出当前账号，返回登录界面"));
    headerLayout->addWidget(logoutButton);

    root->addWidget(header);

    // ---------------- 角色页面 ----------------
    switch (m_account.role) {
        case Role::Student:
            m_page = new StudentPage(m_repo, m_business, m_account, central);
            break;
        case Role::Teacher:
            m_page = new TeacherPage(m_repo, m_business, m_account, central);
            break;
        case Role::Admin:
            m_page = new AdminPage(m_repo, m_business, m_logs, m_account, central);
            break;
    }
    if (m_page) root->addWidget(m_page, 1);

    setCentralWidget(central);

    statusBar()->showMessage(QStringLiteral("数据目录：%1      账号：%2")
                                 .arg(m_repo->dataDir(), m_account.username));

    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logout);
    connect(changePwdButton, &QPushButton::clicked, this, &MainWindow::changePassword);

    // 记住窗口大小
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) restoreGeometry(geometry);
}

void MainWindow::logout() {
    if (!ui::confirm(this, QStringLiteral("确定要注销当前账号并返回登录界面吗？"),
                     QStringLiteral("注销"))) {
        return;
    }
    if (m_logs) m_logs->recordLogout(m_account.username);
    else m_repo->log(m_account.username, QStringLiteral("退出系统"));
    m_switchAccount = true;
    close();
}

// ============================================================
//  修改本人登录密码
//  只做"原密码比对 + 两次输入一致 + 最短长度"的界面校验，
//  密码强度策略与失败锁定属于业务层。
// ============================================================
void MainWindow::changePassword() {
    ui::FormDialog dialog(QStringLiteral("修改登录密码"), this);
    dialog.addText(QStringLiteral("账号"), m_account.username);
    dialog.addPassword(QStringLiteral("原密码"));
    dialog.addPassword(QStringLiteral("新密码"));
    dialog.addPassword(QStringLiteral("确认新密码"));
    dialog.setHint(QStringLiteral("新密码不少于 6 位，修改后下次登录生效。"));
    if (dialog.exec() != QDialog::Accepted) return;

    const QString oldPassword = dialog.text(1);
    const QString newPassword = dialog.text(2);
    const QString confirmPassword = dialog.text(3);

    Account* account = m_repo->findAccount(m_account.username);
    if (!account) {
        ui::error(this, QStringLiteral("账号不存在，请重新登录"));
        return;
    }
    if (account->password != oldPassword) {
        ui::warn(this, QStringLiteral("原密码不正确"));
        return;
    }
    if (newPassword.size() < 6) {
        ui::warn(this, QStringLiteral("新密码不能少于 6 位"));
        return;
    }
    if (newPassword != confirmPassword) {
        ui::warn(this, QStringLiteral("两次输入的新密码不一致"));
        return;
    }
    if (newPassword == oldPassword) {
        ui::warn(this, QStringLiteral("新密码不能与原密码相同"));
        return;
    }
    if (!m_repo->setPassword(m_account.username, newPassword)) {
        ui::error(this, QStringLiteral("保存失败，请检查数据目录权限"));
        return;
    }
    if (m_logs) m_logs->recordPasswordChange(m_account.username);
    else m_repo->log(m_account.username, QStringLiteral("修改登录密码"));
    ui::info(this, QStringLiteral("密码修改成功，下次登录请使用新密码"));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::refreshCurrentPage() {
    if (auto* page = qobject_cast<StudentPage*>(m_page)) {
        page->refresh();
    } else if (auto* page = qobject_cast<TeacherPage*>(m_page)) {
        page->refresh();
    } else if (auto* page = qobject_cast<AdminPage*>(m_page)) {
        page->refresh();
    }
}
