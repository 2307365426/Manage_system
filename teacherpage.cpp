#include "teacherpage.h"

#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>

#include "repository.h"
#include "uihelpers.h"

TeacherPage::TeacherPage(Repository* repo, const Account& account, QWidget* parent)
    : QWidget(parent), m_repo(repo), m_account(account) {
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
        {QStringLiteral("科目"), QStringLiteral("满分"), QStringLiteral("成绩")}, rightCard);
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

    // ---------------- 底部：批量导入导出 ----------------
    auto* tools = new QHBoxLayout();
    tools->setSpacing(10);
    auto* importButton = new QPushButton(QStringLiteral("批量导入成绩"), this);
    auto* exportScoreButton = new QPushButton(QStringLiteral("导出成绩单"), this);
    auto* exportStudentButton = new QPushButton(QStringLiteral("导出学生名单"), this);
    auto* rankButton = new QPushButton(QStringLiteral("排名与统计"), this);
    tools->addWidget(importButton);
    tools->addWidget(exportScoreButton);
    tools->addWidget(exportStudentButton);
    tools->addWidget(rankButton);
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
    connect(rankButton, &QPushButton::clicked, this, [this] {
        ui::pendingFeature(this, QStringLiteral("班级排名与统计"));
    });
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
        const QString value =
            (it != scores.end()) ? QString::number(it->second, 'f', 1) : QStringLiteral("未录入");
        ui::appendRow(m_scoreTable,
                      {subject.name, QString::number(subject.fullScore, 'f', 0), value}, true);
    }
}

// ============================================================
//  成绩录入：界面负责选科目/填分数，合法性与统计由业务层负责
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

    // TODO(C)：成绩 0~满分 的统一校验应放在业务层，这里只做界面层兜底
    if (!m_repo->setScore(studentId, subject, value)) {
        ui::error(this, QStringLiteral("成绩保存失败，请确认学生与科目是否存在"));
        return;
    }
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
    ui::info(this, QStringLiteral("学生信息已更新"));
    reloadStudents();
}

// ============================================================
//  批量导入 / 导出（文件选择交给界面，解析写入交给 A 的数据层）
// ============================================================
void TeacherPage::importScores() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择成绩文件"), dir,
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*.*)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->importScoresCsv(file, &message)) {
        ui::error(this, message);
        return;
    }

    // TODO(C)：导入结果的成绩合法性校验与明细报告由业务层补充
    ui::info(this, message);
    refresh();
}

void TeacherPage::exportScores() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString suggested =
        dir + QStringLiteral("/成绩单_%1_%2.csv")
                  .arg(m_className, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出成绩单"), suggested, QStringLiteral("CSV 文件 (*.csv)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->exportScoresCsv(file, m_className, &message)) {
        ui::error(this, message);
        return;
    }
    ui::info(this, message + QStringLiteral("\n文件：") + file);
}

void TeacherPage::exportStudents() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString suggested =
        dir + QStringLiteral("/学生名单_%1_%2.csv")
                  .arg(m_className, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    const QString file = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出学生名单"), suggested, QStringLiteral("CSV 文件 (*.csv)"));
    if (file.isEmpty()) return;

    QString message;
    if (!m_repo->exportStudentsCsv(file, m_className, &message)) {
        ui::error(this, message);
        return;
    }
    ui::info(this, message + QStringLiteral("\n文件：") + file);
}
