#include "repository.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QStringConverter>
#include <QDateTime>
#include <QFileInfo>
#include <QStringList>
#include <algorithm>

// ---------------- CSV 小工具 ----------------
static QString csvEscape(const QString& s) {
    if (s.contains(',') || s.contains('"') || s.contains('\n') || s.contains('\r')) {
        QString t = s;
        t.replace("\"", "\"\"");
        return "\"" + t + "\"";
    }
    return s;
}

static QString csvLine(const QStringList& fields) {
    QStringList out;
    for (const QString& f : fields) out << csvEscape(f);
    return out.join(',');
}

static QStringList csvSplit(const QString& line) {
    QStringList out;
    QString cur;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        QChar ch = line.at(i);
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line.at(i + 1) == '"') { cur += '"'; ++i; }
                else inQuotes = false;
            } else {
                cur += ch;
            }
        } else {
            if (ch == '"') inQuotes = true;
            else if (ch == ',') { out << cur; cur.clear(); }
            else cur += ch;
        }
    }
    out << cur;
    return out;
}

static bool writeLines(const QString& path, const QStringList& lines) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    for (const QString& l : lines) ts << l << "\n";
    f.close();
    return true;
}

static QStringList readLines(const QString& path) {
    QStringList out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return out;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    while (!ts.atEnd()) out << ts.readLine();
    f.close();
    return out;
}

// 读取外部导入文件：自动去 BOM；UTF-8 解码失败则按系统本地编码（Excel 中文 CSV 常见）
static QStringList readLinesAuto(const QString& filePath) {
    QStringList out;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return out;
    QByteArray bytes = f.readAll();
    f.close();
    if (bytes.size() >= 3 &&
        (uchar)bytes[0] == 0xEF && (uchar)bytes[1] == 0xBB && (uchar)bytes[2] == 0xBF)
        bytes.remove(0, 3);

    QString text = QString::fromUtf8(bytes);
    if (text.contains(QChar(0xFFFD)))
        text = QString::fromLocal8Bit(bytes);
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);

    QStringList raw = text.split('\n');
    for (QString line : raw) {
        if (line.endsWith('\r')) line.chop(1);
        out << line;
    }
    while (!out.isEmpty() && out.last().isEmpty()) out.removeLast();
    return out;
}

// 写带 BOM 的 UTF-8 CSV，Excel 直接打开中文不乱码
static bool writeCsvBom(const QString& filePath, const QStringList& lines) {
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    ts << QChar(0xFEFF);
    for (const QString& l : lines) ts << l << "\n";
    f.close();
    return true;
}

// ---------------- 构造与路径 ----------------
Repository::Repository(const QString& dataDir) {
    if (dataDir.isEmpty()) {
        QDir d(QCoreApplication::applicationDirPath());
        if (!d.exists("data")) d.mkpath("data");
        m_dir = d.absoluteFilePath("data");
    } else {
        QDir d(dataDir);
        if (!d.exists()) d.mkpath(".");
        m_dir = d.absolutePath();
    }
}

QString Repository::path(const QString& file) const {
    return m_dir + "/" + file;
}

void Repository::maybeSave() {
    if (m_autoSave) saveAll();
}

// ---------------- 加载 / 保存 ----------------
bool Repository::loadAll() {
    loadStudents();
    loadTeachers();
    loadClasses();

    // 兼容旧数据：学生缺“年级”时，从所属班级补齐
    for (Student& s : m_students) {
        if (s.grade.isEmpty()) {
            for (const ClassRoom& c : m_classes) {
                if (c.name == s.className) { s.grade = c.grade; break; }
            }
        }
    }

    loadSubjects();
    loadScores();
    loadAccounts();
    loadLogs();
    return true;
}

bool Repository::saveAll() {
    bool ok = true;
    ok = saveStudents() && ok;
    ok = saveTeachers() && ok;
    ok = saveClasses() && ok;
    ok = saveSubjects() && ok;
    ok = saveScores() && ok;
    ok = saveAccounts() && ok;
    return ok;
}

