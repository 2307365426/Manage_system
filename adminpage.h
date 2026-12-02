#ifndef ADMINPAGE_H
#define ADMINPAGE_H

// ============================================================
//  B 同学：超级管理员主界面
//  五个标签页：账号管理 / 学生管理 / 班级与科目 / 操作日志 / 数据与备份
//  全部通过 A 的 Repository 接口读写；权限策略与统计由 C 的业务层负责。
// ============================================================

#include <QWidget>

#include "model.h"

class QLabel;
class QTableWidget;
class Repository;

class AdminPage : public QWidget {
    Q_OBJECT
public:
    AdminPage(Repository* repo, const Account& account, QWidget* parent = nullptr);

    void refresh();

private:
    // ---- 构建 ----
    void buildUi();
    QWidget* buildAccountTab();
    QWidget* buildStudentTab();
    QWidget* buildClassSubjectTab();
    QWidget* buildLogTab();
    QWidget* buildDataTab();

    // ---- 刷新 ----
    void reloadAccounts();
    void reloadStudents();
    void reloadClasses();
    void reloadSubjects();
    void reloadLogs();
    void updateDataInfo();

    // ---- 账号 ----
    void addAccount();
    void removeAccount();
    void toggleAccount();
    void resetPassword();
    void changeRole();

    // ---- 账号：批量操作（超级管理员全局账号管理）----
    void reloadAccountSummary();
    QList<Account> checkedAccounts() const;          // 按勾选框取当前要操作的账号
    QList<Account> selectedAccounts() const;         // 按表格选中行取账号（多选）
    QStringList targetUsernames();                   // 统一入口：优先勾选，其次选中行
    void bulkAddAccounts();                          // 批量新增（按学生/教师档案一键建号）
    void bulkRemoveAccounts();                       // 批量删除
    void bulkDisableAccounts();                      // 批量禁用
    void bulkEnableAccounts();                       // 批量启用
    void bulkResetPasswords();                       // 批量重置
    void resetAllPasswords();                        // 全部初始化密码

    // ---- 学生 ----
    void addStudent();
    void editStudent();
    void removeStudent();

    // ---- 班级 / 科目 ----
    void addClass();
    void removeClass();
    void addSubject();
    void removeSubject();

    // ---- 数据 ----
    void backup();
    void restore();
    void importStudents();
    void importScores();
    void exportStudents();
    void exportScores();

    Repository* m_repo = nullptr;
    Account m_account;

    QTableWidget* m_accountTable = nullptr;
    QTableWidget* m_studentTable = nullptr;
    QTableWidget* m_classTable = nullptr;
    QTableWidget* m_subjectTable = nullptr;
    QTableWidget* m_logTable = nullptr;
    QLabel* m_dataInfo = nullptr;
    QLabel* m_accountSummary = nullptr;              // 账号页顶部：共 N 个 / 已勾选 N 个
};

#endif // ADMINPAGE_H
