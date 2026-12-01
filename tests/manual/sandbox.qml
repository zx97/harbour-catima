/*
 * Sandbox check that never touches the real wallet.
 *
 * It runs against a scratch database inside the application's own data
 * directory (CATIMA_DATA_DIR=.../catima/sandboxtest) and refuses to continue
 * if the override did not survive the sandbox, so an import can never
 * duplicate the user's cards.
 */
import QtQuick 2.0
import QtMultimedia 5.6
import Sailfish.Silica 1.0

ApplicationWindow {
    id: app
    initialPage: Component { Page { } }

    property string exportPath: "/home/defaultuser/Downloads/harbour-catima-sbx.zip"

    Camera {
        id: camera
    }

    function run() {
        var dir = CardStore.dataDir();
        console.log("SBX dir=" + dir
                    + " org=" + Qt.application.organization
                    + " app=" + Qt.application.name);
        if (dir.indexOf("sandboxtest") < 0) {
            console.log("SBX ABORT: refusing to write to the real wallet");
            Qt.quit();
            return;
        }

        var cameras = (typeof QtMultimedia !== "undefined")
                ? QtMultimedia.availableCameras.length : -1;
        console.log("SBX camera availability=" + camera.availability
                    + " error=" + camera.errorCode
                    + " cameras=" + cameras);
        console.log("SBX before cards=" + CardStore.cardCount());

        // Write into ~/Downloads: proves the UserDirs permission.
        var exported = CatimaIO.exportArchive(app.exportPath);
        console.log("SBX export=" + exported + " msg=[" + CatimaIO.lastMessage
                    + "] err=[" + CatimaIO.lastError + "]");

        // Read the same file back: proves the directory is readable too.
        var imported = CatimaIO.importFile(app.exportPath);
        console.log("SBX import=" + imported + " msg=[" + CatimaIO.lastMessage
                    + "] err=[" + CatimaIO.lastError + "]");
        console.log("SBX after cards=" + CardStore.cardCount());

        Qt.quit();
    }

    Timer {
        interval: 1200
        running: true
        onTriggered: app.run()
    }
}
