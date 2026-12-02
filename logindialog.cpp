#include "logindialog.h"

#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include "repository.h"
#include "uihelpers.h"

LoginDialog::LoginDialog(Repository* repo, QWidget* parent)
    : QDialog(parent), m_repo(repo) {
    buildUi();
    restoreLastUser();
}

void LoginDialog::buildUi() {
    setWindowTitle(QStringLiteral("学生成绩管理系统 · 登录"));
    setFixedSize(880, 520);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---------------- 左侧品牌区 ----------------
    auto* brand = new QFrame(this);
    brand->setObjectName(QStringLiteral("Brand"));
    brand->setFixedWidth(360);
    auto* brandLayout = new QVBoxLayout(brand);
    brandLayout->setContentsMargins(36, 44, 36, 36);
    brandLayout->setSpacing(10);

    auto* brandTitle = new QLabel(QStringLiteral("学生成绩\n管理系统"), brand);
    brandTitle->setObjectName(QStringLiteral("BrandTitle"));
    brandLayout->addWidget(brandTitle);

    auto* brandSub = new QLabel(QStringLiteral("C++ 面向对象程序设计 · 课程实践"), brand);
    brandSub->setObjectName(QStringLiteral("BrandSub"));
    brandLayout->addWidget(brandSub);

    brandLayout->addSpacing(28);
    const QStringList features = {
        QStringLiteral("学生  ·  学业成绩自助查询"),
        QStringLiteral("教师  ·  本班成绩与排名管理"),
        QStringLiteral("管理员 ·  账号与全量数据维护"),
    };
    for (const QString& f : features) {
        auto* line = new QLabel(f, brand);
        line->setObjectName(QStringLiteral("BrandSub"));
        brandLayout->addWidget(line);
    }
    brandLayout->addStretch();

    auto* tip = new QLabel(QStringLiteral("账号由管理员统一创建，学生无自主注册权限。"),
                           brand);
    tip->setObjectName(QStringLiteral("BrandSub"));
    tip->setWordWrap(true);
    brandLayout->addWidget(tip);

    root->addWidget(brand);

    // ---------------- 右侧登录表单 ----------------
    auto* formArea = new QWidget(this);
    formArea->setObjectName(QStringLiteral("LoginArea"));
    auto* formLayout = new QVBoxLayout(formArea);
    formLayout->setContentsMargins(64, 56, 64, 40);
    formLayout->setSpacing(0);

    auto* title = new QLabel(QStringLiteral("欢迎登录"), formArea);
    title->setObjectName(QStringLiteral("PageTitle"));
    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 6);
    titleFont.setBold(true);
    title->setFont(titleFont);
    formLayout->addWidget(title);

    auto* subtitle = new QLabel(QStringLiteral("请使用管理员分配的账号登录"), formArea);
    subtitle->setObjectName(QStringLiteral("Hint"));
    formLayout->addWidget(subtitle);
    formLayout->addSpacing(26);

    auto* userKey = ui::keyLabel(QStringLiteral("账号"), formArea);
    formLayout->addWidget(userKey);
    m_userEdit = new QLineEdit(formArea);
    m_userEdit->setObjectName(QStringLiteral("LoginEdit"));
    m_userEdit->setPlaceholderText(QStringLiteral("学号 / 工号 / 管理员账号"));
    m_userEdit->setClearButtonEnabled(true);
    formLayout->addWidget(m_userEdit);
    formLayout->addSpacing(16);

    auto* pwdKey = ui::keyLabel(QStringLiteral("密码"), formArea);
    formLayout->addWidget(pwdKey);
    m_pwdEdit = new QLineEdit(formArea);
    m_pwdEdit->setObjectName(QStringLiteral("LoginEdit"));
    m_pwdEdit->setEchoMode(QLineEdit::Password);
    m_pwdEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    formLayout->addWidget(m_pwdEdit);
    formLayout->addSpacing(8);

    m_showPwd = new QCheckBox(QStringLiteral("显示密码"), formArea);
    formLayout->addWidget(m_showPwd);
    formLayout->addSpacing(6);

    m_errorLabel = new QLabel(QString(), formArea);
    m_errorLabel->setObjectName(QStringLiteral("ErrorLabel"));
    m_errorLabel->setMinimumHeight(18);
    formLayout->addWidget(m_errorLabel);
    formLayout->addSpacing(10);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(10);
    m_loginButton = new QPushButton(QStringLiteral("登 录"), formArea);
    m_loginButton->setObjectName(QStringLiteral("Primary"));
    m_loginButton->setMinimumHeight(40);
    m_loginButton->setDefault(true);
    auto* quitButton = new QPushButton(QStringLiteral("退出"), formArea);
    quitButton->setMinimumHeight(40);
    quitButton->setMinimumWidth(92);
    buttonRow->addWidget(m_loginButton, 1);
    buttonRow->addWidget(quitButton, 0);
    formLayout->addLayout(buttonRow);

    formLayout->addStretch();

    auto* demoHint = new QLabel(
        QStringLiteral("演示账号：学生 20250001 / 教师 t01 / 管理员 admin，初始密码 123456"),
        formArea);
    demoHint->setObjectName(QStringLiteral("Hint"));
    demoHint->setWordWrap(true);
    formLayout->addWidget(demoHint);

    root->addWidget(formArea, 1);

    // ---------------- 信号 ----------------
    connect(m_loginButton, &QPushButton::clicked, this, &LoginDialog::onLogin);
    connect(quitButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_userEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLogin);
    connect(m_pwdEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLogin);
    connect(m_showPwd, &QCheckBox::toggled, this, [this](bool on) {
        m_pwdEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });

    m_userEdit->setFocus();
}

