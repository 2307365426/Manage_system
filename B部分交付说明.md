# B 部分（界面与框架）交付说明

> 分工依据：三人协作方案 —— A 数据与模型、B 界面与框架、C 业务与进阶功能。
> 本文件说明 B 完成了什么、怎么和 A 的代码对接、以及 C 应该在哪里接入，便于三人合并。

---

## 1. 完成情况对照

| 分工要求 | 实现文件 | 说明 |
|---|---|---|
| 登录窗口 | `logindialog.h/.cpp` | 账号密码校验、禁用拦截、错误提示、回车登录、显示密码、记住上次账号 |
| 三个角色的主界面 | `mainwindow.h/.cpp` + `studentpage` / `teacherpage` / `adminpage` | 顶部信息栏（系统名、角色徽章、当前用户、注销）+ 角色专属页面 |
| 表格显示 | `uihelpers.h/.cpp` | `ui::createTable` / `appendRow` 统一表格风格：只读、整行选择、斑马纹、列宽自适应、固定行高 |
| 弹窗提示 | `uihelpers.h/.cpp` | `info` / `warn` / `error` / `confirm` 四类提示，删除等破坏性操作二次确认 |
| 角色跳转 | `main.cpp` + `MainWindow::logout` | 登录 → 按 `Account::role` 装配页面 → 注销回登录 → 可换账号再登录 |
| 修改本人密码 | `MainWindow::changePassword` | 原密码比对、两次输入一致、不少于 6 位，调 A 的 `setPassword` |
| 不写业务规则 | 全部界面类 | 只调用 `Repository` 的存取接口；成绩合法性、排名统计、日志策略留给 C |

**额外顺手做的**：统一 QSS 样式、通用表单对话框 `FormDialog`（新增/编辑类操作不再各写一个对话框）、
`--selftest` 自测与 `--shot` 界面截图模式。

代码规模：界面层（B）约 2470 行，A 的数据层约 1000 行未做任何改动。

---

## 2. 文件与职责

```
main.cpp            程序入口：初始化数据 → 登录循环 → 角色跳转；--selftest / --shot
mainwindow.*        主窗口框架 + 角色装配 + 注销
logindialog.*       登录窗口
studentpage.*       学生端：个人信息卡 + 本人成绩表
teacherpage.*       教师端：本班名单（检索）+ 成绩详情 + 录入/编辑入口 + 导入导出
adminpage.*         管理员端：账号 / 学生 / 班级与科目 / 操作日志 / 数据与备份（5 个标签页）
uihelpers.*         公共件：样式表、表格、弹窗、FormDialog、身份展示辅助
```

阅读顺序建议：`main.cpp` → `mainwindow.cpp` → `uihelpers.h` → 三个页面。

---

## 3. 界面层只调用了 A 的这些接口

| 场景 | 使用的方法 |
|---|---|
| 登录校验 | `findAccount()`、`Account::password/enabled/role` |
| 学生端 | `findStudent()`、`scoresOf()`、`subjects()` |
| 教师端 | `findTeacher()`、`studentsOfClass()`、`scoresOf()`、`setScore()`、`updateStudent()` |
| 管理员 | `accounts()`、`students()`、`classes()`、`subjects()`、`logs()` 及对应 add/update/remove/setPassword/setEnabled/setRole |
| 批量 | `importStudentsCsv` / `importScoresCsv` / `exportStudentsCsv` / `exportScoresCsv` / `backupTo` / `restoreFrom` |
| 日志 | `log(user, action)` |

界面层没有任何 `QFile` 读写、没有任何 CSV 解析——文件细节全部封装在 A 的 `Repository` 里。

---

## 4. 给 C 的接入点（重要）

以下位置已留好入口与注释，C 只需替换实现，界面不用改结构：

| # | 功能 | 位置 | 现状 | 建议做法 |
|---|---|---|---|---|
| 1 | 成绩合法性校验（0 ~ 科目满分） | `teacherpage.cpp:256` | 靠 `QDoubleSpinBox` 的上下限兜底，`TODO(C)` 已标注 | 在业务层加 `validateScore(studentId, subject, value, &err)`，界面调用后按返回值提示 |
| 2 | 导入成绩的逐行校验与错误明细 | `teacherpage.cpp:338` | 直接使用 A 的 `importScoresCsv` | 业务层包装一层，返回「成功 N 条 / 失败 M 条 + 明细」 |
| 3 | 班级排名与统计 | `teacherpage.cpp:116-119` | 按钮已就位，点击提示"功能待接入"（`ui::pendingFeature`） | 新建排名/统计窗口或右侧面板，数据用 `scoresOfClass()` |
| 4 | 绩点与班级排名（学生端） | `studentpage.cpp` `loadScores()` 末尾 | 汇总行只显示总分/平均分，并注明"绩点与班级排名由业务层统计后显示" | 用同一套 `Statistics` 结果填充该 QLabel |
| 5 | 图表（柱状图/饼图） | 待新增 | 无 | 教师端或学生端加 `QChartView`，数据源 `scoresOfClass()` + 分数段统计 |
| 6 | 日志体系（采集规则/审计） | `logindialog.cpp:195`、`mainwindow.cpp`、`adminpage.cpp` | 登录、注销、账号增删改已调用 `repo->log()`，规则待统一 | 在业务层集中封装 `logAction(...)`，界面改为调用它 |

