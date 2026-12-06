QT += core gui qml quick quickcontrols2 sql network testlib
CONFIG += c++17 testcase
TARGET = swirl_tests
TEMPLATE = app

INCLUDEPATH += ../src
DEFINES += SWIRL_FIXTURES=\\\"$$PWD/fixtures\\\"

HEADERS += \
    ../src/backend.h ../src/gear.h ../src/markup.h ../src/loglocator.h ../src/logtailer.h ../src/parser.h \
    ../src/session.h ../src/store.h ../src/theme.h ../src/translator.h
SOURCES += swirl_tests.cpp \
    ../src/backend.cpp ../src/gear.cpp ../src/markup.cpp ../src/loglocator.cpp ../src/logtailer.cpp ../src/parser.cpp \
    ../src/session.cpp ../src/store.cpp ../src/theme.cpp ../src/translator.cpp

RESOURCES += ../src/core.qrc
