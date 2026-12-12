QT += widgets charts

CONFIG += c++17

# 说明：
#   B：界面全部用代码构建，不使用 mainwindow.ui；去掉 TRANSLATIONS / lrelease，
#      工程路径含中文时 rcc 会把生成的 qrc 判为编码错误。
#   C：新增 business.*（业务层）与 logservice.*（日志体系），并启用 charts 模块
#      用于“数据可视化统计分析”（饼图 / 柱状图）。

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    logindialog.cpp \
    studentpage.cpp \
    teacherpage.cpp \
    adminpage.cpp \
    uihelpers.cpp \
    repository.cpp \
    business.cpp \
    logservice.cpp \
    chartdialog.cpp

HEADERS += \
    mainwindow.h \
    logindialog.h \
    studentpage.h \
    teacherpage.h \
    adminpage.h \
    uihelpers.h \
    model.h \
    repository.h \
    business.h \
    logservice.h \
    chartdialog.h

# 默认规则（部署用）
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
