#ifndef STUDENTPAGE_H
#define STUDENTPAGE_H

// ============================================================
//  B + C：学生端主界面
//  内容：个人信息（只读） + 本人各科成绩表 + 学业统计（绩点/排名） + 导出报表
//  数据来源：Repository（A） + BusinessService（C）
// ============================================================

#include <QWidget>

#include "model.h"

class QLabel;
class QTableWidget;
class QTabWidget;
class Repository;
class BusinessService;

class StudentPage : public QWidget {
    Q_OBJECT
public:
    StudentPage(Repository* repo, BusinessService* business, const Account& account,
                QWidget* parent = nullptr);

    void refresh();

private:
    void buildUi();
    QWidget* buildScoreTab();
    QWidget* buildRankTab();
    void loadProfile();
    void loadScores();
    void loadRanking();
    void exportReport();

    Repository* m_repo = nullptr;
    BusinessService* m_business = nullptr;
    Account m_account;
    QString m_studentId;

    QList<QLabel*> m_infoValues;     // 学号/姓名/性别/年级/班级/联系方式
    QTableWidget* m_scoreTable = nullptr;
    QLabel* m_summary = nullptr;
    QLabel* m_gpaLabel = nullptr;    // 绩点 / 总分排名 / 平均分排名

    QTabWidget* m_tabs = nullptr;
    QTableWidget* m_rankTable = nullptr;   // 班级总分排名
    QTableWidget* m_subjectRankTable = nullptr;  // 我各科的名次
};

#endif // STUDENTPAGE_H
