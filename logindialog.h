#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

// ============================================================
//  B 同学：登录窗口
//  职责：收集账号密码 → 调 A 的 Repository 校验 → 通过后把
//        Account 交给主窗口，由主窗口按角色决定显示哪套界面。
//  不写任何业务规则（密码策略、锁定策略等属于业务层）。
// ============================================================

#include <QDialog>

#include "model.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class Repository;

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(Repository* repo, QWidget* parent = nullptr);

    // 登录成功后拿到当前账号
    const Account& account() const { return m_account; }

    // 供界面截图/演示用：预填账号密码
    void prefill(const QString& username, const QString& password = QString());

    // 校验账号密码（不依赖控件内容，便于自动测试 / 复用）
    // 成功时写入 m_account 并返回 true；失败时把原因写进 error
    bool attemptLogin(const QString& username, const QString& password, QString* error);

private slots:
    void onLogin();

private:
    void buildUi();
    void showError(const QString& text);
    void restoreLastUser();

    Repository* m_repo = nullptr;
    Account m_account;

    QLineEdit* m_userEdit = nullptr;
    QLineEdit* m_pwdEdit = nullptr;
    QCheckBox* m_showPwd = nullptr;
    QLabel* m_errorLabel = nullptr;
    QPushButton* m_loginButton = nullptr;
};

#endif // LOGINDIALOG_H
