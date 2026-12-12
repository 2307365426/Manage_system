#ifndef CHARTDIALOG_H
#define CHARTDIALOG_H

// ============================================================
//  C 同学：数据可视化统计分析
//  用 Qt Charts 绘制班级成绩分布饼图 + 分数段柱状图，
//  另附各科平均分柱状图。数据全部来自 BusinessService。
// ============================================================

#include <QDialog>

class QComboBox;
class QWidget;
class QLabel;
class Repository;
class BusinessService;

class ChartDialog : public QDialog {
    Q_OBJECT
public:
    ChartDialog(Repository* repo, BusinessService* business, const QString& className,
                QWidget* parent = nullptr);

private:
    void rebuildCharts();
    QWidget* buildPieChart();
    QWidget* buildBandChart();
    QWidget* buildCourseChart();

    Repository* m_repo = nullptr;
    BusinessService* m_business = nullptr;
    QString m_className;

    QComboBox* m_subjectCombo = nullptr;
    QLabel* m_summary = nullptr;

    QWidget* m_pieHost = nullptr;
    QWidget* m_bandHost = nullptr;
    QWidget* m_courseHost = nullptr;
};

#endif // CHARTDIALOG_H
