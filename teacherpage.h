#ifndef TEACHERPAGE_H
#define TEACHERPAGE_H

// ============================================================
//  B + C：教师（班主任）端主界面
//  布局：左侧本班学生列表（含模糊检索），右侧选中学生的成绩详情，
//        底部是批量导入导出 / 排名统计 / 分数段筛选入口。
//  权限范围：只能看/改自己所辖班级（班级来自 Teacher::className）。
//  成绩校验、排名统计由 C 的 BusinessService 提供。
// ============================================================

#include <QWidget>

#include "model.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Repository;
class BusinessService;

class TeacherPage : public QWidget {
    Q_OBJECT
public:
    TeacherPage(Repository* repo, BusinessService* business, const Account& account,
                QWidget* parent = nullptr);

    void refresh();

    // 供主窗口调用：当前班级（没绑定班级时为空）
    QString className() const { return m_className; }

private slots:
    void onSearchChanged();
    void onEditScore();
    void onEditStudent();

private:
    void buildUi();
    void reloadStudents();
    void onSelectionChanged();
    void loadScoreDetail(const QString& studentId);
    void importScores();
    void exportScores();
    void exportStudents();
    void showRankAndStatistics();
    void exportRankSheet();
    void exportStatisticsSheet();
    void showScoreRangeFilter();

    QString currentStudentId() const;

    Repository* m_repo = nullptr;
    BusinessService* m_business = nullptr;
    Account m_account;
    QString m_teacherId;
    QString m_className;

    QLabel* m_classInfo = nullptr;
    QLineEdit* m_search = nullptr;
    QTableWidget* m_studentTable = nullptr;
    QTableWidget* m_scoreTable = nullptr;
    QLabel* m_detailTitle = nullptr;
    QPushButton* m_editScore = nullptr;
    QPushButton* m_editStudent = nullptr;
};

#endif // TEACHERPAGE_H
