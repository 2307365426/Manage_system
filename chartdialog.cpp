#include "chartdialog.h"

#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPieSeries>
#include <QPieSlice>
#include <QPushButton>
#include <QTabWidget>
#include <QValueAxis>
#include <QVBoxLayout>

#include "business.h"
#include "repository.h"
#include "uihelpers.h"

namespace {

// 分数段配色（从高到低：绿 → 黄 → 橙 → 红）
const QColor kBandColors[] = {
    QColor("#3aa76d"), QColor("#6fbf73"), QColor("#f0b429"), QColor("#f08a24"),
    QColor("#d64545"),
};

QChart* makeChart(const QString& title) {
    auto* chart = new QChart();
    chart->setTitle(title);
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);
    // 关掉动画：图表在截图中要立刻完整呈现，动画会导致首帧空白
    chart->setAnimationOptions(QChart::NoAnimation);
    chart->setBackgroundRoundness(8);
    return chart;
}

} // namespace

ChartDialog::ChartDialog(Repository* repo, BusinessService* business, const QString& className,
                         QWidget* parent)
    : QDialog(parent), m_repo(repo), m_business(business), m_className(className) {
    setWindowTitle(QStringLiteral("数据可视化统计 — %1").arg(m_className));
    resize(1080, 720);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(12);

    // 顶部：科目选择 + 概览
    auto* head = new QHBoxLayout();
    head->setSpacing(10);
    head->addWidget(ui::hintLabel(QStringLiteral("科目："), this));
    m_subjectCombo = new QComboBox(this);
    for (const Subject& s : m_repo->subjects()) m_subjectCombo->addItem(s.name);
    head->addWidget(m_subjectCombo);
    head->addStretch();
    m_summary = ui::hintLabel(QString(), this);
    m_summary->setWordWrap(false);
    head->addWidget(m_summary);
    root->addLayout(head);

    // 标签页：饼图 / 柱状图 / 各科平均分
    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildPieChart(), QStringLiteral("成绩分布饼图"));
    tabs->addTab(buildBandChart(), QStringLiteral("分数段柱状图"));
    tabs->addTab(buildCourseChart(), QStringLiteral("各科平均分"));
    root->addWidget(tabs, 1);

    QObject::connect(m_subjectCombo, &QComboBox::currentTextChanged, this,
                     [this](const QString&) { rebuildCharts(); });

    rebuildCharts();
}

QWidget* ChartDialog::buildPieChart() {
    m_pieHost = new QWidget(this);
    auto* layout = new QVBoxLayout(m_pieHost);
    layout->setContentsMargins(6, 6, 6, 6);
    return m_pieHost;
}

QWidget* ChartDialog::buildBandChart() {
    m_bandHost = new QWidget(this);
    auto* layout = new QVBoxLayout(m_bandHost);
    layout->setContentsMargins(6, 6, 6, 6);
    return m_bandHost;
}

QWidget* ChartDialog::buildCourseChart() {
    m_courseHost = new QWidget(this);
    auto* layout = new QVBoxLayout(m_courseHost);
    layout->setContentsMargins(6, 6, 6, 6);
    return m_courseHost;
}

