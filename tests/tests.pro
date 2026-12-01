QT += core gui sql
QT -= widgets

CONFIG += console c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = logic_test

INCLUDEPATH += ../src
SOURCES += \
    logic_test.cpp \
    ../src/card.cpp \
    ../src/carddatabase.cpp \
    ../src/catimaio.cpp \
    ../src/ziparchive.cpp \
    ../src/appsettings.cpp
HEADERS += \
    ../src/card.h \
    ../src/carddatabase.h \
    ../src/catimaio.h \
    ../src/ziparchive.h \
    ../src/appsettings.h

LIBS += -lz -lcrypto
