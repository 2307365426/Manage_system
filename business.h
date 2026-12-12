#ifndef BUSINESS_H
#define BUSINESS_H

// ============================================================
//  C 同学负责的业务层：BusinessService
//  职责：成绩校验、排名、班级统计、绩点、分数段筛选、导入明细报告。
//  只读 A 的 Repository，不碰界面、不碰文件细节。
//  B 的界面层通过本类拿到业务结果，再负责显示。
// ============================================================

#include <QString>
#include <QStringList>
#include <QVector>

#include <map>
#include <vector>

#include "model.h"

class Repository;

// 排名表里的一行
struct RankRow {
    QString studentId;
    QString name;
    QString className;
    double total = 0.0;        // 总分
    double average = 0.0;      // 平均分
    double gpa = 0.0;          // 绩点（5 分制）
    int rank = 0;              // 在本次排名范围内名次（并列同名次）
};

// 班级单科统计
struct CourseStat {
    QString subject;
    double fullScore = 100.0;
    int total = 0;             // 已录入人数
    int missing = 0;           // 未录入人数
    double average = 0.0;
    double maxScore = 0.0;
    double minScore = 0.0;
    int passCount = 0;         // 及格人数
    int failCount = 0;         // 不及格人数
    double passRate = 0.0;     // 及格率 0~100
};

// 班级整体统计汇总
struct ClassSummary {
    QString className;
    int studentCount = 0;      // 班级人数
    double classAverage = 0.0; // 全员平均分（所有科目做算术平均）
    double maxTotal = 0.0;     // 班级最高总分
    double minTotal = 0.0;     // 班级最低总分
    int totalPass = 0;         // 全部科目及格的人数
    int totalFail = 0;         // 存在不及格科目的人数
    double overallPassRate = 0.0;
    QVector<CourseStat> courses;
};

// 分数段统计
struct ScoreBand {
    QString label;             // 如 "90-100"
    double low = 0.0;
    double high = 0.0;
    int count = 0;             // 落在该段的人数
};

// 导入结果明细（逐行报告）
struct ImportReport {
    bool opened = false;       // 文件是否成功打开
    int total = 0;             // 数据行总数
    int success = 0;           // 成功写入条数
    int failed = 0;            // 失败条数
    int skipped = 0;           // 跳过条数（如学生不存在）
    QStringList errors;        // 逐行错误说明，最多保留 200 条

    QString summary() const;
};

class BusinessService {
public:
    explicit BusinessService(Repository& repo);

    // ==================== 成绩校验 ====================
    // 校验学生、科目是否存在，以及分数是否在 [0, 科目满分] 之间。
    // 通过返回 true；不通过时 error 写入原因。
    bool validateScore(const QString& studentId, const QString& subject, double value,
                       QString* error) const;

    // ==================== 排名 ====================
    // 班级排名：byAverage 为 true 按平均分排，否则按总分排。
    // 返回按名次升序排列的行（第 0 位是第一名）。
    QVector<RankRow> rankOfClass(const QString& className, bool byAverage = false) const;

    // 某位学生在班级中的名次（总分 / 平均分）。找不到返回 0。
    int rankOfStudent(const QString& studentId, bool byAverage = false) const;

    // 某位学生在指定科目的班级名次（同分并列）。科目没有成绩返回 0。
    int subjectRankOfStudent(const QString& studentId, const QString& subject) const;

    // 某一科目的排名表（按分数降序）
    QVector<RankRow> rankOfSubject(const QString& className, const QString& subject) const;

    // ==================== 统计 ====================
    QVector<CourseStat> courseStats(const QString& className) const;
    ClassSummary classSummary(const QString& className) const;
    QVector<ScoreBand> scoreBands(const QString& className, const QString& subject) const;

    // ==================== 绩点 ====================
    // 单科绩点（5 分制）：按“得分率”折算——
    //   得分率 >= 90% → 4.0~5.0 线性；>= 60% → 2.0~4.0 线性；< 60% → 0
    double courseGpa(double score, double fullScore) const;
    // 加权平均绩点（按满分加权）
    double gpaOf(const QString& studentId) const;

    // ==================== 分数段筛选（自定义需求）====================
    // 返回指定班级、指定科目分数落在 [low, high] 的学生列表
    std::vector<Student> studentsInScoreRange(const QString& className, const QString& subject,
                                              double low, double high) const;

    // ==================== 导入 ====================
    // 解析文本文件（CSV 或 TXT，逗号分隔）并逐行校验后写入。
    // 文件格式：学号,科目,成绩
    ImportReport importScores(const QString& filePath);

private:
    Repository& m_repo;

    RankRow buildRankRow(const Student& student, bool byAverage) const;
};

#endif // BUSINESS_H
