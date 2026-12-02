#ifndef UIHELPERS_H
#define UIHELPERS_H

// ============================================================
//  B 同学：界面层公共工具
//  统一风格（QSS）、表格构造、弹窗提示、通用表单对话框。
//  本文件只依赖 Qt 与 A 的 Repository，不含任何业务规则。
// ============================================================

#include <QDialog>
#include <QList>
#include <QString>
#include <QStringList>

class QComboBox;
class QDialogButtonBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QTableWidget;
class QWidget;

class Repository;
class Account;

namespace ui {

// ---------------- 全局样式 ----------------
void applyStyle();

// ---------------- 弹窗提示 ----------------
void info(QWidget* parent, const QString& text);
void warn(QWidget* parent, const QString& text);
void error(QWidget* parent, const QString& text);
bool confirm(QWidget* parent, const QString& text,
             const QString& okText = QStringLiteral("确定"));

// ---------------- 表格 ----------------
// 统一风格的空表：只读、整行选择、斑马纹、列宽拉伸
QTableWidget* createTable(const QStringList& headers, QWidget* parent = nullptr);
void appendRow(QTableWidget* table, const QStringList& values, bool center = false);
void clearTable(QTableWidget* table);

// ---------------- 卡片 ----------------
QWidget* createCard(QWidget* parent = nullptr);
QLabel* pageTitle(const QString& text, QWidget* parent = nullptr);
QLabel* hintLabel(const QString& text, QWidget* parent = nullptr);
QLabel* keyLabel(const QString& text, QWidget* parent = nullptr);
QLabel* valueLabel(const QString& text, QWidget* parent = nullptr);

// ---------------- 会话辅助 ----------------
QString personName(Repository& repo, const Account& account);
QString personExtra(Repository& repo, const Account& account);   // 班级 / 备注
QString roleBadge(const Account& account);

// ---------------- 待业务层（C）接入的功能占位 ----------------
// 需求分工：成绩校验、排名统计、图表、日志体系由 C 负责。
// B 只负责把入口摆出来，具体实现通过本提示标明，便于交接。
void pendingFeature(QWidget* parent, const QString& feature);

// ---------------- 通用表单对话框 ----------------
// 用一个类覆盖“新增学生 / 新增账号 / 新增科目 / 编辑信息”等所有表单，
// 避免为每个操作单独写一个 .ui 或 QDialog。
class FormDialog : public QDialog {
    Q_OBJECT
public:
    explicit FormDialog(const QString& title, QWidget* parent = nullptr);

    void addText(const QString& label, const QString& value = QString(),
                 const QString& placeholder = QString());
    void addPassword(const QString& label, const QString& value = QString());
    void addSpin(const QString& label, double value, double min, double max,
                 int decimals = 0, const QString& suffix = QString());
    void addCombo(const QString& label, const QStringList& items, int current = 0);
    void setHint(const QString& text);

    QString text(int index) const;
    double number(int index) const;
    int comboIndex(int index) const;

    // 拿到原始控件，便于调用方做联动（例如切换科目时改成绩上限）
    QWidget* fieldAt(int index) const;

private:
    enum Kind { KText, KPassword, KSpin, KCombo };

    QFormLayout* m_form = nullptr;
    QLabel* m_hint = nullptr;
    QDialogButtonBox* m_buttons = nullptr;
    QList<QWidget*> m_widgets;
    QList<int> m_kinds;
};

} // namespace ui

#endif // UIHELPERS_H
