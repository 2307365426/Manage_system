#include "studentpage.h"

#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "business.h"
#include "repository.h"
#include "uihelpers.h"

StudentPage::StudentPage(Repository* repo, BusinessService* business, const Account& account,
                         QWidget* parent)
    : QWidget(parent), m_repo(repo), m_business(business), m_account(account) {
    m_studentId = account.linkId;
    buildUi();
    refresh();
}

void StudentPage::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(16);

    // ---------------- 个人信息卡 ----------------
    QWidget* infoCard = ui::createCard(this);
    auto* infoLayout = qobject_cast<QVBoxLayout*>(infoCard->layout());

    auto* infoHead = new QHBoxLayout();
    infoHead->addWidget(ui::pageTitle(QStringLiteral("个人信息"), infoCard));
    infoHead->addStretch();
    auto* infoHint = ui::hintLabel(QStringLiteral("由管理员备案，学生仅可查看"), infoCard);
    infoHint->setWordWrap(false);
    infoHead->addWidget(infoHint);
    infoLayout->addLayout(infoHead);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(40);
    grid->setVerticalSpacing(10);
    const QStringList keys = {QStringLiteral("学号"), QStringLiteral("姓名"),
                              QStringLiteral("性别"), QStringLiteral("年级"),
                              QStringLiteral("班级"), QStringLiteral("联系方式")};
    for (int i = 0; i < keys.size(); ++i) {
        const int row = i / 3;
        const int col = (i % 3) * 2;

        auto* key = ui::keyLabel(keys.at(i), infoCard);
        auto* value = ui::valueLabel(QStringLiteral("—"), infoCard);
        grid->addWidget(key, row, col);
        grid->addWidget(value, row, col + 1, Qt::AlignLeft | Qt::AlignVCenter);
        grid->setColumnStretch(col + 1, 1);
        m_infoValues << value;
    }
    infoLayout->addLayout(grid);
    root->addWidget(infoCard);

    // ---------------- 标签页：我的成绩 / 学业排名 ----------------
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildScoreTab(), QStringLiteral("我的成绩"));
    m_tabs->addTab(buildRankTab(), QStringLiteral("学业排名"));
    root->addWidget(m_tabs, 1);
}

QWidget* StudentPage::buildScoreTab() {
    auto* scoreCard = ui::createCard(this);
    auto* scoreLayout = qobject_cast<QVBoxLayout*>(scoreCard->layout());

    auto* scoreHead = new QHBoxLayout();
    scoreHead->addWidget(ui::pageTitle(QStringLiteral("我的成绩"), scoreCard));
    scoreHead->addStretch();

    auto* exportButton = new QPushButton(QStringLiteral("导出成绩报表"), scoreCard);
    exportButton->setCursor(Qt::PointingHandCursor);
    exportButton->setToolTip(QStringLiteral("导出个人成绩、排名与绩点为 TXT 文件"));
    connect(exportButton, &QPushButton::clicked, this, &StudentPage::exportReport);
    scoreHead->addWidget(exportButton);

    auto* refreshButton = new QPushButton(QStringLiteral("刷新"), scoreCard);
    refreshButton->setCursor(Qt::PointingHandCursor);
    connect(refreshButton, &QPushButton::clicked, this, &StudentPage::refresh);
    scoreHead->addWidget(refreshButton);
    scoreLayout->addLayout(scoreHead);

    m_scoreTable = ui::createTable(
        {QStringLiteral("科目"), QStringLiteral("满分"), QStringLiteral("成绩"),
         QStringLiteral("班级名次"), QStringLiteral("状态")},
        scoreCard);
    m_scoreTable->setColumnCount(5);
    m_scoreTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    scoreLayout->addWidget(m_scoreTable, 1);

    m_gpaLabel = ui::valueLabel(QString(), scoreCard);
    scoreLayout->addWidget(m_gpaLabel);

    m_summary = ui::hintLabel(QString(), scoreCard);
    scoreLayout->addWidget(m_summary);

    return scoreCard;
}

QWidget* StudentPage::buildRankTab() {
    auto* card = ui::createCard(this);
    auto* layout = qobject_cast<QVBoxLayout*>(card->layout());

    layout->addWidget(ui::pageTitle(QStringLiteral("班级总分排名"), card));
    m_rankTable = ui::createTable(
        {QStringLiteral("名次"), QStringLiteral("学号"), QStringLiteral("姓名"),
         QStringLiteral("总分"), QStringLiteral("平均分"), QStringLiteral("绩点")},
        card);
    layout->addWidget(m_rankTable, 3);

    layout->addWidget(ui::pageTitle(QStringLiteral("我的单科名次"), card));
    m_subjectRankTable = ui::createTable(
        {QStringLiteral("科目"), QStringLiteral("成绩"), QStringLiteral("班级名次"),
         QStringLiteral("科目最高分")},
        card);
    layout->addWidget(m_subjectRankTable, 2);

    return card;
}

