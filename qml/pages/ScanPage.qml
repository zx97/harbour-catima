/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import QtMultimedia 5.4
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import harbour.catima 1.0

Page {
    id: page

    property var scanCallback
    property bool delivered: false
    property bool torch: false
    property string errorText
    property var foundCodes: []
    property string pendingPhoto
    property string pendingText
    property string pendingFormat

    allowedOrientations: Orientation.Portrait

    function deliver(text, format) {
        if (delivered) {
            return;
        }
        delivered = true;
        filter.active = false;
        pageStack.pop();
        if (scanCallback !== undefined && scanCallback !== null) {
            scanCallback(text, format);
        }
    }

    function scanFile(path) {
        if (path === undefined || path === "") {
            return;
        }
        var results = BarcodeDecoder.decodeImage(path);
        if (results.length === 0) {
            showError(qsTr("No barcode found in this picture"));
            return;
        }
        if (results.length === 1) {
            deliver(results[0].text, results[0].format);
            return;
        }
        foundCodes = results;
        choiceDialog.open();
    }

    function showError(text) {
        errorText = text;
        errorTimer.restart();
    }

    // Some Sailfish camera drivers report FocusContinuous but only refocus
    // when searchAndLock() is called. Unlock first so the cycle is effective.
    function refocus(x, y) {
        if (x !== undefined && y !== undefined
                && camera.focus.isFocusPointModeSupported(CameraFocus.FocusPointCustom)) {
            camera.focus.focusPointMode = CameraFocus.FocusPointCustom;
            camera.focus.customFocusPoint = Qt.point(
                        Math.max(0, Math.min(1, x / width)),
                        Math.max(0, Math.min(1, y / height)));
        }
        camera.unlock();
        camera.searchAndLock();
    }

    Timer {
        id: errorTimer
        interval: 4000
        onTriggered: page.errorText = ""
    }

    // The picker must be popped before we deliver, otherwise deliver() would
    // pop the picker instead of the scanner page.
    Timer {
        id: photoDelay
        interval: 400
        onTriggered: page.scanFile(page.pendingPhoto)
    }

    // Dialogs are pages too: let them finish closing before deliver() pops
    // the scanner page.
    Timer {
        id: deliverDelay
        interval: 400
        onTriggered: page.deliver(page.pendingText, page.pendingFormat)
    }

    Component {
        id: photoPicker
        FilePickerPage {
            nameFilters: [ "*.png", "*.jpg", "*.jpeg", "*.webp", "*.bmp", "*.gif" ]
            onSelectedContentPropertiesChanged: {
                if (selectedContentProperties.filePath === undefined) {
                    return;
                }
                page.pendingPhoto = selectedContentProperties.filePath;
                photoDelay.restart();
            }
        }
    }

    Camera {
        id: camera
        captureMode: Camera.CaptureViewfinder
        viewfinder.resolution: "1280x720"
        viewfinder.maximumFrameRate: 30
        focus.focusMode: CameraFocus.FocusContinuous
        focus.focusPointMode: CameraFocus.FocusPointAuto

        Component.onCompleted: {
            if (!focus.isFocusModeSupported(CameraFocus.FocusContinuous)) {
                if (focus.isFocusModeSupported(CameraFocus.FocusAuto)) {
                    focus.focusMode = CameraFocus.FocusAuto
                }
            }
        }
    }

    VideoOutput {
        id: videoOutput
        anchors.fill: parent
        source: camera
        filters: [ filter ]
    }

    MouseArea {
        anchors.fill: parent
        onClicked: {
            page.refocus(mouse.x, mouse.y);
            focusReticle.x = mouse.x - focusReticle.width / 2;
            focusReticle.y = mouse.y - focusReticle.height / 2;
            focusReticle.opacity = 1;
            focusFade.restart();
        }
    }

    Timer {
        interval: 2500
        repeat: true
        running: page.status === PageStatus.Active && !page.delivered
        onTriggered: page.refocus()
    }

    onStatusChanged: {
        if (status === PageStatus.Active) {
            refocus();
        }
    }

    Rectangle {
        id: focusReticle
        width: Theme.itemSizeLarge
        height: width
        radius: Theme.paddingSmall
        color: "transparent"
        border.color: "white"
        border.width: Theme.paddingSmall / 2
        opacity: 0
        visible: opacity > 0

        Behavior on opacity { NumberAnimation { duration: 150 } }
    }

    Timer {
        id: focusFade
        interval: 700
        onTriggered: focusReticle.opacity = 0
    }

    BarcodeFilter {
        id: filter
        active: page.status === PageStatus.Active && !page.delivered
        onBarcodeDetected: page.deliver(text, format)
    }

    // Vignette so the overlay stays readable over a bright viewfinder.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#99000000" }
            GradientStop { position: 0.35; color: "#00000000" }
            GradientStop { position: 0.7; color: "#00000000" }
            GradientStop { position: 1.0; color: "#aa000000" }
        }
        visible: !page.delivered
    }

    Column {
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
        }

        PageHeader {
            id: scanHeader
            width: parent.width
            title: qsTr("Scan barcode")

            IconButton {
                parent: scanHeader.extraContent
                anchors.verticalCenter: parent.verticalCenter
                icon.source: "image://theme/icon-m-flashlight"
                onClicked: {
                    page.torch = !page.torch;
                    camera.flashMode = page.torch ? Camera.FlashOn : Camera.FlashOff;
                }
            }
        }

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            text: qsTr("Point the camera at the barcode. Tap to focus. It is detected automatically.")
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: "white"
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    Column {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge
        }
        spacing: Theme.paddingMedium

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            text: page.errorText
            visible: page.errorText !== ""
            color: "#ff8080"
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Scan a picture")
            onClicked: pageStack.push(photoPicker)
        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Enter the number manually")
            onClicked: manualDialog.open()
        }
    }

    // A simple framing rectangle, purely visual.
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.8
        height: width * 0.6
        color: "transparent"
        border.color: "#ccffffff"
        border.width: Theme.paddingSmall / 2
        radius: Theme.paddingSmall
        visible: !page.delivered
    }

    Dialog {
        id: manualDialog
        parent: page
        canAccept: manualField.text !== ""
        onAccepted: {
            if (manualField.text !== "") {
                page.pendingText = manualField.text;
                page.pendingFormat = "";
                deliverDelay.restart();
            }
        }

        Column {
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Card number")
                acceptText: qsTr("Use this number")
            }

            TextField {
                id: manualField
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                label: qsTr("Number printed on the card")
                placeholderText: qsTr("123456789")
            }
        }
    }

    Dialog {
        id: choiceDialog

        Column {
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Several codes found")
                acceptText: qsTr("Cancel")
            }

            Repeater {
                model: page.foundCodes
                BackgroundItem {
                    width: parent.width
                    height: Theme.itemSizeMedium

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text + " (" + CardStore.barcodePrettyName(modelData.format) + ")"
                        truncationMode: TruncationMode.Fade
                    }

                    onClicked: {
                        choiceDialog.close();
                        page.pendingText = modelData.text;
                        page.pendingFormat = modelData.format;
                        deliverDelay.restart();
                    }
                }
            }
        }
    }
}
