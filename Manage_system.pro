QT += widgets

CONFIG += c++17

# 说明（B 同学的改动）：
#   1. 界面全部用代码构建，不再使用 mainwindow.ui，避免多人协作时的冲突；
#   2. 去掉了 TRANSLATIONS / lrelease / embed_translations —— 工程路径含中文时
#      qmake 生成的 qrc 会被 rcc 判为编码错误，且当前界面本身就是中文，无需翻译。

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    logindialog.cpp \
    studentpage.cpp \
    teacherpage.cpp \
    adminpage.cpp \
    uihelpers.cpp \
    repository.cpp

HEADERS += \
    mainwindow.h \
    logindialog.h \
    studentpage.h \
    teacherpage.h \
    adminpage.h \
    uihelpers.h \
    model.h \
    repository.h

# 默认规则（部署用）
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
