QT += core gui multimedia
QT -= widgets

CONFIG += console c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = filter_test

DEFINES += ZXING_EXPERIMENTAL_API
INCLUDEPATH += ../src
LIBS += -lZXing

SOURCES += filter_test.cpp ../src/barcodefilter.cpp ../src/barcodecodec.cpp
HEADERS += ../src/barcodefilter.h ../src/barcodecodec.h