### 推荐的业务层接口（C 参考）

```cpp
// businessservice.h  （C 新建）
class BusinessService {
public:
    explicit BusinessService(Repository& repo);

    bool validateScore(const QString& studentId, const QString& subject,
                       double value, QString* error) const;

    struct RankRow { QString studentId, name; double total, average; int rank; };
    QVector<RankRow> rankOfClass(const QString& className, bool byAverage = false) const;

    struct CourseStat { QString subject; int count; double avg, max, min, passRate; };
    QVector<CourseStat> classStats(const QString& className) const;

    double gpaOf(const QString& studentId) const;
};
```

界面侧改一行即可接入，例如成绩录入：

```cpp
// 现在（teacherpage.cpp）
if (!m_repo->setScore(studentId, subject, value)) { ... }

// 接入后
QString err;
if (!m_business->validateScore(studentId, subject, value, &err)) { ui::warn(this, err); return; }
m_repo->setScore(studentId, subject, value);
```

---

## 5. 界面设计约定

**布局**
- 主窗口：顶部 66px 信息栏 + 角色页面；最小尺寸 980×640，记忆上次窗口大小
- 学生端：信息卡在上，成绩卡占满剩余空间
- 教师端：左右分栏（`QSplitter`，3:2），左名单右成绩，底部批量操作
- 管理员端：5 个标签页，操作按钮固定在表格下方

**视觉**
- 统一 QSS：主色 `#2f6fed`，卡片白底圆角 + 1px 边框，表格斑马纹
- 字体：微软雅黑，13px；关键数值加粗
- 所有破坏性操作（删除账号/学生/科目/班级、还原数据、清空）均二次确认

**交互**
- 表格只读，靠按钮触发编辑，避免误改
- 表格选中行为整行单选，右侧详情随选中项联动
- 列表为空时按钮自动禁用（如教师端未选中学生时"录入/修改成绩"不可点）
- 错误提示区分：表单校验用内联红字（登录），操作结果用弹窗

---

## 6. 构建、自测与截图

```bat
build_qt.bat                                  :: 编译
build\release\Manage_system.exe               :: 运行
build\release\Manage_system.exe --selftest    :: 自测，结果写入 selftest.log
build\release\Manage_system.exe --shot screenshots   :: 生成界面截图
```

自测覆盖：示例数据加载、三类账号存在性、班级/成绩查询、错误密码与不存在账号被拒绝、
正确密码登录及角色判定、三种角色主界面构造。当前全部通过。

`--shot` 生成 `screenshots/` 下 9 张图（登录、学生、教师、管理员 5 个标签页、表单对话框），
可直接用于实验报告"界面展示"章节。

---

## 7. 已知限制 / 后续可做

1. 业务层未接入，排名、统计、图表、成绩校验仍是占位（见第 4 节）；
2. 密码明文存储，属数据层设计，若要改需 A 配合；
3. 管理员"新增学生"只建档案，不自动建账号（账号在"账号管理"里单独创建），
   若希望一步完成，可在业务层加"建学生 + 建账号"的组合操作；
4. 界面未做多分辨率适配（当前按 1200×780 设计，最小 980×640 可用）。

---

## 8. 合并到小组仓库时请注意

本次交付只包含 B 负责的文件；A 的 `model.h`、`repository.h/.cpp` 没有改动，也不在本文件夹内。
合并时按同目录的 `交付清单.md` 操作，简述如下：

- **新增**：`logindialog.*`、`studentpage.*`、`teacherpage.*`、`adminpage.*`、`uihelpers.*`、
  `build_qt.bat`、`.gitignore`、`screenshots/`、`docs/`；
- **覆盖**：`main.cpp`、`mainwindow.h`、`mainwindow.cpp`、`Manage_system.pro`、`README.md`；
- **删除**：`mainwindow.ui`（界面已改为代码构建）、`Manage_system_zh_CN.ts`（空翻译文件，`CONFIG += lrelease` 已移除）；
- **重命名**：仓库若仍是 `gitignore.txt`，改名为 `.gitignore`，否则 `data/`（含账号密码）和 `build/` 会被提交。