void LoginDialog::restoreLastUser() {
    QSettings settings;
    const QString last = settings.value(QStringLiteral("login/lastUser")).toString();
    if (!last.isEmpty()) {
        m_userEdit->setText(last);
        m_pwdEdit->setFocus();
    }
}

void LoginDialog::prefill(const QString& username, const QString& password) {
    m_userEdit->setText(username);
    m_pwdEdit->setText(password);
}

void LoginDialog::showError(const QString& text) {
    m_errorLabel->setText(text);
}

// ============================================================
//  登录：只做“查账号 + 比对密码 + 判断启用状态”
//  更严格的策略（错误次数锁定、密码强度）属于业务层。
// ============================================================
bool LoginDialog::attemptLogin(const QString& username, const QString& password,
                               QString* error) {
    if (username.isEmpty()) {
        if (error) *error = QStringLiteral("请输入账号");
        return false;
    }
    if (password.isEmpty()) {
        if (error) *error = QStringLiteral("请输入密码");
        return false;
    }

    Account* account = m_repo->findAccount(username);
    if (!account || account->password != password) {
        if (error) *error = QStringLiteral("账号或密码错误，请重新输入");
        return false;
    }
    if (!account->enabled) {
        if (error) *error = QStringLiteral("该账号已被禁用，请联系管理员");
        return false;
    }

    m_account = *account;

    // 记录登录日志（TODO(C)：日志体系由业务层统一完善）
    m_repo->log(username, QStringLiteral("登录系统"));

    // 记住上次登录的账号，下次自动填充
    QSettings settings;
    settings.setValue(QStringLiteral("login/lastUser"), username);
    return true;
}

void LoginDialog::onLogin() {
    const QString username = m_userEdit->text().trimmed();
    const QString password = m_pwdEdit->text();

    QString error;
    if (!attemptLogin(username, password, &error)) {
        showError(error);
        if (username.isEmpty()) {
            m_userEdit->setFocus();
        } else {
            m_pwdEdit->clear();
            m_pwdEdit->setFocus();
        }
        return;
    }
    accept();
}
