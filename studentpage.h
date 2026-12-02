#ifndef STUDENTPAGE_H
#define STUDENTPAGE_H

// ============================================================
//  B 同学：学生端主界面
//  内容：个人信息（只读） + 本人各科成绩表。
//  数据来源：Repository::findStudent / scoresOf / subjects
//  排名、绩点等统计由 C 的业务层提供，界面只预留位置。
// ============================================================

#include <QWidget>

#include "model.h"

class QLabel;
class QTableWidget;
class Repository;

class StudentPage : public QWidget {
    Q_OBJECT
public:
    StudentPage(Repository* repo, const Account& account, QWidget* parent = nullptr);

    void refresh();

private:
    void buildUi();
    void loadProfile();
    void loadScores();

    Repository* m_repo = nullptr;
    Account m_account;
    QString m_studentId;

    QList<QLabel*> m_infoValues;     // 学号/姓名/性别/年级/班级/联系方式
    QTableWidget* m_scoreTable = nullptr;
    QLabel* m_summary = nullptr;
};

#endif // STUDENTPAGE_H
