#include "business.h"

#include <QFile>
#include <QStringConverter>
#include <QTextStream>

#include <algorithm>
#include <cmath>

#include "repository.h"

// ============================================================
//  CSV / 文本解析工具（与数据层保持一致的行为）
// ============================================================
namespace {

QStringList splitCsv(const QString& line) {
    QStringList out;
    QString cur;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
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

// 读入外部文件：去 BOM；UTF-8 解码失败按本地编码（Excel 常见）
QStringList readLinesAuto(const QString& filePath) {
    QStringList out;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return out;
    QByteArray bytes = f.readAll();
    f.close();

    if (bytes.size() >= 3 &&
        static_cast<uchar>(bytes[0]) == 0xEF && static_cast<uchar>(bytes[1]) == 0xBB &&
        static_cast<uchar>(bytes[2]) == 0xBF) {
        bytes.remove(0, 3);
    }

    QString text = QString::fromUtf8(bytes);
    if (text.contains(QChar(0xFFFD))) text = QString::fromLocal8Bit(bytes);
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);

    const QStringList raw = text.split('\n');
    for (QString line : raw) {
        if (line.endsWith('\r')) line.chop(1);
        out << line;
    }
    return out;
}

double roundTo(double v, int digits) {
    const double factor = std::pow(10.0, digits);
    return std::round(v * factor) / factor;
}

// 及格线：满分的 60%
double passLine(double fullScore) {
    return fullScore * 0.6;
}

} // namespace

QString ImportReport::summary() const {
    if (!opened) return QStringLiteral("文件无法打开或为空");
    QString text = QStringLiteral("共 %1 条，成功 %2 条，失败 %3 条，跳过 %4 条")
                       .arg(total).arg(success).arg(failed).arg(skipped);
    if (!errors.isEmpty()) {
        text += QStringLiteral("\n\n");
        const int show = std::min<int>(errors.size(), 20);
        for (int i = 0; i < show; ++i) text += errors.at(i) + QStringLiteral("\n");
        if (errors.size() > show) {
            text += QStringLiteral("…… 另有 %1 条错误未显示").arg(errors.size() - show);
        }
    }
    return text;
}

// ============================================================
BusinessService::BusinessService(Repository& repo) : m_repo(repo) {}

// ==================== 成绩校验 ====================
bool BusinessService::validateScore(const QString& studentId, const QString& subject,
                                    double value, QString* error) const {
    const Student* student = const_cast<Repository&>(m_repo).findStudent(studentId);
    if (!student) {
        if (error) *error = QStringLiteral("学生不存在：%1").arg(studentId);
        return false;
    }
    const Subject* subj = const_cast<Repository&>(m_repo).findSubject(subject);
    if (!subj) {
        if (error) *error = QStringLiteral("科目不存在：%1").arg(subject);
        return false;
    }
    if (std::isnan(value) || std::isinf(value)) {
        if (error) *error = QStringLiteral("成绩不是有效数字");
        return false;
    }
    if (value < 0.0 || value > subj->fullScore) {
        if (error) {
            *error = QStringLiteral("成绩必须在 0 ~ %1 之间，当前为 %2")
                         .arg(QString::number(subj->fullScore, 'f', 0),
                              QString::number(value, 'f', 1));
        }
        return false;
    }
    return true;
}

// ==================== 排名 ====================
RankRow BusinessService::buildRankRow(const Student& student, bool byAverage) const {
    RankRow row;
    row.studentId = student.id;
    row.name = student.name;
    row.className = student.className;

    const std::map<QString, double> scores = m_repo.scoresOf(student.id);
    for (const Subject& subject : m_repo.subjects()) {
        auto it = scores.find(subject.name);
        if (it != scores.end()) row.total += it->second;
    }
    // 平均分按已录入科目数计算
    const int count = static_cast<int>(scores.size());
    row.average = count > 0 ? row.total / count : 0.0;
    row.gpa = gpaOf(student.id);
    Q_UNUSED(byAverage);
    return row;
}

