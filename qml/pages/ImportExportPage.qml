/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    id: page

    property string statusText
    property bool statusIsError: false
    property string shareLink
    property string pendingImportPath
    property string passwordError

    function report(success, text) {
        statusIsError = !success;
        statusText = text;
    }

    function startImport(path) {
        if (path === undefined || path === "") {
            return;
        }
        var ok = CatimaIO.importFile(path);
        console.log("IMPORT result=" + ok + " passwordRequired="
                    + CatimaIO.passwordRequired + " error=" + CatimaIO.lastError);
        if (ok) {
            page.pendingImportPath = "";
            page.passwordError = "";
            page.report(true, CatimaIO.lastMessage);
        } else if (CatimaIO.passwordRequired) {
            page.pendingImportPath = path;
            page.passwordError = "";
            passwordDialogDelay.restart();
        } else {
            page.pendingImportPath = "";
            page.report(false, CatimaIO.lastError);
        }
    }

    function retryWithPassword() {
        if (page.pendingImportPath === "") {
            return;
        }
        var ok = CatimaIO.importFileWithPassword(page.pendingImportPath,
                                                 passwordField.text);
        if (ok) {
            page.pendingImportPath = "";
            page.passwordError = "";
            passwordField.text = "";
            page.report(true, CatimaIO.lastMessage);
        } else if (CatimaIO.passwordRequired) {
            page.passwordError = qsTr("Wrong password");
            passwordField.text = "";
            reopenPasswordTimer.restart();
        } else {
            page.pendingImportPath = "";
            page.report(false, CatimaIO.lastError);
        }
    }

    Component {
        id: importPicker
        FilePickerPage {
            title: qsTr("Import from")
            nameFilters: [ "*.zip", "*.csv", "*.db", "*" ]
            onSelectedContentPropertiesChanged: {
                var path = selectedContentProperties.filePath;
                if (path === undefined) {
                    return;
                }
                console.log("IMPORT selected path=" + path);
                page.pendingImportPath = path;
                importDelay.restart();
            }
        }
    }

    Component {
        id: exportPicker
        FolderPickerPage {
            dialogTitle: qsTr("Export to")
            onSelectedPathChanged: {
                if (selectedPath === "") {
                    return;
                }
                var name = "catima-export-"
                        + Qt.formatDateTime(new Date(), "yyyyMMdd-HHmmss") + ".zip";
                console.log("EXPORT selected dir=" + selectedPath);
                var ok = CatimaIO.exportArchive(selectedPath + "/" + name);
                page.report(ok, ok ? qsTr("Exported to %1").arg(selectedPath + "/" + name)
                                   : CatimaIO.lastError);
            }
        }
    }

    Timer {
        id: importDelay
        interval: 450
        onTriggered: page.startImport(page.pendingImportPath)
    }

    Timer {
        id: passwordDialogDelay
        interval: 700
        onTriggered: passwordDialog.open()
    }

    Timer {
        id: reopenPasswordTimer
        interval: 400
        onTriggered: passwordDialog.open()
    }

    Connections {
        target: CatimaIO
        onImportFinished: {
            if (!success && CatimaIO.passwordRequired) {
                return;
            }
            page.report(success, success ? CatimaIO.lastMessage : CatimaIO.lastError);
        }
        onExportFinished: page.report(success, success ? CatimaIO.lastMessage
                                                       : CatimaIO.lastError)
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                width: parent.width
                title: qsTr("Import / export")
                description: qsTr("Compatible with Catima on Android")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.statusText
                visible: page.statusText !== ""
                color: page.statusIsError ? Theme.highlightColor : Theme.primaryColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: qsTr("Import") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("A Catima export ZIP (optionally password-protected), a bare catima.csv, or a Catima.db file copied from Android.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Button {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Choose a file")
                onClicked: pageStack.push(importPicker)
            }

            SectionHeader { text: qsTr("Catima sharing link") }

            TextArea {
                id: linkField
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: Theme.itemSizeLarge * 3
                placeholderText: qsTr("https://catima.app/share#…")
                text: page.shareLink
                onTextChanged: page.shareLink = text
            }

            Button {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Import the link")
                enabled: page.shareLink.trim() !== ""
                onClicked: {
                    var id = CatimaIO.importShareUrl(page.shareLink);
                    if (id > 0) {
                        page.report(true, qsTr("Card imported"));
                        page.shareLink = "";
                        linkField.text = "";
                    } else {
                        page.report(false, CatimaIO.lastError);
                    }
                }
            }

            SectionHeader { text: qsTr("Export") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("The archive can be imported by Catima on Android, and by another harbour-catima.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Button {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Export a ZIP archive")
                onClicked: pageStack.push(exportPicker)
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Storage: %1").arg(CardStore.databasePath())
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }

    Dialog {
        id: passwordDialog
        canAccept: passwordField.text.length > 0
        onAccepted: page.retryWithPassword()
        onRejected: {
            page.pendingImportPath = "";
            page.passwordError = "";
            passwordField.text = "";
        }

        Column {
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Protected archive")
                acceptText: qsTr("Import")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("This Catima export is password-protected. Enter the password used on Android.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            TextField {
                id: passwordField
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                label: qsTr("Password")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.passwordError
                visible: page.passwordError !== ""
                color: Theme.highlightColor
                wrapMode: Text.Wrap
            }
        }
    }

}
