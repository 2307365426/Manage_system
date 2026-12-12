# 学生成绩管理系统（C++ / Qt 6）

面向对象程序设计课程实践项目，三人分工：**数据层（A）** / **界面层（B）** / **业务层（C）**。
仓库当前包含 A 的数据层与 B 的界面层，业务层接口位置已预留（见 [B部分交付说明.md](B部分交付说明.md)）。

---

## 1. 环境要求

| 项目 | 版本 | 说明 |
|---|---|---|
| Qt | 6.x（开发验证：6.12.0 MinGW 64-bit） | 只需 widgets 模块 |
| 编译器 | MinGW 13.1 或 MSVC 2019/2022 | C++17 |
| 构建 | qmake + mingw32-make（或 Qt Creator） | 无需 CMake |

## 2. 构建与运行

**方式一：一键脚本**

```bat
build_qt.bat
build\release\Manage_system.exe
```

脚本里写死了 Qt 路径，若你的安装位置不同，改文件开头的 `QTDIR` / `MINGWDIR` 即可。

**方式二：Qt Creator**

用 Qt Creator 打开 `Manage_system.pro`，选择 MinGW 套件，直接 Ctrl+R。

**方式三：命令行**

```bat
set PATH=C:\Qt\6.12.0\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%
mkdir build & cd build
qmake ..\Manage_system.pro -spec win32-g++
mingw32-make -j8
release\Manage_system.exe
```

### 演示账号

| 角色 | 账号 | 密码 | 说明 |
|---|---|---|---|
| 学生 | `20250001` | `123456` | 张三，软件2501 |
| 教师 | `t01` | `123456` | 王老师，软件2501 班主任 |
| 超级管理员 | `admin` | `123456` | 全部权限 |

首次运行会在可执行文件同级的 `data/` 目录生成示例数据（1 个班级、5 门科目、6 名学生、8 个账号）。
`data/` 是运行时数据，已写入 `.gitignore`，不会提交到仓库。

## 3. 功能

**登录**
- 账号密码校验、禁用账号拦截、错误提示、回车登录、显示密码、记住上次账号
- 登录成功后按角色进入不同主界面（角色跳转）；主界面「注销」可返回登录界面重新登录
- 主界面顶部可「修改密码」（三类角色通用）

**学生端**（只读）
- 个人信息卡片：学号、姓名、性别、年级、班级、联系方式
- 我的成绩表：科目、满分、成绩、班级名次、状态；底部显示总分与平均分
- 学业统计：绩点、班级总分排名、平均分排名
- 学业排名页：班级总分排名表 + 我的单科名次表
- 导出个人成绩报表（TXT）

**教师端**（本班范围）
- 班级学生名单，支持学号/姓名模糊检索，实时显示匹配人数
- 选中学生查看其各科成绩（含班级名次）、录入/修改成绩（满分随科目自动调整）
- 成绩录入走业务层统一校验：0 ~ 科目满分，非法值拦截并提示
- 编辑本班学生备案信息
- 批量导入成绩：逐行校验，输出「成功 / 失败 / 跳过」明细
- 导出成绩单、导出学生名单
- 排名与统计：总分排名、单科排名、班级统计三个标签页，支持按总分/平均分切换排序
- 导出排名表、导出统计报表（TXT）
- 分数段筛选：按科目和分数区间筛选学生

**管理员端**（最高权限）
- 账号管理：单个与批量新增、删除、启用/禁用、重置密码、修改角色；全部重置密码
- 学生管理：新增、编辑、删除（删除级联清理成绩与账号）
- 班级与科目：增删班级、增删科目（删除科目级联清理成绩）
- 操作日志：按操作者 / 关键字 / 时间段检索，导出 TXT，权限化清空与清理旧日志
- 数据与备份：数据概览、备份、还原、批量导入导出
- 数据可视化：班级成绩分布饼图、分数段柱状图、各科平均分柱状图
- 导出班级统计报表（TXT）

## 4. 目录结构

```
Manage_system.pro        qmake 工程文件
main.cpp                 入口：登录 → 主窗口 → 注销重登；另有 --selftest / --shot
mainwindow.h/.cpp        主窗口框架：顶部信息栏、角色页面装配、注销
logindialog.h/.cpp       登录窗口
studentpage.h/.cpp       学生端界面
teacherpage.h/.cpp       教师端界面
adminpage.h/.cpp         管理员端界面（5 个标签页）
uihelpers.h/.cpp         公共 UI：样式表、表格、弹窗、通用表单对话框
business.h/.cpp          业务层：成绩校验、排名、统计、绩点、分数段筛选、导入明细（C）
logservice.h/.cpp        日志体系：分类记录、检索、导出、权限化清空（C）
chartdialog.h/.cpp       数据可视化：饼图 / 柱状图（C，Qt Charts）
model.h                  实体类（A）
repository.h/.cpp        数据层：CSV 读写与增删改查（A）
build_qt.bat             一键编译脚本
screenshots/             界面截图（--shot 生成，可直接用于实验报告）
docs/                    交付文档、界面设计预览 PDF、需求说明书
```

源码按 qmake 工程的组织方式平铺在仓库根目录（`.pro` 中直接引用），
新增源文件时记得同步修改 `Manage_system.pro` 的 `SOURCES` / `HEADERS`。

## 5. 数据文件

位于可执行文件同级 `data/` 目录，UTF-8 CSV，修改即写盘：

| 文件 | 字段 |
|---|---|
| `students.csv` | id,name,gender,grade,className,phone |
| `teachers.csv` | id,name,className |
| `classes.csv` | name,grade |
| `subjects.csv` | name,fullScore |
| `scores.csv` | studentId,subject,value |
| `accounts.csv` | username,role,password,enabled,linkId（role：0 学生 / 1 教师 / 2 管理员） |
| `logs.csv` | time,user,action |

导入导出文件均带 UTF-8 BOM，Excel 打开不乱码。

## 6. 自测与截图

```bat
Manage_system.exe --selftest          :: 校验数据加载与登录逻辑，结果写入 selftest.log
Manage_system.exe --shot screenshots  :: 生成登录/三种角色/各标签页/表单的界面截图
```

两个模式都不会弹出交互窗口，适合改完代码后快速回归。

## 7. 交付文档

| 文件 | 内容 |
|---|---|
| [B部分交付说明.md](B部分交付说明.md) | 界面层完成情况、与数据层的接口、给业务层的接入点 |
| [docs/界面设计预览.pdf](docs/界面设计预览.pdf) | 12 页界面预览（截图 + 设计说明） |
| [docs/界面设计预览.docx](docs/界面设计预览.docx) | 上表的可编辑版本（用 Word 改完重新导出 PDF） |
| [docs/build_ui_preview.py](docs/build_ui_preview.py) | 生成上述 PDF 的排版脚本（在项目根目录执行） |

## 8. 已知限制

- 密码为明文存储（A 的数据层设计），正式项目应做散列；
- 绩点采用得分率折算的五分制（90% 以上 4.0~5.0，60%~90% 为 2.0~4.0，不及格 0），非标准 GPA 算法；
- 分数段按满分比例切分（90%/80%/70%/60%），适配满分不是 100 的科目；
- 日志清空后只保留一条审计记录，其余记录不可恢复。