void StudentPage::refresh() {
    loadProfile();
    loadScores();
    loadRanking();
}

void StudentPage::loadProfile() {
    Student* student = m_repo->findStudent(m_studentId);

    const QStringList values = {
        student ? student->id : m_studentId,
        student ? student->name : QStringLiteral("未找到学生档案"),
        student ? student->gender : QStringLiteral("—"),
        student ? student->grade : QStringLiteral("—"),
        student ? student->className : QStringLiteral("—"),
        student ? student->phone : QStringLiteral("—"),
    };
    for (int i = 0; i < m_infoValues.size() && i < values.size(); ++i) {
        m_infoValues.at(i)->setText(values.at(i));
    }
}

void StudentPage::loadScores() {
    ui::clearTable(m_scoreTable);

    const std::map<QString, double> scores = m_repo->scoresOf(m_studentId);

    double total = 0.0;
    int counted = 0;

    for (const Subject& subject : m_repo->subjects()) {
        auto it = scores.find(subject.name);
        const bool has = (it != scores.end());
        const QString value = has ? QString::number(it->second, 'f', 1) : QStringLiteral("未录入");

        // 单科名次由业务层计算；没有成绩则显示 —
        QString rank = QStringLiteral("—");
        if (has && m_business) {
            const int r = m_business->subjectRankOfStudent(m_studentId, subject.name);
            if (r > 0) rank = QStringLiteral("第 %1 名").arg(r);
        }

        QString state = QStringLiteral("—");
        if (has) {
            state = (it->second >= subject.fullScore * 0.6) ? QStringLiteral("已及格")
                                                            : QStringLiteral("未及格");
        }

        ui::appendRow(m_scoreTable,
                      {subject.name, QString::number(subject.fullScore, 'f', 0), value, rank, state},
                      true);

        if (has) {
            total += it->second;
            ++counted;
        }
    }

    const double average = counted > 0 ? total / counted : 0.0;

    if (m_business) {
        const double gpa = m_business->gpaOf(m_studentId);
        const int rankTotal = m_business->rankOfStudent(m_studentId, false);
        const int rankAvg = m_business->rankOfStudent(m_studentId, true);
        m_gpaLabel->setText(
            QStringLiteral("绩点 %1　·　总分排名 第 %2 名　·　平均分排名 第 %3 名")
                .arg(QString::number(gpa, 'f', 2))
                .arg(rankTotal > 0 ? QString::number(rankTotal) : QStringLiteral("—"))
                .arg(rankAvg > 0 ? QString::number(rankAvg) : QStringLiteral("—")));
    }

    m_summary->setText(QStringLiteral("总分 %1      平均分 %2")
                           .arg(QString::number(total, 'f', 1),
                                QString::number(average, 'f', 2)));
}

void StudentPage::loadRanking() {
    ui::clearTable(m_rankTable);
    ui::clearTable(m_subjectRankTable);

    Student* student = m_repo->findStudent(m_studentId);
    if (!student || !m_business) return;

    const QVector<RankRow> ranks = m_business->rankOfClass(student->className, false);
    for (const RankRow& row : ranks) {
        ui::appendRow(m_rankTable,
                      {QString::number(row.rank), row.studentId, row.name,
                       QString::number(row.total, 'f', 1), QString::number(row.average, 'f', 2),
                       QString::number(row.gpa, 'f', 2)},
                      true);
    }

    const std::map<QString, double> scores = m_repo->scoresOf(m_studentId);
    const QVector<CourseStat> stats = m_business->courseStats(student->className);
    for (const Subject& subject : m_repo->subjects()) {
        auto it = scores.find(subject.name);
        const bool has = (it != scores.end());

        double maxScore = 0.0;
        for (const CourseStat& stat : stats) {
            if (stat.subject == subject.name) { maxScore = stat.maxScore; break; }
        }

        QString rank = QStringLiteral("—");
        if (has) {
            const int r = m_business->subjectRankOfStudent(m_studentId, subject.name);
            if (r > 0) rank = QStringLiteral("第 %1 名").arg(r);
        }

        ui::appendRow(m_subjectRankTable,
                      {subject.name,
                       has ? QString::number(it->second, 'f', 1) : QStringLiteral("未录入"), rank,
                       has ? QString::number(maxScore, 'f', 1) : QStringLiteral("—")},
                      true);
    }
}

