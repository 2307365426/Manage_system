#include "teacherpage.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "business.h"
#include "repository.h"
#include "uihelpers.h"

namespace {

QString documentsDir() {
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QString timestamp() {
    return QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
}

// 写 TXT（带 UTF-8 BOM，Windows 记事本不乱码）
bool writeTextFile(const QString& path, const QStringList& lines) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    file.write("\xEF\xBB\xBF");
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    for (const QString& line : lines) stream << line << "\n";
    file.close();
    return true;
}

// 固定宽度对齐的表格行
QString pad(const QString& text, int width) {
    return text.leftJustified(width, QChar(' '));
}

} // namespace

TeacherPage::TeacherPage(Repository* repo, BusinessService* business, const Account& account,
                         QWidget* parent)
    : QWidget(parent), m_repo(repo), m_business(business), m_account(account) {
    m_teacherId = account.linkId;
    if (Teacher* teacher = m_repo->findTeacher(m_teacherId)) {
        m_className = teacher->className;
    }
    buildUi();
    refresh();
}

void TeacherPage::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(14);

    // ---------------- 顶部：班级信息 + 检索 ----------------
    QWidget* header = ui::createCard(this);
    auto* headerLayout = qobject_cast<QVBoxLayout*>(header->layout());
    auto* headerRow = new QHBoxLayout();
    headerRow->setSpacing(16);
    headerRow->addWidget(ui::pageTitle(QStringLiteral("班级学生"), header));
    m_classInfo = ui::hintLabel(QString(), header);
    m_classInfo->setWordWrap(false);
    headerRow->addWidget(m_classInfo);
    headerRow->addStretch();

    m_search = new QLineEdit(header);
    m_search->setPlaceholderText(QStringLiteral("按学号 / 姓名模糊检索"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(240);
    headerRow->addWidget(m_search);
    headerLayout->addLayout(headerRow);
    root->addWidget(header);

    // ---------------- 中部：左名单 / 右成绩 ----------------
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(10);

    QWidget* leftCard = ui::createCard(splitter);
    auto* leftLayout = qobject_cast<QVBoxLayout*>(leftCard->layout());
    leftLayout->addWidget(ui::hintLabel(QStringLiteral("点击一行查看该生各科成绩"), leftCard));
    m_studentTable = ui::createTable(
        {QStringLiteral("学号"), QStringLiteral("姓名"), QStringLiteral("性别"),
         QStringLiteral("年级"), QStringLiteral("联系方式")},
        leftCard);
    leftLayout->addWidget(m_studentTable, 1);

    QWidget* rightCard = ui::createCard(splitter);
    auto* rightLayout = qobject_cast<QVBoxLayout*>(rightCard->layout());
    m_detailTitle = ui::pageTitle(QStringLiteral("成绩详情"), rightCard);
    rightLayout->addWidget(m_detailTitle);
    m_scoreTable = ui::createTable(
        {QStringLiteral("科目"), QStringLiteral("满分"), QStringLiteral("成绩"),
         QStringLiteral("状态"), QStringLiteral("班级名次")},
        rightCard);
    rightLayout->addWidget(m_scoreTable, 1);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(10);
    m_editScore = new QPushButton(QStringLiteral("录入 / 修改成绩"), rightCard);
    m_editScore->setObjectName(QStringLiteral("Primary"));
    m_editStudent = new QPushButton(QStringLiteral("编辑学生信息"), rightCard);
    buttonRow->addWidget(m_editScore);
    buttonRow->addWidget(m_editStudent);
    buttonRow->addStretch();
    rightLayout->addLayout(buttonRow);

    splitter->addWidget(leftCard);
    splitter->addWidget(rightCard);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    // ---------------- 底部：批量导入导出 / 排名统计 / 筛选 ----------------
    auto* tools = new QHBoxLayout();
    tools->setSpacing(10);
    auto* importButton = new QPushButton(QStringLiteral("批量导入成绩"), this);
    auto* exportScoreButton = new QPushButton(QStringLiteral("导出成绩单"), this);
    auto* exportStudentButton = new QPushButton(QStringLiteral("导出学生名单"), this);
    auto* rankButton = new QPushButton(QStringLiteral("排名与统计"), this);
    auto* exportRankButton = new QPushButton(QStringLiteral("导出排名表"), this);
    auto* exportStatButton = new QPushButton(QStringLiteral("导出统计报表"), this);
    auto* filterButton = new QPushButton(QStringLiteral("分数段筛选"), this);
    tools->addWidget(importButton);
    tools->addWidget(exportScoreButton);
    tools->addWidget(exportStudentButton);
    tools->addWidget(rankButton);
    tools->addWidget(exportRankButton);
    tools->addWidget(exportStatButton);
    tools->addWidget(filterButton);
    tools->addStretch();
    auto* formatHint = ui::hintLabel(QStringLiteral("导入格式：学号,科目,成绩"), this);
    formatHint->setWordWrap(false);
    tools->addWidget(formatHint);
    root->addLayout(tools);

    // ---------------- 信号 ----------------
    connect(m_search, &QLineEdit::textChanged, this, &TeacherPage::onSearchChanged);
    connect(m_studentTable, &QTableWidget::itemSelectionChanged, this,
            &TeacherPage::onSelectionChanged);
    connect(m_editScore, &QPushButton::clicked, this, &TeacherPage::onEditScore);
    connect(m_editStudent, &QPushButton::clicked, this, &TeacherPage::onEditStudent);
    connect(importButton, &QPushButton::clicked, this, &TeacherPage::importScores);
    connect(exportScoreButton, &QPushButton::clicked, this, &TeacherPage::exportScores);
    connect(exportStudentButton, &QPushButton::clicked, this, &TeacherPage::exportStudents);
    connect(rankButton, &QPushButton::clicked, this, &TeacherPage::showRankAndStatistics);
    connect(exportRankButton, &QPushButton::clicked, this, &TeacherPage::exportRankSheet);
    connect(exportStatButton, &QPushButton::clicked, this, &TeacherPage::exportStatisticsSheet);
    connect(filterButton, &QPushButton::clicked, this, &TeacherPage::showScoreRangeFilter);
}

void TeacherPage::refresh() {
    if (m_className.isEmpty()) {
        m_classInfo->setText(QStringLiteral("当前账号未绑定班级，请联系管理员"));
    }
    reloadStudents();
    onSelectionChanged();
}

void TeacherPage::onSearchChanged() {
    reloadStudents();
}

void TeacherPage::reloadStudents() {
    ui::clearTable(m_studentTable);

    const QString keyword = m_search->text().trimmed();
    const std::vector<Student> all = m_repo->studentsOfClass(m_className);

    int shown = 0;
    for (const Student& s : all) {
        if (!keyword.isEmpty() && !s.id.contains(keyword, Qt::CaseInsensitive) &&
            !s.name.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        ui::appendRow(m_studentTable, {s.id, s.name, s.gender, s.grade, s.phone});
        ++shown;
    }

    if (m_className.isEmpty()) {
        m_classInfo->setText(QString());
    } else if (keyword.isEmpty()) {
        m_classInfo->setText(QStringLiteral("班级：%1 · 共 %2 人").arg(m_className).arg(all.size()));
    } else {
        m_classInfo->setText(QStringLiteral("班级：%1 · 匹配 %2 / %3 人")
                                 .arg(m_className)
                                 .arg(shown)
                                 .arg(all.size()));
    }

    // 名单刷新后清空右侧详情，避免显示上一个人的成绩
    loadScoreDetail(QString());
}

void TeacherPage::onSelectionChanged() {
    loadScoreDetail(currentStudentId());
}

QString TeacherPage::currentStudentId() const {
    const QList<QTableWidgetItem*> selected = m_studentTable->selectedItems();
    if (selected.isEmpty()) return QString();
    const int row = selected.first()->row();
    QTableWidgetItem* item = m_studentTable->item(row, 0);
    return item ? item->text() : QString();
}

void TeacherPage::loadScoreDetail(const QString& studentId) {
    ui::clearTable(m_scoreTable);

    if (studentId.isEmpty()) {
        m_detailTitle->setText(QStringLiteral("成绩详情（请先选择学生）"));
        m_editScore->setEnabled(false);
        m_editStudent->setEnabled(false);
        return;
    }

    m_editScore->setEnabled(true);
    m_editStudent->setEnabled(true);

    Student* student = m_repo->findStudent(studentId);
    m_detailTitle->setText(QStringLiteral("成绩详情 · %1（%2）")
                               .arg(student ? student->name : QStringLiteral("未知"), studentId));

    const std::map<QString, double> scores = m_repo->scoresOf(studentId);
    for (const Subject& subject : m_repo->subjects()) {
        auto it = scores.find(subject.name);
        const bool has = (it != scores.end());
        const QString value =
            has ? QString::number(it->second, 'f', 1) : QStringLiteral("未录入");

        QString state = QStringLiteral("—");
        if (has) {
            state = (it->second >= subject.fullScore * 0.6) ? QStringLiteral("已及格")
                                                            : QStringLiteral("未及格");
        }

        QString rank = QStringLiteral("—");
        if (has && m_business) {
            const int r = m_business->subjectRankOfStudent(studentId, subject.name);
            if (r > 0) rank = QStringLiteral("第 %1 名").arg(r);
        }

        ui::appendRow(m_scoreTable,
                      {subject.name, QString::number(subject.fullScore, 'f', 0), value, state, rank},
                      true);
    }
}

// ============================================================
//  成绩录入：界面负责选科目/填分数，合法性校验交给业务层
// ============================================================
void TeacherPage::onEditScore() {
    const QString studentId = currentStudentId();
    if (studentId.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在左侧选择一名学生"));
        return;
    }
    const std::vector<Subject> subjects = m_repo->subjects();
    if (subjects.empty()) {
        ui::warn(this, QStringLiteral("系统还没有配置科目，请先由管理员添加"));
        return;
    }

    QStringList names;
    for (const Subject& s : subjects) names << s.name;

    // 默认选中第一个“未录入”的科目，方便连续补录
    int initial = 0;
    const std::map<QString, double> scores = m_repo->scoresOf(studentId);
    for (int i = 0; i < names.size(); ++i) {
        if (scores.find(names.at(i)) == scores.end()) {
            initial = i;
            break;
        }
    }
    auto current = scores.find(names.at(initial));
    const double currentValue = (current != scores.end()) ? current->second : 0.0;

    ui::FormDialog dialog(QStringLiteral("录入 / 修改成绩"), this);
    dialog.addCombo(QStringLiteral("科目"), names, initial);
    dialog.addSpin(QStringLiteral("成绩"), currentValue, 0.0, subjects.at(initial).fullScore, 1);
    dialog.setHint(QStringLiteral("同一学生同一科目重复录入会覆盖原成绩。"));

    // 切换科目时同步成绩上限（满分从科目设置读取）
    if (auto* combo = qobject_cast<QComboBox*>(dialog.fieldAt(0))) {
        if (auto* spin = qobject_cast<QDoubleSpinBox*>(dialog.fieldAt(1))) {
            QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), spin,
                             [spin, subjects](int index) {
                                 if (index >= 0 && index < static_cast<int>(subjects.size())) {
                                     spin->setMaximum(subjects.at(index).fullScore);
                                 }
                             });
        }
    }

    if (dialog.exec() != QDialog::Accepted) return;

    const QString subject = names.value(dialog.comboIndex(0));
    const double value = dialog.number(1);

    // C：统一校验成绩合法性（学生/科目存在、分数在 0 ~ 科目满分）
    QString error;
    if (m_business && !m_business->validateScore(studentId, subject, value, &error)) {
        ui::warn(this, error);
        return;
    }

    if (!m_repo->setScore(studentId, subject, value)) {
        ui::error(this, QStringLiteral("成绩保存失败，请确认学生与科目是否存在"));
        return;
    }
    m_repo->log(m_account.username,
                QStringLiteral("录入成绩：%1 %2 = %3")
                    .arg(studentId, subject, QString::number(value, 'f', 1)));
    ui::info(this, QStringLiteral("已保存：%1 · %2 = %3")
                      .arg(studentId, subject, QString::number(value, 'f', 1)));
    loadScoreDetail(studentId);
}