// 名次采用“同分并列”规则：分数相同的行共享同一个名次，
// 下一个不同分数的名次跳过并列数（1, 2, 2, 4 ...）。
QVector<RankRow> BusinessService::rankOfClass(const QString& className, bool byAverage) const {
    QVector<RankRow> rows;
    for (const Student& s : m_repo.studentsOfClass(className)) {
        rows << buildRankRow(s, byAverage);
    }

    std::sort(rows.begin(), rows.end(), [byAverage](const RankRow& a, const RankRow& b) {
        const double va = byAverage ? a.average : a.total;
        const double vb = byAverage ? b.average : b.total;
        if (std::fabs(va - vb) > 1e-6) return va > vb;
        return a.studentId < b.studentId;   // 同分时按学号稳定排序
    });

    for (int i = 0; i < rows.size(); ++i) {
        if (i == 0) {
            rows[i].rank = 1;
            continue;
        }
        const double prev = byAverage ? rows.at(i - 1).average : rows.at(i - 1).total;
        const double cur = byAverage ? rows.at(i).average : rows.at(i).total;
        rows[i].rank = (std::fabs(cur - prev) <= 1e-6) ? rows.at(i - 1).rank : i + 1;
    }
    return rows;
}

int BusinessService::rankOfStudent(const QString& studentId, bool byAverage) const {
    const Student* student = m_repo.findStudent(studentId);
    if (!student) return 0;
    for (const RankRow& row : rankOfClass(student->className, byAverage)) {
        if (row.studentId == studentId) return row.rank;
    }
    return 0;
}

QVector<RankRow> BusinessService::rankOfSubject(const QString& className,
                                                const QString& subject) const {
    QVector<RankRow> rows;
    for (const Student& s : m_repo.studentsOfClass(className)) {
        RankRow row;
        row.studentId = s.id;
        row.name = s.name;
        row.className = s.className;
        const std::map<QString, double> scores = m_repo.scoresOf(s.id);
        auto it = scores.find(subject);
        if (it == scores.end()) continue;   // 没成绩的不参与单科排名
        row.total = it->second;
        row.average = it->second;
        rows << row;
    }

    std::sort(rows.begin(), rows.end(), [](const RankRow& a, const RankRow& b) {
        if (std::fabs(a.total - b.total) > 1e-6) return a.total > b.total;
        return a.studentId < b.studentId;
    });
    for (int i = 0; i < rows.size(); ++i) {
        if (i == 0) { rows[i].rank = 1; continue; }
        rows[i].rank = (std::fabs(rows.at(i).total - rows.at(i - 1).total) <= 1e-6)
                           ? rows.at(i - 1).rank
                           : i + 1;
    }
    return rows;
}

int BusinessService::subjectRankOfStudent(const QString& studentId,
                                          const QString& subject) const {
    const Student* student = m_repo.findStudent(studentId);
    if (!student) return 0;
    for (const RankRow& row : rankOfSubject(student->className, subject)) {
        if (row.studentId == studentId) return row.rank;
    }
    return 0;
}

// ==================== 统计 ====================
QVector<CourseStat> BusinessService::courseStats(const QString& className) const {
    const std::vector<Student> students = m_repo.studentsOfClass(className);

    QVector<CourseStat> out;
    for (const Subject& subject : m_repo.subjects()) {
        CourseStat stat;
        stat.subject = subject.name;
        stat.fullScore = subject.fullScore;

        const double line = passLine(subject.fullScore);
        double sum = 0.0;
        bool first = true;

        for (const Student& s : students) {
            const std::map<QString, double> scores = m_repo.scoresOf(s.id);
            auto it = scores.find(subject.name);
            if (it == scores.end()) { ++stat.missing; continue; }

            const double v = it->second;
            ++stat.total;
            sum += v;
            if (first) { stat.maxScore = v; stat.minScore = v; first = false; }
            else {
                stat.maxScore = std::max(stat.maxScore, v);
                stat.minScore = std::min(stat.minScore, v);
            }
            if (v >= line) ++stat.passCount;
            else ++stat.failCount;
        }

        stat.average = stat.total > 0 ? sum / stat.total : 0.0;
        stat.passRate = stat.total > 0 ? 100.0 * stat.passCount / stat.total : 0.0;
        out << stat;
    }
    return out;
}