// 导出个人成绩报表（TXT，带 BOM，Windows 记事本不乱码）
void StudentPage::exportReport() {
    Student* student = m_repo->findStudent(m_studentId);
    const QString name = student ? student->name : m_studentId;
    const QString className = student ? student->className : QStringLiteral("未知班级");

    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出个人成绩报表"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
            QStringLiteral("/个人成绩报表_%1_%2.txt").arg(name, stamp),
        QStringLiteral("TXT 文件 (*.txt)"));
    if (path.isEmpty()) return;

    QStringList lines;
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("           学生个人成绩报表");
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("生成时间：%1")
                 .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    lines << QStringLiteral("学号：%1").arg(m_studentId);
    lines << QStringLiteral("姓名：%1").arg(name);
    lines << QStringLiteral("班级：%1").arg(className);
    lines << QString();

    const std::map<QString, double> scores = m_repo->scoresOf(m_studentId);
    double total = 0.0;
    int counted = 0;

    lines << QStringLiteral("【各科成绩】");
    lines << QStringLiteral("%1%2%3%4%5")
                 .arg(QStringLiteral("科目").leftJustified(12, QChar(' ')))
                 .arg(QStringLiteral("满分").leftJustified(8, QChar(' ')))
                 .arg(QStringLiteral("成绩").leftJustified(8, QChar(' ')))
                 .arg(QStringLiteral("状态").leftJustified(8, QChar(' ')))
                 .arg(QStringLiteral("单科名次"));
    for (const Subject& subject : m_repo->subjects()) {
        auto it = scores.find(subject.name);
        if (it == scores.end()) {
            lines << QStringLiteral("%1%2%3%4%5")
                         .arg(subject.name.leftJustified(12, QChar(' ')))
                         .arg(QString::number(subject.fullScore, 'f', 0).leftJustified(8, QChar(' ')))
                         .arg(QStringLiteral("未录入").leftJustified(8, QChar(' ')))
                         .arg(QStringLiteral("—").leftJustified(8, QChar(' ')))
                         .arg(QStringLiteral("—"));
            continue;
        }
        total += it->second;
        ++counted;
        const QString state = it->second >= subject.fullScore * 0.6 ? QStringLiteral("及格")
                                                                    : QStringLiteral("不及格");
        QString rank = QStringLiteral("—");
        if (m_business) {
            const int r = m_business->subjectRankOfStudent(m_studentId, subject.name);
            if (r > 0) rank = QStringLiteral("第 %1 名").arg(r);
        }
        lines << QStringLiteral("%1%2%3%4%5")
                     .arg(subject.name.leftJustified(12, QChar(' ')))
                     .arg(QString::number(subject.fullScore, 'f', 0).leftJustified(8, QChar(' ')))
                     .arg(QString::number(it->second, 'f', 1).leftJustified(8, QChar(' ')))
                     .arg(state.leftJustified(8, QChar(' ')))
                     .arg(rank);
    }

    const double average = counted > 0 ? total / counted : 0.0;
    lines << QString();
    lines << QStringLiteral("【学业统计】");
    lines << QStringLiteral("总分：%1").arg(QString::number(total, 'f', 1));
    lines << QStringLiteral("平均分：%1").arg(QString::number(average, 'f', 2));
    if (m_business) {
        lines << QStringLiteral("绩点：%1").arg(QString::number(m_business->gpaOf(m_studentId), 'f', 2));
        lines << QStringLiteral("班级总分排名：第 %1 名")
                     .arg(m_business->rankOfStudent(m_studentId, false));
        lines << QStringLiteral("班级平均分排名：第 %1 名")
                     .arg(m_business->rankOfStudent(m_studentId, true));
    }
    lines << QStringLiteral("========================================");

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        ui::error(this, QStringLiteral("无法写入文件：%1").arg(path));
        return;
    }
    file.write("\xEF\xBB\xBF");   // UTF-8 BOM
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    for (const QString& line : lines) stream << line << "\n";
    file.close();

    m_repo->log(m_account.username, QStringLiteral("导出个人成绩报表 %1").arg(path));
    ui::info(this, QStringLiteral("报表已导出：\n%1").arg(path));
}