void TeacherPage::onEditStudent() {
    const QString studentId = currentStudentId();
    if (studentId.isEmpty()) {
        ui::warn(this, QStringLiteral("请先在左侧选择一名学生"));
        return;
    }
    Student* student = m_repo->findStudent(studentId);
    if (!student) {
        ui::error(this, QStringLiteral("学生档案不存在"));
        return;
    }

    ui::FormDialog dialog(QStringLiteral("编辑学生信息"), this);
    dialog.addText(QStringLiteral("学号"), student->id);
    dialog.addText(QStringLiteral("姓名"), student->name);
    dialog.addCombo(QStringLiteral("性别"), {QStringLiteral("男"), QStringLiteral("女")},
                    student->gender == QStringLiteral("女") ? 1 : 0);
    dialog.addText(QStringLiteral("年级"), student->grade);

    QStringList classNames;
    for (const ClassRoom& c : m_repo->classes()) classNames << c.name;
    int classIndex = 0;
    for (int i = 0; i < classNames.size(); ++i) {
        if (classNames.at(i) == student->className) classIndex = i;
    }
    if (classNames.isEmpty()) classNames << student->className;
    dialog.addCombo(QStringLiteral("班级"), classNames, classIndex);
    dialog.addText(QStringLiteral("联系方式"), student->phone);
    dialog.setHint(QStringLiteral("教师只能修改本班学生的备案信息，不能新增或删除账号。"));

    if (dialog.exec() != QDialog::Accepted) return;

    const QString newName = dialog.text(1);
    if (newName.isEmpty()) {
        ui::warn(this, QStringLiteral("姓名不能为空"));
        return;
    }

    Student updated = *student;
    updated.name = newName;
    updated.gender = (dialog.comboIndex(2) == 1) ? QStringLiteral("女") : QStringLiteral("男");
    updated.grade = dialog.text(3);
    const auto& classes = m_repo->classes();
    if (dialog.comboIndex(4) >= 0 && dialog.comboIndex(4) < static_cast<int>(classes.size())) {
        updated.className = classes.at(dialog.comboIndex(4)).name;
    }
    updated.phone = dialog.text(5);

    if (!m_repo->updateStudent(updated)) {
        ui::error(this, QStringLiteral("保存失败"));
        return;
    }
    m_repo->log(m_account.username,
                QStringLiteral("修改学生信息：%1").arg(updated.id));
    ui::info(this, QStringLiteral("学生信息已更新"));
    reloadStudents();
}

