# Host build of the barcode codec tests.
#
# Sailfish ships zxing-cpp; on a Linux host build it separately and point
# ZXING_PREFIX at the install prefix:
#   ZXING_PREFIX=/path/to/zxing-install qmake6 barcode_tests.pro

QT += core gui
QT -= widgets

CONFIG += console c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = barcode_test

ZXING_PREFIX = $$(ZXING_PREFIX)

DEFINES += ZXING_EXPERIMENTAL_API
INCLUDEPATH += ../src
LIBS += -lZXing
!isEmpty(ZXING_PREFIX) {
    INCLUDEPATH += $$ZXING_PREFIX/include
    LIBS = -L$$ZXING_PREFIX/lib64 -L$$ZXING_PREFIX/lib $$LIBS
    QMAKE_RPATHDIR += $$ZXING_PREFIX/lib64 $$ZXING_PREFIX/lib
}

SOURCES += \
    barcode_test.cpp \
    ../src/barcodecodec.cpp \
    ../src/barcodedecoder.cpp
HEADERS += \
    ../src/barcodecodec.h \
    ../src/barcodedecoder.h
