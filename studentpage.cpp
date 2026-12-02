#include "studentpage.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "repository.h"
#include "uihelpers.h"

StudentPage::StudentPage(Repository* repo, const Account& account, QWidget* parent)
    : QWidget(parent), m_repo(repo), m_account(account) {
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

    // ---------------- 成绩卡 ----------------
    QWidget* scoreCard = ui::createCard(this);
    auto* scoreLayout = qobject_cast<QVBoxLayout*>(scoreCard->layout());

    auto* scoreHead = new QHBoxLayout();
    scoreHead->addWidget(ui::pageTitle(QStringLiteral("我的成绩"), scoreCard));
    scoreHead->addStretch();
    auto* refreshButton = new QPushButton(QStringLiteral("刷新"), scoreCard);
    refreshButton->setCursor(Qt::PointingHandCursor);
    connect(refreshButton, &QPushButton::clicked, this, &StudentPage::refresh);
    scoreHead->addWidget(refreshButton);
    scoreLayout->addLayout(scoreHead);

    m_scoreTable = ui::createTable(
        {QStringLiteral("科目"), QStringLiteral("满分"), QStringLiteral("成绩"),
         QStringLiteral("状态")},
        scoreCard);
    m_scoreTable->setColumnCount(4);
    m_scoreTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    scoreLayout->addWidget(m_scoreTable, 1);

    m_summary = ui::hintLabel(QString(), scoreCard);
    scoreLayout->addWidget(m_summary);

    root->addWidget(scoreCard, 1);
}

void StudentPage::refresh() {
    loadProfile();
    loadScores();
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

        QString state = QStringLiteral("—");
        if (has) {
            // 仅做“是否达到 60%”的展示判断，真正的成绩等级/绩点由业务层计算
            state = (it->second >= subject.fullScore * 0.6) ? QStringLiteral("已及格")
                                                            : QStringLiteral("未及格");
        }

        ui::appendRow(m_scoreTable,
                      {subject.name, QString::number(subject.fullScore, 'f', 0), value, state},
                      true);

        if (has) {
            total += it->second;
            ++counted;
        }
    }

    const double average = counted > 0 ? total / counted : 0.0;
    m_summary->setText(QStringLiteral("总分 %1      平均分 %2      "
                                      "（绩点与班级排名由业务层统计后显示）")
                           .arg(QString::number(total, 'f', 1),
                                QString::number(average, 'f', 2)));
}