// ============================================================
//  批量导入成绩（C：逐行校验 + 明细报告）
// ============================================================
void TeacherPage::importScores() {
    const QString dir = documentsDir();
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择成绩文件"), dir,
        QStringLiteral("成绩文件 (*.csv *.txt);;CSV 文件 (*.csv);;TXT 文件 (*.txt);;所有文件 (*.*)"));
    if (file.isEmpty()) return;

    if (m_className.isEmpty()) {
        ui::warn(this, QStringLiteral("当前账号未绑定班级，无法导入"));
        return;
    }

    ImportReport report;
    if (m_business) {
        report = m_business->importScores(file);
    } else {
        QString message;
        const bool ok = m_repo->importScoresCsv(file, &message);
        if (!ok) {
            ui::error(this, message);
            return;
        }
        ui::info(this, message);
        refresh();
        return;
    }

    if (!report.opened) {
        ui::error(this, QStringLiteral("文件无法打开或为空"));
        return;
    }

    m_repo->log(m_account.username,
                QStringLiteral("批量导入成绩 %1：成功 %2 / 失败 %3")
                    .arg(file)
                    .arg(report.success)
                    .arg(report.failed));
    ui::info(this, QStringLiteral("导入完成\n\n") + report.summary());
    refresh();
}

void TeacherPage::exportScores() {
    const QString suggested =
        documentsDir() + QStringLiteral("/成绩单_%1_%2.csv").arg(m_className, timestamp());
    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出成绩单"), suggested, QStringLiteral("CSV 文件 (*.csv)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->exportScoresCsv(file, m_className, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出成绩单 %1").arg(file));
    ui::info(this, message + QStringLiteral("\n文件：") + file);
}

void TeacherPage::exportStudents() {
    const QString suggested =
        documentsDir() + QStringLiteral("/学生名单_%1_%2.csv").arg(m_className, timestamp());
    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出学生名单"), suggested, QStringLiteral("CSV 文件 (*.csv)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->exportStudentsCsv(file, m_className, &message)) {
        ui::error(this, message);
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出学生名单 %1").arg(file));
    ui::info(this, message + QStringLiteral("\n文件：") + file);
}

// ============================================================
//  排名与统计窗口（C）
// ============================================================
void TeacherPage::showRankAndStatistics() {
    if (!m_business) return;

    if (m_className.isEmpty()) {
        ui::warn(this, QStringLiteral("当前账号未绑定班级"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("班级排名与统计 — %1").arg(m_className));
    dialog.resize(1000, 700);

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(12);

    auto* tabs = new QTabWidget(&dialog);

    // ---- 总分排名 ----
    auto* rankWidget = new QWidget(&dialog);
    auto* rankLayout = new QVBoxLayout(rankWidget);
    rankLayout->setContentsMargins(10, 10, 10, 10);
    rankLayout->addWidget(ui::hintLabel(
        QStringLiteral("按总分降序；同分并列同名次。可切换排序方式。"), rankWidget));
    auto* rankTable = ui::createTable(
        {QStringLiteral("名次"), QStringLiteral("学号"), QStringLiteral("姓名"),
         QStringLiteral("总分"), QStringLiteral("平均分"), QStringLiteral("绩点")},
        rankWidget);
    rankLayout->addWidget(rankTable, 1);

    auto* sortRow = new QHBoxLayout();
    auto* byTotalButton = new QPushButton(QStringLiteral("按总分排序"), rankWidget);
    auto* byAvgButton = new QPushButton(QStringLiteral("按平均分排序"), rankWidget);
    byTotalButton->setObjectName(QStringLiteral("Primary"));
    sortRow->addWidget(byTotalButton);
    sortRow->addWidget(byAvgButton);
    sortRow->addStretch();
    rankLayout->addLayout(sortRow);

    auto fillRank = [this, rankTable](bool byAverage) {
        ui::clearTable(rankTable);
        for (const RankRow& row : m_business->rankOfClass(m_className, byAverage)) {
            ui::appendRow(rankTable,
                          {QString::number(row.rank), row.studentId, row.name,
                           QString::number(row.total, 'f', 1),
                           QString::number(row.average, 'f', 2),
                           QString::number(row.gpa, 'f', 2)},
                          true);
        }
    };
    QObject::connect(byTotalButton, &QPushButton::clicked, &dialog,
                     [fillRank]() { fillRank(false); });
    QObject::connect(byAvgButton, &QPushButton::clicked, &dialog,
                     [fillRank]() { fillRank(true); });
    fillRank(false);

    tabs->addTab(rankWidget, QStringLiteral("总分排名"));

    // ---- 单科排名 ----
    auto* subjectWidget = new QWidget(&dialog);
    auto* subjectLayout = new QVBoxLayout(subjectWidget);
    subjectLayout->setContentsMargins(10, 10, 10, 10);
    auto* subjectRow = new QHBoxLayout();
    subjectRow->addWidget(ui::hintLabel(QStringLiteral("选择科目查看单科排名："), subjectWidget));
    auto* subjectCombo = new QComboBox(subjectWidget);
    for (const Subject& s : m_repo->subjects()) subjectCombo->addItem(s.name);
    subjectRow->addWidget(subjectCombo);
    subjectRow->addStretch();
    subjectLayout->addLayout(subjectRow);

    auto* subjectTable = ui::createTable(
        {QStringLiteral("名次"), QStringLiteral("学号"), QStringLiteral("姓名"),
         QStringLiteral("成绩")},
        subjectWidget);
    subjectLayout->addWidget(subjectTable, 1);

    auto fillSubject = [this, subjectCombo, subjectTable]() {
        ui::clearTable(subjectTable);
        const QString subject = subjectCombo->currentText();
        if (subject.isEmpty()) return;
        for (const RankRow& row : m_business->rankOfSubject(m_className, subject)) {
            ui::appendRow(subjectTable,
                          {QString::number(row.rank), row.studentId, row.name,
                           QString::number(row.total, 'f', 1)},
                          true);
        }
    };
    QObject::connect(subjectCombo, &QComboBox::currentTextChanged, &dialog,
                     [fillSubject](const QString&) { fillSubject(); });
    fillSubject();
    tabs->addTab(subjectWidget, QStringLiteral("单科排名"));

    // ---- 班级统计 ----
    auto* statWidget = new QWidget(&dialog);
    auto* statLayout = new QVBoxLayout(statWidget);
    statLayout->setContentsMargins(10, 10, 10, 10);

    const ClassSummary summary = m_business->classSummary(m_className);
    auto* overview = ui::hintLabel(
        QStringLiteral("班级人数 %1　·　平均分 %2　·　最高总分 %3　·　最低总分 %4\n"
                       "全科及格 %5 人　·　存在不及格 %6 人　·　整体及格率 %7%")
            .arg(summary.studentCount)
            .arg(QString::number(summary.classAverage, 'f', 2))
            .arg(QString::number(summary.maxTotal, 'f', 1))
            .arg(QString::number(summary.minTotal, 'f', 1))
            .arg(summary.totalPass)
            .arg(summary.totalFail)
            .arg(QString::number(summary.overallPassRate, 'f', 1)),
        statWidget);
    statLayout->addWidget(overview);

    auto* statTable = ui::createTable(
        {QStringLiteral("科目"), QStringLiteral("平均分"), QStringLiteral("最高分"),
         QStringLiteral("最低分"), QStringLiteral("及格人数"), QStringLiteral("不及格人数"),
         QStringLiteral("及格率"), QStringLiteral("未录入")},
        statWidget);
    statLayout->addWidget(statTable, 1);

    ui::clearTable(statTable);
    for (const CourseStat& c : summary.courses) {
        ui::appendRow(statTable,
                      {c.subject,
                       QString::number(c.average, 'f', 2),
                       QString::number(c.maxScore, 'f', 1),
                       QString::number(c.minScore, 'f', 1),
                       QString::number(c.passCount),
                       QString::number(c.failCount),
                       QStringLiteral("%1%").arg(QString::number(c.passRate, 'f', 1)),
                       QString::number(c.missing)},
                      true);
    }
    tabs->addTab(statWidget, QStringLiteral("班级统计"));

    root->addWidget(tabs, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("关闭"));
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    root->addWidget(buttons);

    dialog.exec();
}

// ============================================================
//  导出排名表 / 统计报表（C）
// ============================================================
void TeacherPage::exportRankSheet() {
    if (!m_business || m_className.isEmpty()) return;

    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出排名表"),
        documentsDir() + QStringLiteral("/排名表_%1_%2.txt").arg(m_className, timestamp()),
        QStringLiteral("TXT 文件 (*.txt)"));
    if (file.isEmpty()) return;

    QStringList lines;
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("         班级成绩排名表");
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("班级：%1").arg(m_className);
    lines << QStringLiteral("导出时间：%1")
                 .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    lines << QString();
    lines << QStringLiteral("【总分排名】");
    lines << pad(QStringLiteral("名次"), 8) + pad(QStringLiteral("学号"), 14) +
                 pad(QStringLiteral("姓名"), 12) + pad(QStringLiteral("总分"), 10) +
                 pad(QStringLiteral("平均分"), 10) + QStringLiteral("绩点");
    for (const RankRow& row : m_business->rankOfClass(m_className, false)) {
        lines << pad(QString::number(row.rank), 8) + pad(row.studentId, 14) + pad(row.name, 12) +
                     pad(QString::number(row.total, 'f', 1), 10) +
                     pad(QString::number(row.average, 'f', 2), 10) +
                     QString::number(row.gpa, 'f', 2);
    }

    for (const Subject& subject : m_repo->subjects()) {
        lines << QString();
        lines << QStringLiteral("【%1 单科排名】").arg(subject.name);
        lines << pad(QStringLiteral("名次"), 8) + pad(QStringLiteral("学号"), 14) +
                     pad(QStringLiteral("姓名"), 12) + QStringLiteral("成绩");
        for (const RankRow& row : m_business->rankOfSubject(m_className, subject.name)) {
            lines << pad(QString::number(row.rank), 8) + pad(row.studentId, 14) +
                         pad(row.name, 12) + QString::number(row.total, 'f', 1);
        }
    }
    lines << QStringLiteral("========================================");

    if (!writeTextFile(file, lines)) {
        ui::error(this, QStringLiteral("无法写入文件：%1").arg(file));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出排名表 %1").arg(file));
    ui::info(this, QStringLiteral("排名表已导出：\n%1").arg(file));
}

void TeacherPage::exportStatisticsSheet() {
    if (!m_business || m_className.isEmpty()) return;

    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出统计报表"),
        documentsDir() + QStringLiteral("/统计报表_%1_%2.txt").arg(m_className, timestamp()),
        QStringLiteral("TXT 文件 (*.txt)"));
    if (file.isEmpty()) return;

    const ClassSummary summary = m_business->classSummary(m_className);

    QStringList lines;
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("          班级学业统计报表");
    lines << QStringLiteral("========================================");
    lines << QStringLiteral("班级：%1").arg(m_className);
    lines << QStringLiteral("导出时间：%1")
                 .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    lines << QString();
    lines << QStringLiteral("【班级概况】");
    lines << QStringLiteral("班级人数：%1").arg(summary.studentCount);
    lines << QStringLiteral("班级平均分：%1").arg(QString::number(summary.classAverage, 'f', 2));
    lines << QStringLiteral("最高总分：%1").arg(QString::number(summary.maxTotal, 'f', 1));
    lines << QStringLiteral("最低总分：%1").arg(QString::number(summary.minTotal, 'f', 1));
    lines << QStringLiteral("全科及格人数：%1").arg(summary.totalPass);
    lines << QStringLiteral("存在不及格人数：%1").arg(summary.totalFail);
    lines << QStringLiteral("整体及格率：%1%").arg(QString::number(summary.overallPassRate, 'f', 1));
    lines << QString();

    lines << QStringLiteral("【各科统计】");
    lines << pad(QStringLiteral("科目"), 12) + pad(QStringLiteral("平均分"), 10) +
                 pad(QStringLiteral("最高分"), 10) + pad(QStringLiteral("最低分"), 10) +
                 pad(QStringLiteral("及格人数"), 12) + pad(QStringLiteral("不及格"), 10) +
                 pad(QStringLiteral("及格率"), 10) + QStringLiteral("未录入");
    for (const CourseStat& c : summary.courses) {
        lines << pad(c.subject, 12) + pad(QString::number(c.average, 'f', 2), 10) +
                     pad(QString::number(c.maxScore, 'f', 1), 10) +
                     pad(QString::number(c.minScore, 'f', 1), 10) +
                     pad(QString::number(c.passCount), 12) + pad(QString::number(c.failCount), 10) +
                     pad(QStringLiteral("%1%").arg(QString::number(c.passRate, 'f', 1)), 10) +
                     QString::number(c.missing);
    }
    lines << QString();

    lines << QStringLiteral("【分数段分布】");
    for (const Subject& subject : m_repo->subjects()) {
        lines << QStringLiteral("· %1").arg(subject.name);
        for (const ScoreBand& band : m_business->scoreBands(m_className, subject.name)) {
            lines << QStringLiteral("    %1 分段：%2 人").arg(band.label).arg(band.count);
        }
    }
    lines << QStringLiteral("========================================");

    if (!writeTextFile(file, lines)) {
        ui::error(this, QStringLiteral("无法写入文件：%1").arg(file));
        return;
    }
    m_repo->log(m_account.username, QStringLiteral("导出统计报表 %1").arg(file));
    ui::info(this, QStringLiteral("统计报表已导出：\n%1").arg(file));
}

// ============================================================
//  分数段筛选（自定义需求）
// ============================================================
void TeacherPage::showScoreRangeFilter() {
    if (!m_business) return;
    if (m_className.isEmpty()) {
        ui::warn(this, QStringLiteral("当前账号未绑定班级"));
        return;
    }
    if (m_repo->subjects().empty()) {
        ui::warn(this, QStringLiteral("系统还没有配置科目"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("分数段筛选 — %1").arg(m_className));
    dialog.resize(880, 620);

    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(12);

    // 条件行
    auto* conditionRow = new QHBoxLayout();
    conditionRow->setSpacing(10);
    conditionRow->addWidget(ui::hintLabel(QStringLiteral("科目"), &dialog));

    auto* subjectCombo = new QComboBox(&dialog);
    for (const Subject& s : m_repo->subjects()) subjectCombo->addItem(s.name);
    conditionRow->addWidget(subjectCombo);

    conditionRow->addWidget(ui::hintLabel(QStringLiteral("分数区间"), &dialog));
    auto* lowSpin = new QDoubleSpinBox(&dialog);
    lowSpin->setRange(0.0, 1000.0);
    lowSpin->setDecimals(0);
    lowSpin->setValue(90.0);
    conditionRow->addWidget(lowSpin);

    conditionRow->addWidget(ui::hintLabel(QStringLiteral("至"), &dialog));
    auto* highSpin = new QDoubleSpinBox(&dialog);
    highSpin->setRange(0.0, 1000.0);
    highSpin->setDecimals(0);
    highSpin->setValue(100.0);
    conditionRow->addWidget(highSpin);

    auto* filterButton = new QPushButton(QStringLiteral("筛选"), &dialog);
    filterButton->setObjectName(QStringLiteral("Primary"));
    conditionRow->addWidget(filterButton);
    conditionRow->addStretch();
    root->addLayout(conditionRow);

    auto* info = ui::hintLabel(QString(), &dialog);
    root->addWidget(info);

    auto* resultTable = ui::createTable(
        {QStringLiteral("学号"), QStringLiteral("姓名"), QStringLiteral("性别"),
         QStringLiteral("班级"), QStringLiteral("科目成绩"), QStringLiteral("联系方式")},
        &dialog);
    root->addWidget(resultTable, 1);

    // 切换科目时，把区间上限同步为该科目的满分
    auto applyFullScore = [this, subjectCombo, lowSpin, highSpin]() {
        const Subject* subject = m_repo->findSubject(subjectCombo->currentText());
        const double full = subject ? subject->fullScore : 100.0;
        lowSpin->setMaximum(full);
        highSpin->setMaximum(full);
        if (highSpin->value() > full) highSpin->setValue(full);
        if (lowSpin->value() > full) lowSpin->setValue(0.0);
    };
    QObject::connect(subjectCombo, &QComboBox::currentTextChanged, &dialog,
                     [applyFullScore](const QString&) { applyFullScore(); });
    applyFullScore();

    auto runFilter = [this, subjectCombo, lowSpin, highSpin, resultTable, info]() {
        ui::clearTable(resultTable);
        const QString subject = subjectCombo->currentText();
        const double low = lowSpin->value();
        const double high = highSpin->value();

        const std::vector<Student> students =
            m_business->studentsInScoreRange(m_className, subject, low, high);

        for (const Student& s : students) {
            const std::map<QString, double> scores = m_repo->scoresOf(s.id);
            auto it = scores.find(subject);
            ui::appendRow(resultTable,
                          {s.id, s.name, s.gender, s.className,
                           it != scores.end() ? QString::number(it->second, 'f', 1) : QStringLiteral("—"),
                           s.phone},
                          true);
        }

        info->setText(QStringLiteral("「%1」%2 ~ %3 分：共 %4 人")
                          .arg(subject)
                          .arg(QString::number(low, 'f', 0),
                               QString::number(high, 'f', 0))
                          .arg(students.size()));
    };

    QObject::connect(filterButton, &QPushButton::clicked, &dialog, [runFilter]() { runFilter(); });
    runFilter();   // 打开即按默认区间筛一次

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("关闭"));
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    root->addWidget(buttons);

    m_repo->log(m_account.username, QStringLiteral("查看分数段筛选（%1）").arg(m_className));
    dialog.exec();
}