ClassSummary BusinessService::classSummary(const QString& className) const {
    ClassSummary summary;
    summary.className = className;

    const std::vector<Student> students = m_repo.studentsOfClass(className);
    summary.studentCount = static_cast<int>(students.size());
    summary.courses = courseStats(className);

    // 各科平均分再做一次算术平均，得到班级平均分
    if (!summary.courses.isEmpty()) {
        double sum = 0.0;
        int valid = 0;
        for (const CourseStat& c : summary.courses) {
            if (c.total > 0) { sum += c.average; ++valid; }
        }
        summary.classAverage = valid > 0 ? sum / valid : 0.0;
    }

    // 最高 / 最低总分，以及“全科及格”人数
    bool first = true;
    for (const Student& s : students) {
        double total = 0.0;
        bool allPass = true;
        bool hasAny = false;

        const std::map<QString, double> scores = m_repo.scoresOf(s.id);
        for (const Subject& subject : m_repo.subjects()) {
            auto it = scores.find(subject.name);
            if (it == scores.end()) continue;
            hasAny = true;
            total += it->second;
            if (it->second < passLine(subject.fullScore)) allPass = false;
        }

        if (first) { summary.maxTotal = total; summary.minTotal = total; first = false; }
        else {
            summary.maxTotal = std::max(summary.maxTotal, total);
            summary.minTotal = std::min(summary.minTotal, total);
        }

        if (!hasAny) continue;
        if (allPass) ++summary.totalPass;
        else ++summary.totalFail;
    }

    const int counted = summary.totalPass + summary.totalFail;
    summary.overallPassRate = counted > 0 ? 100.0 * summary.totalPass / counted : 0.0;
    return summary;
}

// 分数段：按“得分率”切五段，适配满分不是 100 的科目
QVector<ScoreBand> BusinessService::scoreBands(const QString& className,
                                               const QString& subject) const {
    const Subject* subj = m_repo.findSubject(subject);
    const double full = subj ? subj->fullScore : 100.0;

    QVector<ScoreBand> bands;
    // 区间按“左闭右开”定义，最高一段包含满分
    const double cuts[5][2] = {
        {0.9, 1.0},    // 90% ~ 满分
        {0.8, 0.9},    // 80% ~ 90%
        {0.7, 0.8},    // 70% ~ 80%
        {0.6, 0.7},    // 60% ~ 70%
        {0.0, 0.6},    // 60% 以下
    };
    for (int i = 0; i < 5; ++i) {
        ScoreBand band;
        band.low = cuts[i][0] * full;
        band.high = cuts[i][1] * full;
        // 标签用实际分数，避免“90-100”却显示 80% 以上数据
        band.label = QStringLiteral("%1-%2")
                         .arg(QString::number(band.low, 'f', 0),
                              QString::number(band.high, 'f', 0));
        bands << band;
    }

    for (const Student& s : m_repo.studentsOfClass(className)) {
        const std::map<QString, double> scores = m_repo.scoresOf(s.id);
        auto it = scores.find(subject);
        if (it == scores.end()) continue;

        const double v = it->second;
        for (int i = 0; i < bands.size(); ++i) {
            const bool isTop = (i == 0);
            const ScoreBand& band = bands.at(i);
            const bool hit = isTop ? (v >= band.low - 1e-6 && v <= band.high + 1e-6)
                                   : (v >= band.low - 1e-6 && v < band.high - 1e-6);
            if (hit) {
                ++bands[i].count;
                break;
            }
        }
    }
    return bands;
}

// ==================== 绩点 ====================
double BusinessService::courseGpa(double score, double fullScore) const {
    if (fullScore <= 0.0) return 0.0;
    const double rate = score / fullScore;   // 得分率

    if (rate < 0.6) return 0.0;                              // 不及格
    if (rate >= 0.9) return roundTo(4.0 + (rate - 0.9) / 0.1, 1);   // 90%~100% → 4.0~5.0
    return roundTo(2.0 + (rate - 0.6) / 0.3 * 2.0, 1);       // 60%~90% → 2.0~4.0
}

