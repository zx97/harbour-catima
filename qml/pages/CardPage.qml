/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0
import Nemo.KeepAlive 1.2
import "../components"

Page {
    id: page

    property int cardId: -1
    property var cardData: ({})
    property bool fullscreen: false

    allowedOrientations: page.fullscreen ? Orientation.LandscapeInverted : Orientation.Portrait

    function reload() {
        cardData = CardStore.card(cardId);
        if (cardData.id === undefined && cardId > 0) {
            pageStack.pop();
        }
    }

    Component.onCompleted: {
        reload();
        if (cardData.id !== undefined) {
            CardStore.markUsed(cardId);
        }
    }

    Connections {
        target: CardStore
        onChanged: page.reload()
    }

    DisplayBlanking {
        // Keep the barcode on screen while the user is at the till.
        preventBlanking: page.status === PageStatus.Active && AppSettings.keepScreenOn
    }

    RemorsePopup {
        id: remorse
    }

    // ---------------------------------------------------------------- fullscreen
    Item {
        id: fullscreenView
        anchors.fill: parent
        visible: page.fullscreen
        z: 10

        Rectangle {
            anchors.fill: parent
            color: "white"
        }

        BarcodeView {
            anchors.fill: parent
            anchors.margins: Theme.paddingLarge
            value: page.cardData.barcodeValue !== undefined ? page.cardData.barcodeValue : ""
            format: page.cardData.barcodeType !== undefined ? page.cardData.barcodeType : ""
            visible: page.cardData.barcodeType !== undefined
                     && page.cardData.barcodeType !== ""
        }

        Column {
            anchors.centerIn: parent
            spacing: Theme.paddingMedium
            visible: page.cardData.barcodeType === undefined
                     || page.cardData.barcodeType === ""

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.cardData.store !== undefined ? page.cardData.store : ""
                font.pixelSize: Theme.fontSizeLarge
                color: "black"
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.cardData.cardId !== undefined ? page.cardData.cardId : ""
                font.pixelSize: Theme.fontSizeExtraLarge
                font.family: "monospace"
                color: "black"
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: page.fullscreen = false
        }
    }

    // ---------------------------------------------------------------- normal view
    SilicaFlickable {
        id: flickable
        anchors.fill: parent
        contentHeight: contentColumn.height
        visible: !page.fullscreen

        PullDownMenu {
            MenuItem {
                text: qsTr("Edit")
                onClicked: pageStack.push(Qt.resolvedUrl("CardEditPage.qml"),
                                          { cardId: page.cardId })
            }
            MenuItem {
                text: qsTr("Groups")
                onClicked: pageStack.push(Qt.resolvedUrl("CardGroupsPage.qml"),
                                          { cardId: page.cardId })
            }
            MenuItem {
                text: qsTr("Share")
                onClicked: shareDialog.open()
            }
            MenuItem {
                text: qsTr("Delete")
                onClicked: {
                    remorse.execute(qsTr("Deleting card"), function() {
                        CardStore.deleteCard(page.cardId);
                        pageStack.pop();
                    });
                }
            }
        }

        Column {
            id: contentColumn
            width: parent.width
            spacing: Theme.paddingMedium

            // Header with the card colour
            Item {
                width: parent.width
                height: Theme.itemSizeExtraLarge

                Rectangle {
                    anchors.fill: parent
                    color: page.cardData.headerColorHex !== undefined
                           ? page.cardData.headerColorHex : Theme.highlightColor
                }

                Row {
                    id: headerRow
                    anchors {
                        left: parent.left
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                        margins: Theme.horizontalPageMargin
                    }
                    spacing: Theme.paddingMedium

                    // Logo set from a web link, when there is one.
                    Image {
                        id: headerIcon
                        width: Theme.itemSizeSmall
                        height: Theme.itemSizeSmall
                        anchors.verticalCenter: parent.verticalCenter
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        source: {
                            var revision = CardStore.revision;
                            var path = CardStore.imagePath(page.cardId, "icon");
                            return path !== "" ? "file://" + path + "?v=" + revision : "";
                        }
                        visible: status === Image.Ready
                    }

                    Column {
                        width: parent.width - (headerIcon.visible
                                               ? headerIcon.width + parent.spacing : 0)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.paddingSmall / 2

                        Label {
                            width: parent.width
                            text: page.cardData.store !== undefined
                                  ? page.cardData.store : ""
                            font.pixelSize: Theme.fontSizeLarge
                            font.bold: true
                            color: "white"
                            truncationMode: TruncationMode.Fade
                        }

                        Label {
                            width: parent.width
                            text: {
                                if (page.cardData.balance === undefined
                                        || page.cardData.balance === ""
                                        || page.cardData.balance === "0") {
                                    return page.cardData.barcodeTypeName !== undefined
                                            ? page.cardData.barcodeTypeName : "";
                                }
                                return page.cardData.balanceType !== ""
                                        ? page.cardData.balance + " "
                                          + page.cardData.balanceType
                                        : page.cardData.balance + " " + qsTr("points");
                            }
                            color: "white"
                            opacity: 0.85
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }

            // Barcode
            Rectangle {
                width: parent.width - 2 * Theme.horizontalPageMargin
                x: Theme.horizontalPageMargin
                height: page.cardData.barcodeType !== undefined
                        && page.cardData.barcodeType !== ""
                        ? Math.min(Theme.itemSizeExtraLarge * 2, width * 0.6) : 0
                color: "white"
                radius: Theme.paddingSmall
                visible: height > 0

                BarcodeView {
                    id: barcodeImage
                    anchors.fill: parent
                    anchors.margins: Theme.paddingMedium
                    value: page.cardData.barcodeValue !== undefined
                           ? page.cardData.barcodeValue : ""
                    format: page.cardData.barcodeType !== undefined
                            ? page.cardData.barcodeType : ""
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: page.fullscreen = true
                }
            }

            // Card ID, useful when there is no barcode
            Column {
                width: parent.width - 2 * Theme.horizontalPageMargin
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                visible: page.cardData.cardId !== undefined

                Label {
                    text: qsTr("Card number")
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
                Label {
                    text: page.cardData.cardId !== undefined ? page.cardData.cardId : ""
                    font.pixelSize: Theme.fontSizeLarge
                    font.family: "monospace"
                    wrapMode: Text.WrapAnywhere
                }
            }

            // Details
            DetailItem {
                width: parent.width
                label: qsTr("Balance")
                value: page.cardData.balance !== undefined
                       ? page.cardData.balance
                         + (page.cardData.balanceType !== ""
                            ? " " + page.cardData.balanceType : "")
                       : ""
                visible: page.cardData.balance !== undefined
                         && page.cardData.balance !== ""
                         && page.cardData.balance !== "0"
            }

            DetailItem {
                width: parent.width
                label: qsTr("Valid from")
                value: page.cardData.hasValidFrom
                       ? Qt.formatDateTime(new Date(page.cardData.validFrom),
                                           Qt.DefaultLocaleShortDate) : ""
            }

            DetailItem {
                width: parent.width
                label: qsTr("Expires")
                value: page.cardData.hasExpiry
                       ? Qt.formatDateTime(new Date(page.cardData.expiry),
                                           Qt.DefaultLocaleShortDate) : ""
            }

            DetailItem {
                width: parent.width
                label: qsTr("Barcode")
                value: page.cardData.barcodeTypeName !== undefined
                       ? page.cardData.barcodeTypeName : ""
            }

            DetailItem {
                width: parent.width
                label: qsTr("Groups")
                value: CardStore.cardGroups(page.cardId).join(", ")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.cardData.note !== undefined ? page.cardData.note : ""
                wrapMode: Text.Wrap
                visible: text !== ""
                color: Theme.primaryColor
            }

            // Card pictures
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Repeater {
                    model: [ "front", "back" ]
                    Image {
                        property string side: modelData
                        property string sourcePath: {
                            var revision = CardStore.revision;
                            return CardStore.imagePath(page.cardId, side);
                        }
                        width: (parent.width - Theme.paddingMedium) / 2
                        height: sourcePath !== "" ? width * 0.62 : 0
                        visible: sourcePath !== ""
                        source: sourcePath !== "" ? "file://" + sourcePath : ""
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true

                        MouseArea {
                            anchors.fill: parent
                            onClicked: pageStack.push(Qt.resolvedUrl("ImagePage.qml"),
                                                      { imageSource: "file://" + parent.sourcePath,
                                                        title: parent.side === "front"
                                                               ? qsTr("Front") : qsTr("Back") })
                        }
                    }
                }
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }

    // ---------------------------------------------------------------- share dialog
    Dialog {
        id: shareDialog

        Column {
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Catima sharing link")
                acceptText: qsTr("Close")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Paste this link in Catima on another phone, or in the import page. Long-press to copy.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            TextArea {
                id: shareText
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: Theme.itemSizeLarge * 3
                text: CatimaIO.shareUrl(page.cardId)
                readOnly: true
                placeholderText: qsTr("Sharing link")
            }
        }
    }
}
