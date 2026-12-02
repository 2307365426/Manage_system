#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QList>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTextStream>

#include <iostream>

#include "logindialog.h"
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
int runShotMode(Repository& repo, const QString& dir) {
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

        MainWindow window(&repo, *account);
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
    return 0;
}

// 基础自测（--selftest）：不弹窗，直接验证数据加载与登录逻辑，
// 便于合并 C 同学的代码后做回归检查。
int runSelfTest(Repository& repo) {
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
        MainWindow window(&repo, *account);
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
        dataDir = QDir::tempPath() + QStringLiteral("/Manage_system_selftest_data");
        QDir(dataDir).removeRecursively();   // 每次从干净的示例数据开始
    }
    Repository repository(dataDir);
    repository.loadAll();
    repository.seedIfEmpty();

    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--selftest"))) {
        return runSelfTest(repository);
    }

    const int shotIndex = args.indexOf(QStringLiteral("--shot"));
    if (shotIndex >= 0) {
        const QString dir = (shotIndex + 1 < args.size()) ? args.at(shotIndex + 1)
                                                          : QStringLiteral("screenshots");
        return runShotMode(repository, dir);
    }

    // 登录 → 主界面 → 注销后回到登录，循环直到用户关闭窗口
    while (true) {
        LoginDialog login(&repository);
        if (login.exec() != QDialog::Accepted) break;

        MainWindow window(&repository, login.account());
        window.show();
        app.exec();

        if (!window.switchAccountRequested()) break;
    }
    return 0;
}
