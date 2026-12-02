#ifndef MAINWINDOW_H
#define MAINWINDOW_H

// ============================================================
//  B 同学：主窗口框架 + 角色跳转
//  登录成功后由 main.cpp 创建，按 Account::role 装入不同角色页面：
//      学生 → StudentPage
//      教师 → TeacherPage
//      管理员 → AdminPage
//  点“注销”后返回登录窗口（通过 switchAccountRequested 告知 main）。
// ============================================================

#include <QMainWindow>

#include "model.h"

class QLabel;
class Repository;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Repository* repo, const Account& account, QWidget* parent = nullptr);

    // true 表示用户主动注销，需要重新弹出登录窗口
    bool switchAccountRequested() const { return m_switchAccount; }

    void refreshCurrentPage();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void logout();
    void changePassword();

    Repository* m_repo = nullptr;
    Account m_account;
    bool m_switchAccount = false;

    QWidget* m_page = nullptr;
    QLabel* m_userLabel = nullptr;
};

#endif // MAINWINDOW_H