// ---------------- 学生 ----------------
void Repository::loadStudents() {
    m_students.clear();
    QStringList lines = readLines(path("students.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 5) continue;
        Student s;
        s.id = f[0]; s.name = f[1]; s.gender = f[2];
        if (f.size() >= 6) {
            s.grade = f[3]; s.className = f[4]; s.phone = f[5];
        } else {
            s.grade = QString(); s.className = f[3]; s.phone = f[4];
        }
        m_students.push_back(s);
    }
}

bool Repository::saveStudents() {
    QStringList lines;
    lines << "id,name,gender,grade,className,phone";
    for (const Student& s : m_students)
        lines << csvLine({s.id, s.name, s.gender, s.grade, s.className, s.phone});
    return writeLines(path("students.csv"), lines);
}

bool Repository::addStudent(const Student& s) {
    if (s.id.trimmed().isEmpty() || findStudent(s.id)) return false;
    m_students.push_back(s);
    maybeSave();
    return true;
}

bool Repository::updateStudent(const Student& s) {
    for (Student& x : m_students) {
        if (x.id == s.id) { x = s; maybeSave(); return true; }
    }
    return false;
}

bool Repository::removeStudent(const QString& id) {
    for (auto it = m_students.begin(); it != m_students.end(); ++it) {
        if (it->id == id) {
            m_students.erase(it);
            m_scores.erase(id);
            for (auto a = m_accounts.begin(); a != m_accounts.end(); ) {
                if (a->linkId == id) a = m_accounts.erase(a);
                else ++a;
            }
            maybeSave();
            return true;
        }
    }
    return false;
}

Student* Repository::findStudent(const QString& id) {
    for (Student& s : m_students)
        if (s.id == id) return &s;
    return nullptr;
}

std::vector<Student> Repository::studentsOfClass(const QString& className) const {
    std::vector<Student> out;
    for (const Student& s : m_students)
        if (s.className == className) out.push_back(s);
    return out;
}

// ---------------- 教师 ----------------
void Repository::loadTeachers() {
    m_teachers.clear();
    QStringList lines = readLines(path("teachers.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 3) continue;
        Teacher t;
        t.id = f[0]; t.name = f[1]; t.className = f[2];
        m_teachers.push_back(t);
    }
}

bool Repository::saveTeachers() {
    QStringList lines;
    lines << "id,name,className";
    for (const Teacher& t : m_teachers)
        lines << csvLine({t.id, t.name, t.className});
    return writeLines(path("teachers.csv"), lines);
}

bool Repository::addTeacher(const Teacher& t) {
    if (t.id.trimmed().isEmpty() || findTeacher(t.id)) return false;
    m_teachers.push_back(t);
    maybeSave();
    return true;
}

bool Repository::updateTeacher(const Teacher& t) {
    for (Teacher& x : m_teachers)
        if (x.id == t.id) { x = t; maybeSave(); return true; }
    return false;
}

bool Repository::removeTeacher(const QString& id) {
    for (auto it = m_teachers.begin(); it != m_teachers.end(); ++it) {
        if (it->id == id) {
            m_teachers.erase(it);
            for (auto a = m_accounts.begin(); a != m_accounts.end(); ) {
                if (a->linkId == id) a = m_accounts.erase(a);
                else ++a;
            }
            maybeSave();
            return true;
        }
    }
    return false;
}

Teacher* Repository::findTeacher(const QString& id) {
    for (Teacher& t : m_teachers)
        if (t.id == id) return &t;
    return nullptr;
}

// ---------------- 班级 ----------------
void Repository::loadClasses() {
    m_classes.clear();
    QStringList lines = readLines(path("classes.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 2) continue;
        ClassRoom c;
        c.name = f[0]; c.grade = f[1];
        m_classes.push_back(c);
    }
}

bool Repository::saveClasses() {
    QStringList lines;
    lines << "name,grade";
    for (const ClassRoom& c : m_classes)
        lines << csvLine({c.name, c.grade});
    return writeLines(path("classes.csv"), lines);
}

bool Repository::addClass(const ClassRoom& c) {
    if (c.name.trimmed().isEmpty()) return false;
    for (const ClassRoom& x : m_classes)
        if (x.name == c.name) return false;
    m_classes.push_back(c);
    maybeSave();
    return true;
}

bool Repository::removeClass(const QString& name) {
    for (auto it = m_classes.begin(); it != m_classes.end(); ++it) {
        if (it->name == name) { m_classes.erase(it); maybeSave(); return true; }
    }
    return false;
}

// ---------------- 科目 ----------------
void Repository::loadSubjects() {
    m_subjects.clear();
    QStringList lines = readLines(path("subjects.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 2) continue;
        Subject s;
        s.name = f[0];
        bool ok = false;
        double v = f[1].toDouble(&ok);
        s.fullScore = ok ? v : 100.0;
        m_subjects.push_back(s);
    }
}

bool Repository::saveSubjects() {
    QStringList lines;
    lines << "name,fullScore";
    for (const Subject& s : m_subjects)
        lines << csvLine({s.name, QString::number(s.fullScore, 'f', 1)});
    return writeLines(path("subjects.csv"), lines);
}

bool Repository::addSubject(const Subject& s) {
    if (s.name.trimmed().isEmpty() || findSubject(s.name)) return false;
    m_subjects.push_back(s);
    maybeSave();
    return true;
}

bool Repository::removeSubject(const QString& name) {
    for (auto it = m_subjects.begin(); it != m_subjects.end(); ++it) {
        if (it->name == name) {
            m_subjects.erase(it);
            for (auto& p : m_scores) p.second.erase(name);
            maybeSave();
            return true;
        }
    }
    return false;
}

Subject* Repository::findSubject(const QString& name) {
    for (Subject& s : m_subjects)
        if (s.name == name) return &s;
    return nullptr;
}

// ---------------- 成绩 ----------------
void Repository::loadScores() {
    m_scores.clear();
    QStringList lines = readLines(path("scores.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 3) continue;
        bool ok = false;
        double v = f[2].toDouble(&ok);
        if (ok) m_scores[f[0]][f[1]] = v;
    }
}

bool Repository::saveScores() {
    QStringList lines;
    lines << "studentId,subject,value";
    for (const auto& p : m_scores)
        for (const auto& kv : p.second)
            lines << csvLine({p.first, kv.first, QString::number(kv.second, 'f', 1)});
    return writeLines(path("scores.csv"), lines);
}

bool Repository::setScore(const QString& studentId, const QString& subject, double value) {
    if (!findStudent(studentId) || !findSubject(subject)) return false;
    m_scores[studentId][subject] = value;
    maybeSave();
    return true;
}

bool Repository::getScore(const QString& studentId, const QString& subject, double& out) const {
    auto it = m_scores.find(studentId);
    if (it == m_scores.end()) return false;
    auto jt = it->second.find(subject);
    if (jt == it->second.end()) return false;
    out = jt->second;
    return true;
}

bool Repository::removeScore(const QString& studentId, const QString& subject) {
    auto it = m_scores.find(studentId);
    if (it == m_scores.end()) return false;
    if (it->second.erase(subject) == 0) return false;
    maybeSave();
    return true;
}

std::map<QString, double> Repository::scoresOf(const QString& studentId) const {
    auto it = m_scores.find(studentId);
    if (it == m_scores.end()) return {};
    return it->second;
}

// ---------------- 账号 ----------------
void Repository::loadAccounts() {
    m_accounts.clear();
    QStringList lines = readLines(path("accounts.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 5) continue;
        Account a;
        a.username = f[0];
        int r = f[1].toInt();
        a.role = (r == 1) ? Role::Teacher : (r == 2 ? Role::Admin : Role::Student);
        a.password = f[2];
        a.enabled = (f[3] == "1");
        a.linkId = f[4];
        m_accounts.push_back(a);
    }
}

bool Repository::saveAccounts() {
    QStringList lines;
    lines << "username,role,password,enabled,linkId";
    for (const Account& a : m_accounts)
        lines << csvLine({a.username, QString::number(int(a.role)), a.password,
                          a.enabled ? "1" : "0", a.linkId});
    return writeLines(path("accounts.csv"), lines);
}

bool Repository::addAccount(const Account& a) {
    if (a.username.trimmed().isEmpty() || findAccount(a.username)) return false;
    m_accounts.push_back(a);
    maybeSave();
    return true;
}

bool Repository::removeAccount(const QString& username) {
    for (auto it = m_accounts.begin(); it != m_accounts.end(); ++it) {
        if (it->username == username) { m_accounts.erase(it); maybeSave(); return true; }
    }
    return false;
}

Account* Repository::findAccount(const QString& username) {
    for (Account& a : m_accounts)
        if (a.username == username) return &a;
    return nullptr;
}

bool Repository::setPassword(const QString& username, const QString& pwd) {
    Account* a = findAccount(username);
    if (!a) return false;
    a->password = pwd;
    maybeSave();
    return true;
}

bool Repository::setEnabled(const QString& username, bool enabled) {
    Account* a = findAccount(username);
    if (!a) return false;
    a->enabled = enabled;
    maybeSave();
    return true;
}

// ---------------- 批量账号操作 ----------------
// 逐个调用已在内存里改，最后统一写一次盘，避免 N 次文件 IO。
int Repository::addAccounts(const std::vector<Account>& list) {
    int added = 0;
    for (const Account& a : list) {
        if (a.username.trimmed().isEmpty() || findAccount(a.username)) continue;
        m_accounts.push_back(a);
        ++added;
    }
    if (added > 0 && m_autoSave) saveAccountsNow();
    return added;
}

int Repository::removeAccounts(const QStringList& usernames) {
    int removed = 0;
    for (const QString& name : usernames) {
        for (auto it = m_accounts.begin(); it != m_accounts.end(); ++it) {
            if (it->username == name) {
                m_accounts.erase(it);
                ++removed;
                break;
            }
        }
    }
    if (removed > 0 && m_autoSave) saveAccountsNow();
    return removed;
}

int Repository::setEnabledBatch(const QStringList& usernames, bool enabled) {
    int changed = 0;
    for (const QString& name : usernames) {
        if (Account* a = findAccount(name)) {
            a->enabled = enabled;
            ++changed;
        }
    }
    if (changed > 0 && m_autoSave) saveAccountsNow();
    return changed;
}

int Repository::resetPasswords(const QStringList& usernames, const QString& newPassword) {
    int changed = 0;
    for (const QString& name : usernames) {
        if (Account* a = findAccount(name)) {
            a->password = newPassword;
            ++changed;
        }
    }
    if (changed > 0 && m_autoSave) saveAccountsNow();
    return changed;
}

int Repository::resetAllPasswords(const QString& newPassword) {
    for (Account& a : m_accounts) a.password = newPassword;
    if (!m_accounts.empty() && m_autoSave) saveAccountsNow();
    return static_cast<int>(m_accounts.size());
}

void Repository::saveAccountsNow() {
    saveAccounts();
}

// ---------------- 日志 ----------------
void Repository::loadLogs() {
    m_logs.clear();
    QStringList lines = readLines(path("logs.csv"));
    for (int i = 1; i < lines.size(); ++i) {
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 3) continue;
        LogRecord r;
        r.time = f[0]; r.user = f[1]; r.action = f[2];
        m_logs.push_back(r);
    }
}

void Repository::log(const QString& user, const QString& action) {
    LogRecord r;
    r.time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    r.user = user;
    r.action = action;
    m_logs.push_back(r);

    QFile f(path("logs.csv"));
    bool isNew = !f.exists();
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        if (isNew) ts << "time,user,action\n";
        ts << csvLine({r.time, r.user, r.action}) << "\n";
        f.close();
    }
}

// ---------------- 示例数据 ----------------
void Repository::seedIfEmpty() {
    if (!m_students.empty()) return;

    ClassRoom c; c.name = "软件2501"; c.grade = "2025";
    m_classes.push_back(c);

    for (const QString& n : QStringList{"语文", "数学", "英语", "物理", "化学"}) {
        Subject s; s.name = n; s.fullScore = 100.0; m_subjects.push_back(s);
    }

    struct Row { QString id, name, gender, phone; };
    std::vector<Row> rows = {
        {"20250001", "张三",   "男", "13800000001"},
        {"20250002", "李四",   "男", "13800000002"},
        {"20250003", "王五",   "女", "13800000003"},
        {"20250004", "赵六",   "女", "13800000004"},
        {"20250005", "孙七",   "男", "13800000005"},
        {"20250006", "周八",   "女", "13800000006"}
    };
    std::vector<std::vector<double>> sc = {
        {88, 92, 85, 76, 81},
        {79, 68, 90, 72, 65},
        {95, 89, 92, 88, 90},
        {62, 58, 70, 55, 66},
        {85, 82, 78, 80, 84},
        {71, 75, 66, 69, 73}
    };

    for (int i = 0; i < (int)rows.size(); ++i) {
        Student s;
        s.id = rows[i].id; s.name = rows[i].name; s.gender = rows[i].gender;
        s.grade = "2025"; s.className = "软件2501"; s.phone = rows[i].phone;
        m_students.push_back(s);

        Account a;
        a.username = s.id; a.role = Role::Student; a.password = "123456"; a.linkId = s.id;
        m_accounts.push_back(a);

        for (int j = 0; j < (int)m_subjects.size(); ++j)
            m_scores[s.id][m_subjects[j].name] = sc[i][j];
    }

    Teacher t; t.id = "t01"; t.name = "王老师"; t.className = "软件2501";
    m_teachers.push_back(t);

    Account admin; admin.username = "admin"; admin.role = Role::Admin;
    admin.password = "123456"; admin.linkId = "";
    m_accounts.push_back(admin);

    Account tea; tea.username = "t01"; tea.role = Role::Teacher;
    tea.password = "123456"; tea.linkId = "t01";
    m_accounts.push_back(tea);

    saveAll();
}

// ==================== 补充查询接口 ====================
Teacher* Repository::teacherOfClass(const QString& className) {
    for (Teacher& t : m_teachers)
        if (t.className == className) return &t;
    return nullptr;
}

ClassRoom* Repository::findClass(const QString& name) {
    for (ClassRoom& c : m_classes)
        if (c.name == name) return &c;
    return nullptr;
}

std::map<QString, std::map<QString, double>>
Repository::scoresOfClass(const QString& className) const {
    std::map<QString, std::map<QString, double>> out;
    for (const Student& s : m_students) {
        if (s.className != className) continue;
        auto it = m_scores.find(s.id);
        if (it != m_scores.end()) out[s.id] = it->second;
        else out[s.id] = {};
    }
    return out;
}

std::vector<Student> Repository::studentsByScoreRange(const QString& subject,
                                                       double minValue, double maxValue) const {
    std::vector<Student> out;
    if (minValue > maxValue) std::swap(minValue, maxValue);
    for (const Student& s : m_students) {
        auto it = m_scores.find(s.id);
        if (it == m_scores.end()) continue;
        auto jt = it->second.find(subject);
        if (jt == it->second.end()) continue;
        if (jt->second >= minValue && jt->second <= maxValue) out.push_back(s);
    }
    return out;
}

bool Repository::setRole(const QString& username, Role role) {
    Account* a = findAccount(username);
    if (!a) return false;
    a->role = role;
    maybeSave();
    return true;
}

std::vector<LogRecord> Repository::logsOf(const QString& user) const {
    std::vector<LogRecord> out;
    for (const LogRecord& r : m_logs)
        if (r.user == user) out.push_back(r);
    return out;
}

std::vector<LogRecord> Repository::logsBetween(const QString& fromTime,
                                                const QString& toTime) const {
    std::vector<LogRecord> out;
    for (const LogRecord& r : m_logs)
        if (r.time >= fromTime && r.time <= toTime) out.push_back(r);
    return out;
}

// ==================== 批量导入 / 导出 / 备份 ====================
bool Repository::importStudentsCsv(const QString& filePath, QString* errMsg) {
    QStringList lines = readLinesAuto(filePath);
    if (lines.isEmpty()) {
        if (errMsg) *errMsg = "文件为空或无法读取";
        return false;
    }
    int start = 0;
    if (lines[0].contains("id") || lines[0].contains("学号")) start = 1;

    bool oldAuto = m_autoSave;
    setAutoSave(false);
    int added = 0, skipped = 0;
    for (int i = start; i < lines.size(); ++i) {
        if (lines[i].trimmed().isEmpty()) continue;
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 5) { ++skipped; continue; }

        Student s;
        s.id = f[0].trimmed();
        s.name = f[1].trimmed();
        s.gender = f[2].trimmed();
        if (f.size() >= 6) {
            s.grade = f[3].trimmed();
            s.className = f[4].trimmed();
            s.phone = f[5].trimmed();
        } else {
            s.className = f[3].trimmed();
            s.phone = f[4].trimmed();
        }
        if (s.id.isEmpty() || s.name.isEmpty()) { ++skipped; continue; }
        if (addStudent(s)) ++added;
        else ++skipped;
    }
    setAutoSave(oldAuto);
    saveAll();

    if (errMsg) *errMsg = QString("导入完成：新增 %1 条，跳过 %2 条").arg(added).arg(skipped);
    return true;
}

bool Repository::importScoresCsv(const QString& filePath, QString* errMsg) {
    QStringList lines = readLinesAuto(filePath);
    if (lines.isEmpty()) {
        if (errMsg) *errMsg = "文件为空或无法读取";
        return false;
    }
    int start = 0;
    if (lines[0].contains("studentId") || lines[0].contains("学号")) start = 1;

    bool oldAuto = m_autoSave;
    setAutoSave(false);
    int okCount = 0, badCount = 0;
    for (int i = start; i < lines.size(); ++i) {
        if (lines[i].trimmed().isEmpty()) continue;
        QStringList f = csvSplit(lines[i]);
        if (f.size() < 3) { ++badCount; continue; }

        QString sid = f[0].trimmed();
        QString subj = f[1].trimmed();
        bool ok = false;
        double v = f[2].trimmed().toDouble(&ok);
        if (!ok || !findStudent(sid) || !findSubject(subj)) { ++badCount; continue; }

        m_scores[sid][subj] = v;
        ++okCount;
    }
    setAutoSave(oldAuto);
    saveAll();

    if (errMsg) *errMsg = QString("成绩导入完成：成功 %1 条，失败 %2 条").arg(okCount).arg(badCount);
    return true;
}

// ==================== 日志维护（供 C 的日志体系使用）====================
void Repository::clearLogs() {
    m_logs.clear();
    // 直接用空表格覆盖 logs.csv（表头由 log() 在文件不存在时补写）
    QFile f(path("logs.csv"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        ts << "time,user,action\n";
        f.close();
    }
}

int Repository::clearLogsBefore(const QString& beforeTime) {
    const int before = static_cast<int>(m_logs.size());
    std::vector<LogRecord> kept;
    kept.reserve(m_logs.size());
    for (const LogRecord& r : m_logs) {
        if (r.time >= beforeTime) kept.push_back(r);
    }
    m_logs = kept;

    QStringList lines;
    lines << "time,user,action";
    for (const LogRecord& r : m_logs) lines << csvLine({r.time, r.user, r.action});
    writeLines(path("logs.csv"), lines);

    return before - static_cast<int>(m_logs.size());
}

bool Repository::exportStudentsCsv(const QString& filePath, const QString& className,
                                    QString* errMsg) {
    QDir dir = QFileInfo(filePath).absoluteDir();
    if (!dir.exists()) dir.mkpath(".");

    QStringList lines;
    lines << "学号,姓名,性别,年级,班级,联系方式";
    int count = 0;
    for (const Student& s : m_students) {
        if (!className.isEmpty() && s.className != className) continue;
        lines << csvLine({s.id, s.name, s.gender, s.grade, s.className, s.phone});
        ++count;
    }
    if (!writeCsvBom(filePath, lines)) {
        if (errMsg) *errMsg = "无法写入文件：" + filePath;
        return false;
    }
    if (errMsg) *errMsg = QString("已导出 %1 条学生记录").arg(count);
    return true;
}

bool Repository::exportScoresCsv(const QString& filePath, const QString& className,
                                  QString* errMsg) {
    QDir dir = QFileInfo(filePath).absoluteDir();
    if (!dir.exists()) dir.mkpath(".");

    QStringList lines;
    lines << "学号,姓名,科目,成绩";
    int count = 0;
    for (const Student& s : m_students) {
        if (!className.isEmpty() && s.className != className) continue;
        auto it = m_scores.find(s.id);
        if (it == m_scores.end()) continue;
        for (const auto& kv : it->second) {
            lines << csvLine({s.id, s.name, kv.first, QString::number(kv.second, 'f', 1)});
            ++count;
        }
    }
    if (!writeCsvBom(filePath, lines)) {
        if (errMsg) *errMsg = "无法写入文件：" + filePath;
        return false;
    }
    if (errMsg) *errMsg = QString("已导出 %1 条成绩记录").arg(count);
    return true;
}

bool Repository::backupTo(const QString& dir, QString* errMsg) {
    QDir target(dir);
    if (!target.exists() && !target.mkpath(".")) {
        if (errMsg) *errMsg = "无法创建备份目录：" + dir;
        return false;
    }
    QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QDir backupDir(target.absoluteFilePath("backup_" + stamp));
    if (!backupDir.exists() && !backupDir.mkpath(".")) {
        if (errMsg) *errMsg = "无法创建备份子目录";
        return false;
    }

    QStringList files = {"students.csv", "teachers.csv", "classes.csv", "subjects.csv",
                         "scores.csv", "accounts.csv", "logs.csv"};
    for (const QString& fn : files) {
        QString src = path(fn);
        if (!QFile::exists(src)) continue;
        QString dst = backupDir.absoluteFilePath(fn);
        if (!QFile::copy(src, dst)) {
            if (errMsg) *errMsg = "复制失败：" + fn;
            return false;
        }
    }
    if (errMsg) *errMsg = "备份完成：" + backupDir.absolutePath();
    return true;
}

bool Repository::restoreFrom(const QString& dir, QString* errMsg) {
    QDir src(dir);
    if (!src.exists()) {
        if (errMsg) *errMsg = "备份目录不存在：" + dir;
        return false;
    }
    QStringList files = {"students.csv", "teachers.csv", "classes.csv", "subjects.csv",
                         "scores.csv", "accounts.csv", "logs.csv"};
    int restored = 0;
    for (const QString& fn : files) {
        QString s = src.absoluteFilePath(fn);
        if (!QFile::exists(s)) continue;
        QString d = path(fn);
        if (QFile::exists(d)) QFile::remove(d);
        if (!QFile::copy(s, d)) {
            if (errMsg) *errMsg = "还原失败：" + fn;
            return false;
        }
        ++restored;
    }
    loadAll();
    if (errMsg) *errMsg = QString("还原完成，共 %1 个文件").arg(restored);
    return true;
}
