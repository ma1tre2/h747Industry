QT += widgets
CONFIG += c++11
TEMPLATE = app
TARGET = h747Industry
INCLUDEPATH += ../../shared/protocol
SOURCES += app/main.cpp \
           ../../shared/protocol/heartbeat.c
HEADERS += ../../shared/protocol/heartbeat.h
msvc:QMAKE_CXXFLAGS += /utf-8
win32-g++:QMAKE_CFLAGS += -std=gnu11
