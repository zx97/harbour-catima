/*
 * Manual sandbox check.
 *
 * Run it under Sailjail to see which paths and permissions the application
 * really gets, without going through the UI:
 *
 *   CATIMA_QML_PATH=/usr/share/harbour-catima/qml/tests/sandbox.qml \
 *       sailjail /usr/bin/harbour-catima
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import QtMultimedia 5.0
import Sailfish.Silica 1.0

ApplicationWindow {
    id: app
    initialPage: Component { Page { } }

    property string exportPath: "/home/defaultuser/Downloads/harbour-catima-sandbox.zip"

    Camera {
        id: camera
    }

    Timer {
        interval: 1200
        running: true
        onTriggered: {
            console.log("SANDBOX dataDir=" + CardStore.dataDir());
            console.log("SANDBOX database=" + CardStore.databasePath()
                        + " cards=" + CardStore.cardCount()
                        + " images=" + CardStore.imagePath(1, "icon"));
            console.log("SANDBOX settings keepScreenOn=" + AppSettings.keepScreenOn);
            console.log("SANDBOX camera availability=" + camera.availability
                        + " error=" + camera.errorCode
                        + " devices=" + QtMultimedia.availableCameras.length);

            // Writing to Downloads proves the UserDirs permission.
            var exported = CatimaIO.exportArchive(app.exportPath);
            console.log("SANDBOX export " + app.exportPath + " -> " + exported
                        + " " + CatimaIO.lastMessage + " " + CatimaIO.lastError);

            // Reading it back proves the same directory is readable.
            console.log("SANDBOX import -> " + CatimaIO.importFile(app.exportPath)
                        + " " + CatimaIO.lastMessage + " " + CatimaIO.lastError);

            Qt.quit();
        }
    }
}
