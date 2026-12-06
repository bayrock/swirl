QT += core gui qml quick quickcontrols2 sql network

CONFIG += c++17 release
TARGET = swirl
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/cli.h \
    src/gear.h \
    src/markup.h \
    src/overlay.h \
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
    src/gear.cpp \
    src/markup.cpp \
    src/overlay.cpp \
    src/loglocator.cpp \
    src/logtailer.cpp \
    src/parser.cpp \
    src/session.cpp \
    src/store.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc

# The overlay sits above a fullscreen game through the Wayland layer-shell
# protocol (Hyprland, niri, Sway, KDE). Without layer-shell-qt it falls back
# to an ordinary always-on-top window, which compositors may ignore.
exists(/usr/include/LayerShellQt/window.h) {
    DEFINES += SWIRL_LAYER_SHELL
    LIBS += -lLayerShellQtInterface
}