void ChartDialog::rebuildCharts() {
    if (!m_business) return;
    const QString subject = m_subjectCombo->currentText();

    // ---------- 概览 ----------
    const ClassSummary summary = m_business->classSummary(m_className);
    m_summary->setText(
        QStringLiteral("班级 %1 人　·　平均分 %2　·　及格率 %3%")
            .arg(summary.studentCount)
            .arg(QString::number(summary.classAverage, 'f', 2))
            .arg(QString::number(summary.overallPassRate, 'f', 1)));

    // ==================== 饼图：该科分数段占比 ====================
    {
        auto* layout = qobject_cast<QVBoxLayout*>(m_pieHost->layout());
        while (QLayoutItem* item = layout->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }

        const QVector<ScoreBand> bands = m_business->scoreBands(m_className, subject);
        auto* chart = makeChart(QStringLiteral("%1 成绩分布").arg(subject));

        auto* series = new QPieSeries();
        series->setHoleSize(0.32);
        int total = 0;
        for (const ScoreBand& band : bands) {
            if (band.count <= 0) continue;
            total += band.count;
        }

        if (total == 0) {
            chart->setTitle(QStringLiteral("%1 暂无成绩数据").arg(subject));
        } else {
            for (int i = 0; i < bands.size(); ++i) {
                const ScoreBand& band = bands.at(i);
                if (band.count <= 0) continue;
                auto* slice = series->append(
                    QStringLiteral("%1 分（%2 人）").arg(band.label).arg(band.count), band.count);
                slice->setColor(kBandColors[i % 5]);
                slice->setBorderColor(Qt::white);
                slice->setBorderWidth(2);
                slice->setLabelVisible(true);
                slice->setLabelPosition(QPieSlice::LabelOutside);
                // 占比过小的标签会重叠，低于 8% 的隐藏标签（图例里仍能看）
                if (100.0 * band.count / total < 8.0) slice->setLabelVisible(false);
            }
            chart->addSeries(series);
            chart->legend()->setVisible(true);
        }

        auto* view = new QChartView(chart, m_pieHost);
        view->setRenderHint(QPainter::Antialiasing);
        layout->addWidget(view, 1);
    }

    // ==================== 柱状图：分数段人数 ====================
    {
        auto* layout = qobject_cast<QVBoxLayout*>(m_bandHost->layout());
        while (QLayoutItem* item = layout->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }

        const QVector<ScoreBand> bands = m_business->scoreBands(m_className, subject);
        auto* chart = makeChart(QStringLiteral("%1 各分数段人数").arg(subject));

        auto* set = new QBarSet(QStringLiteral("人数"));
        QStringList categories;
        int maxCount = 1;
        for (const ScoreBand& band : bands) {
            *set << band.count;
            categories << band.label;
            maxCount = std::max(maxCount, band.count);
        }
        set->setColor(QColor("#2f6fed"));

        auto* series = new QBarSeries();
        series->append(set);
        series->setLabelsVisible(true);
        series->setLabelsPosition(QAbstractBarSeries::LabelsOutsideEnd);
        chart->addSeries(series);

        auto* axisX = new QBarCategoryAxis();
        axisX->append(categories);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);

        auto* axisY = new QValueAxis();
        axisY->setRange(0, maxCount + 1);
        axisY->setLabelFormat("%d");
        axisY->setTitleText(QStringLiteral("人数"));
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);

        chart->legend()->setVisible(false);

        auto* view = new QChartView(chart, m_bandHost);
        view->setRenderHint(QPainter::Antialiasing);
        layout->addWidget(view, 1);
    }

    // ==================== 柱状图：各科平均分 ====================
    {
        auto* layout = qobject_cast<QVBoxLayout*>(m_courseHost->layout());
        while (QLayoutItem* item = layout->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }

        auto* chart = makeChart(QStringLiteral("%1 各科平均分").arg(m_className));

        auto* set = new QBarSet(QStringLiteral("平均分"));
        QStringList categories;
        double maxValue = 100.0;
        for (const CourseStat& stat : m_business->courseStats(m_className)) {
            *set << stat.average;
            categories << stat.subject;
            maxValue = std::max(maxValue, stat.fullScore);
        }
        set->setColor(QColor("#6d4df2"));

        auto* series = new QBarSeries();
        series->append(set);
        series->setLabelsVisible(true);
        series->setLabelsPosition(QAbstractBarSeries::LabelsOutsideEnd);
        chart->addSeries(series);

        auto* axisX = new QBarCategoryAxis();
        axisX->append(categories);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);

        auto* axisY = new QValueAxis();
        axisY->setRange(0, maxValue);
        axisY->setLabelFormat("%.0f");
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);

        chart->legend()->setVisible(false);

        auto* view = new QChartView(chart, m_courseHost);
        view->setRenderHint(QPainter::Antialiasing);
        layout->addWidget(view, 1);
    }
}
