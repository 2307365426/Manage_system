#ifndef MODEL_H
#define MODEL_H

#include <QString>

// 系统角色：0 学生 / 1 教师 / 2 超级管理员
enum class Role { Student = 0, Teacher = 1, Admin = 2 };

// ---------------- 学生 ----------------
class Student {
public:
    QString id;          // 学号（唯一）
    QString name;        // 姓名
    QString gender;      // 性别
    QString grade;       // 年级，如 2025
    QString className;   // 所属班级
    QString phone;       // 联系方式
};

// ---------------- 教师（班主任） ----------------
class Teacher {
public:
    QString id;          // 工号（唯一）
    QString name;        // 姓名
    QString className;   // 所辖班级
};

// ---------------- 班级 ----------------
class ClassRoom {
public:
    QString name;        // 班级名，如 软件2501
    QString grade;       // 年级，如 2025
};

// ---------------- 科目 ----------------
class Subject {
public:
    QString name;              // 科目名，如 数学
    double fullScore = 100.0;  // 满分
};

// ---------------- 成绩 ----------------
class Score {
public:
    QString studentId;   // 学号
    QString subject;     // 科目
    double value = 0.0;  // 分数
};

// ---------------- 账号 ----------------
class Account {
public:
    QString username;    // 登录名（学生用学号、教师用工号）
    Role role = Role::Student;
    QString password = "123456";
    bool enabled = true;
    QString linkId;      // 关联实体：学生=学号，教师=工号
};

// ---------------- 操作日志 ----------------
class LogRecord {
public:
    QString time;        // 时间 yyyy-MM-dd HH:mm:ss
    QString user;        // 操作者
    QString action;      // 操作内容
};

// 角色转字符串（给界面显示用）
inline QString roleName(Role r) {
    if (r == Role::Student) return "学生";
    if (r == Role::Teacher) return "教师";
    return "超级管理员";
}

#endif // MODEL_H