double BusinessService::gpaOf(const QString& studentId) const {
    const std::map<QString, double> scores = m_repo.scoresOf(studentId);
    double weightedSum = 0.0;
    double weightSum = 0.0;

    for (const Subject& subject : m_repo.subjects()) {
        auto it = scores.find(subject.name);
        if (it == scores.end()) continue;
        weightedSum += courseGpa(it->second, subject.fullScore) * subject.fullScore;
        weightSum += subject.fullScore;
    }
    return weightSum > 0.0 ? roundTo(weightedSum / weightSum, 2) : 0.0;
}

// ==================== 分数段筛选 ====================
std::vector<Student> BusinessService::studentsInScoreRange(const QString& className,
                                                           const QString& subject,
                                                           double low, double high) const {
    if (low > high) std::swap(low, high);

    std::vector<Student> out;
    for (const Student& s : m_repo.studentsOfClass(className)) {
        const std::map<QString, double> scores = m_repo.scoresOf(s.id);
        auto it = scores.find(subject);
        if (it == scores.end()) continue;
        if (it->second >= low - 1e-6 && it->second <= high + 1e-6) out.push_back(s);
    }
    return out;
}

// ==================== 导入 ====================
// 逐行解析、逐行校验，最后给出“成功 / 失败 / 跳过 + 逐行错误”的报告。
ImportReport BusinessService::importScores(const QString& filePath) {
    ImportReport report;

    const QStringList lines = readLinesAuto(filePath);
    if (lines.isEmpty()) return report;
    report.opened = true;

    // 跳过表头
    int start = 0;
    if (!lines.isEmpty() &&
        (lines.at(0).contains(QStringLiteral("学号")) ||
         lines.at(0).contains(QStringLiteral("studentId"), Qt::CaseInsensitive))) {
        start = 1;
    }

    const bool oldAutoSave = m_repo.autoSave();
    m_repo.setAutoSave(false);

    for (int i = start; i < lines.size(); ++i) {
        const QString raw = lines.at(i);
        if (raw.trimmed().isEmpty()) continue;
        ++report.total;

        const QStringList fields = splitCsv(raw);
        if (fields.size() < 3) {
            ++report.failed;
            if (report.errors.size() < 200) {
                report.errors << QStringLiteral("第 %1 行【格式错误】应为 学号,科目,成绩：%2")
                                     .arg(i + 1).arg(raw.trimmed());
            }
            continue;
        }

        const QString studentId = fields.at(0).trimmed();
        const QString subject = fields.at(1).trimmed();
        const QString valueText = fields.at(2).trimmed();

        if (!m_repo.findStudent(studentId)) {
            ++report.skipped;
            if (report.errors.size() < 200) {
                report.errors << QStringLiteral("第 %1 行【跳过】学生不存在：%2").arg(i + 1).arg(studentId);
            }
            continue;
        }

        bool ok = false;
        const double value = valueText.toDouble(&ok);
        QString error;
        if (!ok) {
            ++report.failed;
            if (report.errors.size() < 200) {
                report.errors << QStringLiteral("第 %1 行【失败】成绩不是数字：%2").arg(i + 1).arg(valueText);
            }
            continue;
        }
        if (!validateScore(studentId, subject, value, &error)) {
            ++report.failed;
            if (report.errors.size() < 200) {
                report.errors << QStringLiteral("第 %1 行【失败】%2").arg(i + 1).arg(error);
            }
            continue;
        }

        if (!m_repo.setScore(studentId, subject, value)) {
            ++report.failed;
            if (report.errors.size() < 200) {
                report.errors << QStringLiteral("第 %1 行【失败】写入失败").arg(i + 1);
            }
            continue;
        }
        ++report.success;
    }

    m_repo.setAutoSave(oldAutoSave);
    m_repo.saveAll();
    return report;
}
