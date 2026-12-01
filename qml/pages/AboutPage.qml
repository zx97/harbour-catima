/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property string text

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                width: parent.width
                title: qsTr("About")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: "harbour-catima"
                font.pixelSize: Theme.fontSizeExtraLarge
                font.bold: true
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("A native Sailfish OS wallet for loyalty and membership cards.")
                wrapMode: Text.Wrap
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Cards are stored locally, in an SQLite database using the same schema as Catima on Android. The only network access is the logo link you choose to download: nothing else leaves the phone.")
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }

            SectionHeader { text: qsTr("Compatibility") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Supported barcodes: Aztec, Codabar, Code 39, Code 93, Code 128, Data Matrix, EAN-8, EAN-13, ITF, PDF417, QR Code, UPC-A and UPC-E. Catima export archives (catima.csv and pictures), Catima.db files and catima.app sharing links are supported.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader { text: qsTr("Credits") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Catima is developed by the CatimaLoyalty project and contributors, licensed under GPLv3+. This application is an independent Sailfish OS implementation and is not published by the Catima project.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Barcode encoding and decoding use zxing-cpp (Apache-2.0). The user interface uses Sailfish Silica.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Licence: GPL-3.0-or-later. Source code: see the package.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }
}
