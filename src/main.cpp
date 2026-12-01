/*
 * harbour-catima — native Sailfish OS loyalty card wallet.
 *
 * The UI is a Silica ApplicationWindow loaded through SailfishApp, which
 * performs the view/window setup lipstick expects. Barcodes are rendered to
 * PNG files by BarcodeRenderer and shown by the QML BarcodeView item.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <sailfishapp.h>

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QQmlContext>
#include <QScopedPointer>
#include <QTranslator>
#include <QTimer>
#include <QUrl>
#include <QtQuick/qquickitem.h>
#include <QtQuick/qquickview.h>
#include <QtQml/qqmlerror.h>

#include "appsettings.h"
#include "barcodedecoder.h"
#include "barcodefilter.h"
#include "barcoderenderer.h"
#include "carddatabase.h"
#include "catimaio.h"
#include "imagefetcher.h"

static void installAppTranslator(QGuiApplication &application)
{
    const QString directory = QStringLiteral("/usr/share/harbour-catima/translations");
    QTranslator *translator = new QTranslator(&application);
    QStringList languages;
    const QByteArray forcedLanguage = qgetenv("CATIMA_LANG");
    if (!forcedLanguage.isEmpty()) {
        languages << QString::fromLocal8Bit(forcedLanguage);
    } else {
        languages = QLocale::system().uiLanguages();
    }
    for (int i = 0; i < languages.size(); ++i) {
        QString locale = languages.at(i);
        locale.replace(QLatin1Char('-'), QLatin1Char('_'));
        if (translator->load(QStringLiteral("harbour-catima-%1").arg(locale), directory)
                || translator->load(QStringLiteral("harbour-catima-%1")
                                    .arg(locale.left(2)), directory)) {
            application.installTranslator(translator);
            return;
        }
    }
}

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> application(SailfishApp::application(argc, argv));

    // The sandbox paths are computed in src/paths.h. applicationName() is left
    // alone on purpose: SailfishApp::pathTo() uses it to find the QML tree.
    QCoreApplication::setOrganizationName(QStringLiteral("org.catima.sailfish"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    installAppTranslator(*application);

    CardDatabase database;
    const bool opened = database.open();

    CatimaIO io(&database);
    ImageFetcher imageFetcher(&database);
    BarcodeDecoder decoder;
    BarcodeRenderer renderer;
    AppSettings appSettings;

    qmlRegisterType<BarcodeFilter>("harbour.catima", 1, 0, "BarcodeFilter");

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("CardStore"), &database);
    view->rootContext()->setContextProperty(QStringLiteral("CatimaIO"), &io);
    view->rootContext()->setContextProperty(QStringLiteral("ImageFetcher"), &imageFetcher);
    view->rootContext()->setContextProperty(QStringLiteral("BarcodeDecoder"), &decoder);
    view->rootContext()->setContextProperty(QStringLiteral("BarcodeRenderer"), &renderer);
    view->rootContext()->setContextProperty(QStringLiteral("AppSettings"), &appSettings);
    view->rootContext()->setContextProperty(QStringLiteral("databaseOpened"), opened);

    QUrl qmlUrl;
    const QString qmlPath = QString::fromLocal8Bit(qgetenv("CATIMA_QML_PATH"));
    if (qmlPath.isEmpty()) {
        qmlUrl = SailfishApp::pathTo(QStringLiteral("qml/harbour-catima.qml"));
    } else {
        QString path = qmlPath;
        if (QFileInfo(path).isDir()) {
            path = QDir(path).filePath(QStringLiteral("harbour-catima.qml"));
        }
        qmlUrl = QUrl::fromLocalFile(path);
    }

    view->setSource(qmlUrl);
    if (view->status() == QQuickView::Error) {
        const QList<QQmlError> errors = view->errors();
        for (int i = 0; i < errors.size(); ++i) {
            qWarning() << "QML error:" << errors.at(i).toString();
        }
        return 1;
    }

    // Debug hook: render the QML to a PNG and exit.
    const QByteArray screenshotPath = qgetenv("CATIMA_SCREENSHOT");
    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(2000, view.data(), [&view, screenshotPath]() {
            const QImage image = view->grabWindow();
            qWarning() << "screenshot" << image.size()
                       << image.save(QString::fromLocal8Bit(screenshotPath), "PNG");
            QCoreApplication::quit();
        });
    }

    view->showFullScreen();
    return application->exec();
}
