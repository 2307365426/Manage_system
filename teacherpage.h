#ifndef TEACHERPAGE_H
#define TEACHERPAGE_H

// ============================================================
//  B 同学：教师（班主任）端主界面
//  布局：左侧本班学生列表（含模糊检索），右侧选中学生的成绩详情，
//        底部是批量导入导出入口。
//  权限范围：只能看/改自己所辖班级（班级来自 Teacher::className）。
//  成绩合法性校验、排名统计属于C的业务层，界面只调用 A 的存取接口。
// ============================================================

#include <QWidget>

#include "model.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Repository;

class TeacherPage : public QWidget {
    Q_OBJECT
public:
    TeacherPage(Repository* repo, const Account& account, QWidget* parent = nullptr);

    void refresh();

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

    QString currentStudentId() const;

    Repository* m_repo = nullptr;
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
