# harbour-catima — native Sailfish OS loyalty card wallet
#
# Copyright (C) 2026
# SPDX-License-Identifier: GPL-3.0-or-later

TARGET = harbour-catima

CONFIG += c++17 lrelease
CONFIG += link_pkgconfig

QT += core gui qml sql multimedia network

# Stock Sailfish 5.2 does not ship the QtQuick development headers. A local
# copy of the Qt 5.6.3 public headers is used for compiling QQuickView.
# On the SDK or OBS the system headers are used instead.
QTQUICK_LOCAL = $$(HOME)/qtquick-headers
exists($$QTQUICK_LOCAL/usr/include) {
    INCLUDEPATH += $$QTQUICK_LOCAL/usr/include
    LIBS += -L$$QTQUICK_LOCAL/usr/lib
}

PKGCONFIG += zxing

# libsailfishapp-devel is installed on the device; its pkg-config file has an
# unsatisfied Requires (qdeclarative5-boostable) that is not needed to build.
INCLUDEPATH += /usr/include/sailfishapp
LIBS += -lsailfishapp

# zxing-cpp 2.x exposes its encoder under this flag. Sailfish ships the
# headers already enabled; defining it is required for a stock 2.3 build.
DEFINES += ZXING_EXPERIMENTAL_API

# zxing-cpp 2.x headers need C++17; qmake 5.6 does not know CONFIG+=c++17.
QMAKE_CXXFLAGS += -std=c++17

# Sailfish's launcher (invoker/booster) expects a position-independent
# executable, and QtGui already pulls libGLESv2: do not add a second,
# eager dependency on it.
QMAKE_CXXFLAGS += -fPIE
QMAKE_LFLAGS += -pie -Wl,--as-needed

SOURCES += \
    src/main.cpp \
    src/card.cpp \
    src/carddatabase.cpp \
    src/catimaio.cpp \
    src/ziparchive.cpp \
    src/barcodecodec.cpp \
    src/barcodefilter.cpp \
    src/barcoderenderer.cpp \
    src/barcodedecoder.cpp \
    src/appsettings.cpp \
    src/imagefetcher.cpp

HEADERS += \
    src/card.h \
    src/carddatabase.h \
    src/catimaio.h \
    src/ziparchive.h \
    src/barcodecodec.h \
    src/barcodefilter.h \
    src/barcoderenderer.h \
    src/barcodedecoder.h \
    src/appsettings.h \
    src/imagefetcher.h \
    src/paths.h

LIBS += -lQt5Quick -lcrypto -lz

target.path = /usr/bin
INSTALLS += target

qml.files = qml
qml.path = /usr/share/harbour-catima
INSTALLS += qml

TRANSLATIONS += \
    translations/harbour-catima-de.ts \
    translations/harbour-catima-fr.ts \
    translations/harbour-catima-it.ts \
    translations/harbour-catima-es.ts \
    translations/harbour-catima-pl.ts

translations.files = $$PWD/translations/*.qm
translations.path = /usr/share/harbour-catima/translations
INSTALLS += translations

DISTFILES += \
    qml/harbour-catima.qml \
    qml/cover/CoverPage.qml \
    qml/pages/CardListPage.qml \
    qml/pages/CardPage.qml \
    qml/pages/CardEditPage.qml \
    qml/pages/ScanPage.qml \
    qml/pages/GroupsPage.qml \
    qml/pages/ImportExportPage.qml \
    qml/pages/CardGroupsPage.qml \
    qml/pages/SettingsPage.qml \
    qml/pages/AboutPage.qml \
    qml/pages/ImagePage.qml \
    qml/components/BarcodeView.qml \
    harbour-catima.desktop \
    rpm/harbour-catima.spec

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256
