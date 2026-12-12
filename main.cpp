#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QList>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTextStream>

#include <iostream>

#include "business.h"
#include "chartdialog.h"
#include "logindialog.h"
#include "logservice.h"
#include "mainwindow.h"
#include "repository.h"
#include "uihelpers.h"

// ============================================================
//  程序入口：数据层初始化 → 登录 → 按角色进入主窗口 → 注销可重登
//  main.cpp 只负责“把窗口串起来”，不放业务逻辑。
// ============================================================

namespace {

// 不显示窗口但按真实平台渲染（否则离屏平台缺少中文字体，截图全是方块）
void prepareForShot(QWidget* widget) {
    widget->setAttribute(Qt::WA_DontShowOnScreen, true);
    widget->show();
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

// 界面截图（用于实验报告/文档）：--shot <目录>
int runShotMode(Repository& repo, BusinessService& business, LogService& logs,
                const QString& dir) {
    QDir().mkpath(dir);

    {
        LoginDialog login(&repo);
        login.prefill(QStringLiteral("20250001"), QStringLiteral("123456"));
        prepareForShot(&login);
        login.grab().save(dir + QStringLiteral("/01_login.png"));
        login.hide();
    }

    struct Shot {
        QString username;
        QString baseName;
    };
    const QList<Shot> shots = {
        {QStringLiteral("20250001"), QStringLiteral("02_student")},
        {QStringLiteral("t01"), QStringLiteral("03_teacher")},
        {QStringLiteral("admin"), QStringLiteral("04_admin")},
    };

    for (const Shot& shot : shots) {
        Account* account = repo.findAccount(shot.username);
        if (!account) continue;

        // 走一遍真实登录，让“操作日志”标签页有内容（不是假数据）
        {
            LoginDialog probe(&repo);
            QString ignored;
            probe.attemptLogin(account->username, account->password, &ignored);
        }

        MainWindow window(&repo, &business, &logs, *account);
        prepareForShot(&window);
        window.grab().save(dir + "/" + shot.baseName + QStringLiteral(".png"));

        // 管理员界面是标签页结构，逐页截图，便于写报告
        if (auto* tabs = window.findChild<QTabWidget*>()) {
            for (int index = 1; index < tabs->count(); ++index) {
                tabs->setCurrentIndex(index);
                QCoreApplication::processEvents();
                window.grab().save(dir + "/" + shot.baseName + QStringLiteral("_tab%1.png")
                                                       .arg(index));
            }
        }
    }

    // 通用表单对话框（录入成绩 / 新增账号等共用）
    {
        ui::FormDialog dialog(QStringLiteral("录入 / 修改成绩"));
        dialog.addCombo(QStringLiteral("科目"),
                        {QStringLiteral("语文"), QStringLiteral("数学"), QStringLiteral("英语")}, 0);
        dialog.addSpin(QStringLiteral("成绩"), 92.0, 0.0, 100.0, 1);
        dialog.setHint(QStringLiteral("同一学生同一科目重复录入会覆盖原成绩。"));
        prepareForShot(&dialog);
        dialog.grab().save(dir + QStringLiteral("/05_form.png"));
    }

    // 数据可视化：饼图 / 柱状图 / 各科平均分（C）
    {
        ChartDialog chart(&repo, &business, QStringLiteral("软件2501"));
        chart.resize(1080, 720);
        prepareForShot(&chart);
        // 图表是 QGraphicsView 绘制的，多泵几轮事件确保首帧画出来
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
        chart.grab().save(dir + QStringLiteral("/06_chart.png"));
        chart.hide();
    }
    return 0;
}

// 基础自测（--selftest）：不弹窗，直接验证数据加载与登录逻辑，
// 便于合并 C 同学的代码后做回归检查。
int runSelfTest(Repository& repo, BusinessService& business, LogService& logs) {
    int failed = 0;
    QStringList lines;
    auto check = [&failed, &lines](bool ok, const char* name) {
        const QString line = QStringLiteral("%1 %2").arg(ok ? "[PASS]" : "[FAIL]",
                                                         QString::fromUtf8(name));
        lines << line;
        std::cout << line.toStdString() << "\n";
        if (!ok) ++failed;
    };

    check(!repo.students().empty(), "示例数据已加载");
    check(repo.findAccount("20250001") != nullptr, "学生账号存在");
    check(repo.findAccount("t01") != nullptr, "教师账号存在");
    check(repo.findAccount("admin") != nullptr, "管理员账号存在");
    check(repo.studentsOfClass("软件2501").size() >= 6, "按班级查询学生");
    check(!repo.scoresOf("20250001").empty(), "学生成绩可读取");

    {
        LoginDialog login(&repo);
        QString error;
        check(!login.attemptLogin("20250001", "wrong-password", &error), "错误密码被拒绝");
        check(!login.attemptLogin("no-such-user", "123456", &error), "不存在的账号被拒绝");
        check(login.attemptLogin("20250001", "123456", &error), "学生正确密码可登录");
        check(login.account().role == Role::Student, "登录后角色为学生");
    }

    const QList<QString> users = {QStringLiteral("20250001"), QStringLiteral("t01"),
                                  QStringLiteral("admin")};
    for (const QString& name : users) {
        Account* account = repo.findAccount(name);
        if (!account) {
            check(false, "角色主界面构造");
            continue;
        }
        MainWindow window(&repo, &business, &logs, *account);
        check(window.centralWidget() != nullptr, "角色主界面构造");
    }

    // ---- 超级管理员：全局账号批量操作 ----
    {
        std::vector<Account> batch;
        Account a1; a1.username = "__selftest_a"; a1.role = Role::Student;
        a1.password = "abc123"; a1.linkId = "20250001";
        Account a2; a2.username = "__selftest_b"; a2.role = Role::Teacher;
        a2.password = "abc123"; a2.linkId = "t01";
        batch.push_back(a1);
        batch.push_back(a2);
        check(repo.addAccounts(batch) == 2, "批量新增账号");
        check(repo.findAccount("__selftest_a") != nullptr, "批量新增的账号可查到");
        check(repo.addAccounts(batch) == 0, "重复用户名不再新增");

        check(repo.setEnabledBatch({"__selftest_a", "__selftest_b"}, false) == 2,
              "批量禁用账号");
        check(repo.findAccount("__selftest_a") && !repo.findAccount("__selftest_a")->enabled,
              "禁用状态已生效");
        check(repo.setEnabledBatch({"__selftest_a", "__selftest_b"}, true) == 2,
              "批量启用账号");
        check(repo.findAccount("__selftest_b")->enabled, "启用状态已生效");

        check(repo.resetPasswords({"__selftest_a", "__selftest_b"}, "newpwd1") == 2,
              "批量重置密码");
        check(repo.findAccount("__selftest_a")->password == "newpwd1", "批量重置的密码正确");

        const int before = static_cast<int>(repo.accounts().size());
        const int changedAll = repo.resetAllPasswords("123456");
        check(changedAll == before, "全部重置密码覆盖所有账号");
        check(repo.findAccount("admin")->password == "123456", "全部重置后管理员密码为默认值");

        check(repo.removeAccounts({"__selftest_a", "__selftest_b"}) == 2, "批量删除账号");
        check(repo.findAccount("__selftest_a") == nullptr, "删除后账号不存在");
        check(repo.accounts().size() == static_cast<size_t>(before - 2), "删除后账号总数正确");
    }

    // ---- C：业务层（校验 / 排名 / 统计 / 绩点）----
    {
        QString error;
        check(business.validateScore("20250001", "数学", 92.0, &error), "合法成绩通过校验");
        check(!business.validateScore("20250001", "数学", 101.0, &error), "超满分成绩被拦截");
        check(!business.validateScore("20250001", "数学", -1.0, &error), "负分被拦截");
        check(!business.validateScore("no-such", "数学", 80.0, &error), "不存在的学生被拦截");
        check(!business.validateScore("20250001", "不存在的科目", 80.0, &error),
              "不存在的科目被拦截");

        const QVector<RankRow> ranks = business.rankOfClass("软件2501", false);
        check(!ranks.isEmpty(), "班级排名不为空");
        check(ranks.first().rank == 1, "第一名名次为 1");
        bool descending = true;
        for (int i = 1; i < ranks.size(); ++i) {
            if (ranks.at(i).total > ranks.at(i - 1).total) { descending = false; break; }
        }
        check(descending, "排名按总分降序");

        const int r = business.rankOfStudent("20250003", false);
        check(r >= 1 && r <= static_cast<int>(ranks.size()), "学生总分名次有效");
        check(business.subjectRankOfStudent("20250003", "语文") == 1, "单科名次正确（语文 95 最高）");

        const ClassSummary summary = business.classSummary("软件2501");
        check(summary.studentCount == 6, "班级人数统计正确");
        check(summary.courses.size() == static_cast<int>(repo.subjects().size()),
              "各科统计条数正确");
        check(summary.maxTotal > 0.0, "最高总分有效");

        const double gpa = business.gpaOf("20250003");
        check(gpa > 0.0 && gpa <= 5.0, "绩点在 0~5 之间");
        check(business.courseGpa(95.0, 100.0) >= 4.5, "90 分以上绩点不低于 4.5");
        check(business.courseGpa(50.0, 100.0) == 0.0, "不及格绩点为 0");

        const std::vector<Student> inRange =
            business.studentsInScoreRange("软件2501", "数学", 90.0, 100.0);
        check(!inRange.empty(), "分数段筛选有结果");
        for (const Student& s : inRange) {
            const auto scores = repo.scoresOf(s.id);
            auto it = scores.find(QStringLiteral("数学"));
            check(it != scores.end() && it->second >= 90.0 && it->second <= 100.0,
                  "筛选结果全部落在区间内");
        }
    }

    // ---- C：日志体系 ----
    {
        logs.record(QStringLiteral("admin"), QStringLiteral("测试"), QStringLiteral("自测写入一条日志"));
        logs.record(QStringLiteral("admin"), QStringLiteral("测试"), QStringLiteral("自测再写一条"));
        const std::vector<LogRecord> found = logs.search(QString(), QStringLiteral("自测写入"));
        check(!found.empty(), "日志关键字检索命中");

        const std::vector<LogRecord> none = logs.search(QString(), QStringLiteral("___不可能出现的词___"));
        check(none.empty(), "日志关键字检索可过滤");

        check(logs.canClear(*repo.findAccount("admin")), "管理员可清空日志");
        check(!logs.canClear(*repo.findAccount("20250001")), "学生不能清空日志");

        const QString path =
            QCoreApplication::applicationDirPath() + QStringLiteral("/selftest_logs.txt");
        QString error;
        QFile::remove(path);
        const bool exported = logs.exportTo(path, found, &error);
        if (!exported) std::cout << "  export error: " << error.toStdString() << "\n";
        check(exported && QFile::exists(path), "日志可导出为 TXT");

        const int before = logs.count();
        check(logs.clearAll(*repo.findAccount("admin")), "管理员清空日志成功");
        // 清空后原日志全部消失，只补写一条“清空动作本身”的审计记录
        std::cout << "  logs before=" << before << " after=" << logs.count() << "\n";
        const bool onlyAudit =
            logs.search(QString(), QStringLiteral("清空全部操作日志")).size() == 1;
        check(before > 1 && onlyAudit && logs.count() < before, "清空后日志条数减少");
        check(logs.search(QString(), QStringLiteral("自测写入")).empty(), "清空后旧日志已消失");
    }

    lines << (failed == 0 ? QStringLiteral("\n全部通过") : QStringLiteral("\n存在失败项"));
    std::cout << lines.last().toStdString() << "\n";

    // GUI 子系统没有控制台，把结果同时写到文件，方便查看
    QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/selftest.log"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream stream(&file);
        for (const QString& line : lines) stream << line << "\n";
        file.close();
    }
    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Manage_system"));
    app.setOrganizationName(QStringLiteral("CppCourseProject"));

    // Fusion 风格 + 自定义样式表，保证不同 Windows 版本外观一致
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    ui::applyStyle();

    // 数据层：加载 CSV，首次运行写入示例数据
    // --selftest 用独立的临时数据目录，避免自测的增删改污染真实数据
    QString dataDir;
    if (app.arguments().contains(QStringLiteral("--selftest"))) {
        dataDir = QCoreApplication::applicationDirPath() + QStringLiteral("/selftest_data");
        QDir(dataDir).removeRecursively();   // 每次从干净的示例数据开始
    }
    Repository repository(dataDir);
    repository.loadAll();
    repository.seedIfEmpty();

    // 业务层与日志体系：只依赖数据层，界面层共享同一实例
    BusinessService business(repository);
    LogService logs(repository);

    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--selftest"))) {
        return runSelfTest(repository, business, logs);
    }

    const int shotIndex = args.indexOf(QStringLiteral("--shot"));
    if (shotIndex >= 0) {
        const QString dir = (shotIndex + 1 < args.size()) ? args.at(shotIndex + 1)
                                                          : QStringLiteral("screenshots");
        return runShotMode(repository, business, logs, dir);
    }

    // 登录 → 主界面 → 注销后回到登录，循环直到用户关闭窗口
    while (true) {
        LoginDialog login(&repository);
        if (login.exec() != QDialog::Accepted) break;

        logs.recordLogin(login.account().username);
        MainWindow window(&repository, &business, &logs, login.account());
        window.show();
        app.exec();

        if (!window.switchAccountRequested()) break;
    }
    return 0;
}
