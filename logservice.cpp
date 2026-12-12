#include "logservice.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringConverter>
#include <QTextStream>

#include <algorithm>

#include "repository.h"

namespace {

// TXT 导出统一带 UTF-8 BOM，Windows 记事本打开不乱码
const char kBom[] = "\xEF\xBB\xBF";

// 极简路径拼接：QDir / QFileInfo 在这类纯路径操作上足够，
// 但导出目录不存在时需要逐级创建，所以单独封装。
bool ensureParentDir(const QString& filePath) {
    const QFileInfo info(filePath);
    const QDir parent = info.absoluteDir();
    if (parent.exists()) return true;
    return parent.mkpath(QStringLiteral("."));
}

} // namespace

LogService::LogService(Repository& repo) : m_repo(repo) {}

// ==================== 记录 ====================
void LogService::record(const QString& user, const QString& category, const QString& detail) {
    m_repo.log(user, QStringLiteral("【%1】%2").arg(category, detail));
}

void LogService::recordLogin(const QString& user) {
    record(user, QStringLiteral("登录"), QStringLiteral("成功登录系统"));
}

void LogService::recordLogout(const QString& user) {
    record(user, QStringLiteral("退出"), QStringLiteral("退出登录"));
}

void LogService::recordPasswordChange(const QString& user) {
    record(user, QStringLiteral("安全"), QStringLiteral("修改个人登录密码"));
}

// ==================== 检索 ====================
std::vector<LogRecord> LogService::search(const QString& user, const QString& keyword,
                                          const QString& fromTime,
                                          const QString& toTime) const {
    std::vector<LogRecord> out;
    const auto& all = m_repo.logs();
    for (const LogRecord& r : all) {
        if (!user.isEmpty() && r.user != user) continue;
        if (!keyword.isEmpty() && !r.action.contains(keyword, Qt::CaseInsensitive)) continue;
        if (!fromTime.isEmpty() && r.time < fromTime) continue;
        if (!toTime.isEmpty() && r.time > toTime) continue;
        out.push_back(r);
    }
    // 最新在前
    std::reverse(out.begin(), out.end());
    return out;
}

QStringList LogService::operators() const {
    QSet<QString> set;
    for (const LogRecord& r : m_repo.logs()) set.insert(r.user);
    QStringList list = set.values();
    list.sort();
    return list;
}

// ==================== 导出 ====================
bool LogService::exportTo(const QString& filePath, const std::vector<LogRecord>& records,
                          QString* error) const {
    if (!ensureParentDir(filePath)) {
        if (error) *error = QStringLiteral("无法创建导出目录：%1").arg(filePath);
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("无法写入文件：%1").arg(filePath);
        return false;
    }
    file.write(kBom);

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);

    stream << "========================================\n";
    stream << "          系统操作日志\n";
    stream << "========================================\n";
    stream << QStringLiteral("导出时间：%1\n")
                  .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    stream << QStringLiteral("日志条数：%1\n\n").arg(records.size());
    stream << QStringLiteral("%1%2%3\n")
                  .arg(QStringLiteral("时间").leftJustified(22, QChar(' ')))
                  .arg(QStringLiteral("操作者").leftJustified(16, QChar(' ')))
                  .arg(QStringLiteral("操作内容"));

    // 导出按时间正序，便于阅读
    for (auto it = records.rbegin(); it != records.rend(); ++it) {
        stream << QStringLiteral("%1%2%3\n")
                      .arg(it->time.leftJustified(22, QChar(' ')))
                      .arg(it->user.leftJustified(16, QChar(' ')))
                      .arg(it->action);
    }
    file.close();
    return true;
}

// ==================== 清空 ====================
bool LogService::canClear(const Account& account) const {
    return account.role == Role::Admin;
}

bool LogService::clearAll(const Account& account, QString* error) {
    if (!canClear(account)) {
        if (error) *error = QStringLiteral("只有超级管理员可以清空日志");
        return false;
    }
    m_repo.clearLogs();
    ++m_clearCount;
    // 清空动作本身必须留痕
    record(account.username, QStringLiteral("审计"),
           QStringLiteral("清空全部操作日志（第 %1 次）").arg(m_clearCount));
    return true;
}

bool LogService::clearBefore(const Account& account, const QString& beforeTime,
                             QString* error) {
    if (!canClear(account)) {
        if (error) *error = QStringLiteral("只有超级管理员可以清理日志");
        return false;
    }
    const int removed = m_repo.clearLogsBefore(beforeTime);
    record(account.username, QStringLiteral("审计"),
           QStringLiteral("清理 %1 之前的日志 %2 条").arg(beforeTime).arg(removed));
    return removed >= 0;
}

int LogService::count() const {
    return static_cast<int>(m_repo.logs().size());
}
