#ifndef REPOSITORY_H
#define REPOSITORY_H

// ============================================================
//  A 同学负责的数据层：Repository
//  职责：只做“数据存取 + 增删改查”，不做界面、不做校验统计。
//  B（界面）、C（业务）都只调用本类，不碰 CSV 细节。
// ============================================================

#include <QString>
#include <vector>
#include <map>

#include "model.h"

class Repository {
public:
    // dataDir 为空时默认使用 程序目录/data
    explicit Repository(const QString& dataDir = QString());

    QString dataDir() const { return m_dir; }

    // 自动保存开关：默认开启，每次修改后立即写盘；
    // C 做批量导入时可先 setAutoSave(false)，最后统一 saveAll()。
    void setAutoSave(bool on) { m_autoSave = on; }
    bool autoSave() const { return m_autoSave; }

    bool loadAll();       // 读取全部 CSV
    bool saveAll();       // 写回全部 CSV
    void seedIfEmpty();   // 首次运行写入示例数据

    // ==================== 学生 ====================
    bool addStudent(const Student& s);          // 学号重复返回 false
    bool updateStudent(const Student& s);       // 按学号覆盖，不存在返回 false
    bool removeStudent(const QString& id);      // 同时删除其成绩与关联账号
    Student* findStudent(const QString& id);    // 未找到返回 nullptr
    const std::vector<Student>& students() const { return m_students; }
    std::vector<Student> studentsOfClass(const QString& className) const;

    // 按某科分数段筛选学生（含边界）——对应“筛选特定分数段”需求
    std::vector<Student> studentsByScoreRange(const QString& subject,
                                              double minValue, double maxValue) const;

    // ==================== 教师 ====================
    bool addTeacher(const Teacher& t);
    bool updateTeacher(const Teacher& t);
    bool removeTeacher(const QString& id);
    Teacher* findTeacher(const QString& id);
    Teacher* teacherOfClass(const QString& className);   // 班级对应班主任
    const std::vector<Teacher>& teachers() const { return m_teachers; }

    // ==================== 班级 ====================
    bool addClass(const ClassRoom& c);          // 班级名重复返回 false
    bool removeClass(const QString& name);
    ClassRoom* findClass(const QString& name);
    const std::vector<ClassRoom>& classes() const { return m_classes; }

    // ==================== 科目 ====================
    bool addSubject(const Subject& s);          // 科目名重复返回 false
    bool removeSubject(const QString& name);    // 同时删除该科所有成绩
    Subject* findSubject(const QString& name);
    const std::vector<Subject>& subjects() const { return m_subjects; }

    // ==================== 成绩 ====================
    // 注意：0~100 的合法性校验由 C（业务层）负责，本层只负责存取。
    bool setScore(const QString& studentId, const QString& subject, double value);
    bool getScore(const QString& studentId, const QString& subject, double& out) const;
    bool removeScore(const QString& studentId, const QString& subject);
    std::map<QString, double> scoresOf(const QString& studentId) const;

    // 整班成绩（学号 -> 科目 -> 分数），供 C 做统计/排名一次取全
    std::map<QString, std::map<QString, double>> scoresOfClass(const QString& className) const;

    // ==================== 账号 ====================
    bool addAccount(const Account& a);          // 用户名重复返回 false
    bool removeAccount(const QString& username);
    Account* findAccount(const QString& username);
    bool setPassword(const QString& username, const QString& pwd);
    bool setEnabled(const QString& username, bool enabled);
    bool setRole(const QString& username, Role role);   // 对应“权限管控”
    const std::vector<Account>& accounts() const { return m_accounts; }

    // ---- 批量操作（超级管理员“全局账号管理”用）----
    // 返回实际处理成功的数量；用户名重复 / 为空的项跳过
    int addAccounts(const std::vector<Account>& list);
    int removeAccounts(const QStringList& usernames);
    int setEnabledBatch(const QStringList& usernames, bool enabled);
    int resetPasswords(const QStringList& usernames, const QString& newPassword);
    int resetAllPasswords(const QString& newPassword);   // 所有用户统一重置
    void saveAccountsNow();                              // 批量改完统一写盘

    // ==================== 日志 ====================
    void log(const QString& user, const QString& action);   // 追加并写盘
    const std::vector<LogRecord>& logs() const { return m_logs; }
    std::vector<LogRecord> logsOf(const QString& user) const;                 // 按操作者
    std::vector<LogRecord> logsBetween(const QString& fromTime,
                                       const QString& toTime) const;          // 按时间段
    void clearLogs();                                    // 清空全部日志并重写文件
    int clearLogsBefore(const QString& beforeTime);      // 清理某时间之前的日志，返回删除条数

    // ==================== 批量导入 / 导出 / 备份 ====================
    // 导入：外部 CSV（支持 UTF-8 与 Excel 常见的本地编码，自动识别 BOM）
    bool importStudentsCsv(const QString& filePath, QString* errMsg = nullptr);
    bool importScoresCsv(const QString& filePath, QString* errMsg = nullptr);

    // 导出：className 为空表示导出全体；文件带 UTF-8 BOM，Excel 直接打开不乱码
    bool exportStudentsCsv(const QString& filePath, const QString& className = QString(),
                           QString* errMsg = nullptr);
    bool exportScoresCsv(const QString& filePath, const QString& className = QString(),
                         QString* errMsg = nullptr);

    // 备份 / 还原：整个 data 目录复制到指定目录
    bool backupTo(const QString& dir, QString* errMsg = nullptr);
    bool restoreFrom(const QString& dir, QString* errMsg = nullptr);

private:
    QString m_dir;
    bool m_autoSave = true;

    std::vector<Student> m_students;
    std::vector<Teacher> m_teachers;
    std::vector<ClassRoom> m_classes;
    std::vector<Subject> m_subjects;
    std::map<QString, std::map<QString, double>> m_scores;  // 学号 -> 科目 -> 分数
    std::vector<Account> m_accounts;
    std::vector<LogRecord> m_logs;

    void maybeSave();
    QString path(const QString& file) const;

    bool saveStudents();
    bool saveTeachers();
    bool saveClasses();
    bool saveSubjects();
    bool saveScores();
    bool saveAccounts();

    void loadStudents();
    void loadTeachers();
    void loadClasses();
    void loadSubjects();
    void loadScores();
    void loadAccounts();
    void loadLogs();
};

#endif // REPOSITORY_H
