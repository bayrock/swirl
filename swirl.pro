QT += core gui qml quick quickcontrols2 sql

CONFIG += c++17 release
TARGET = swirl
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/cli.h \
    src/loglocator.h \
    src/logtailer.h \
    src/parser.h \
    src/session.h \
    src/store.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/cli.cpp \
    src/loglocator.cpp \
    src/logtailer.cpp \
    src/parser.cpp \
    src/session.cpp \
    src/store.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
