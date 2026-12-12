#ifndef LOGSERVICE_H
#define LOGSERVICE_H

// ============================================================
//  C 同学：全流程操作日志追溯系统
//  在 A 的 Repository::log（只负责追加写盘）之上，补充：
//    - 统一的日志级别与动作分类
//    - 按操作者 / 时间段 / 关键字检索
//    - 导出为 TXT（带 BOM）
//    - 权限化清空（只有超级管理员可用）
//    - 清空操作本身也会留下一条“日志清空”记录，避免审计断档
// ============================================================

#include <QString>
#include <QStringList>

#include <vector>

#include "model.h"

class Repository;

class LogService {
public:
    // 日志动作分类（写进日志的“操作内容”里，便于检索）
    static QString actionLogin() { return QStringLiteral("登录"); }
    static QString actionLogout() { return QStringLiteral("退出"); }
    static QString actionPasswordChange() { return QStringLiteral("修改密码"); }
    static QString actionCrud() { return QStringLiteral("数据操作"); }
    static QString actionExport() { return QStringLiteral("导出"); }
    static QString actionImport() { return QStringLiteral("导入"); }
    static QString actionQuery() { return QStringLiteral("查询"); }
    static QString actionClear() { return QStringLiteral("清空日志"); }

    explicit LogService(Repository& repo);

    // ---- 记录 ----
    // 统一入口：自动补上分类前缀，例如「【导出】导出排名表 xxx.txt」
    void record(const QString& user, const QString& category, const QString& detail);
    void recordLogin(const QString& user);
    void recordLogout(const QString& user);
    void recordPasswordChange(const QString& user);

    // ---- 检索 ----
    // 任一条件为空表示不限制；结果按时间倒序（最新在前）
    std::vector<LogRecord> search(const QString& user = QString(),
                                  const QString& keyword = QString(),
                                  const QString& fromTime = QString(),
                                  const QString& toTime = QString()) const;

    // 所有出现过的操作者（用于下拉筛选）
    QStringList operators() const;

    // ---- 导出 ----
    bool exportTo(const QString& filePath, const std::vector<LogRecord>& records,
                  QString* error = nullptr) const;

    // ---- 清空 ----
    // 只有 Role::Admin 能清空；清空后写入一条“日志已清空”记录
    bool canClear(const Account& account) const;
    bool clearAll(const Account& account, QString* error = nullptr);
    // 按时间段清理（例如只清 30 天前的旧日志）
    bool clearBefore(const Account& account, const QString& beforeTime, QString* error = nullptr);

    int count() const;

private:
    Repository& m_repo;
    int m_clearCount = 0;   // 本次会话清空次数，用于生成记录
};

#endif // LOGSERVICE_H
