/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                width: parent.width
                title: qsTr("Settings")
            }

            TextSwitch {
                text: qsTr("Keep the screen on")
                description: qsTr("Prevents the display from blanking while a card is open")
                checked: AppSettings.keepScreenOn
                onCheckedChanged: AppSettings.keepScreenOn = checked
            }

            SectionHeader { text: qsTr("Storage") }

            DetailItem {
                width: parent.width
                label: qsTr("Cards")
                value: CardStore.cardCount()
            }

            DetailItem {
                width: parent.width
                label: qsTr("Groups")
                value: CardStore.groups().length
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: CardStore.databasePath()
                wrapMode: Text.WrapAnywhere
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("The database uses Catima's schema: it can be copied to or from Catima on Android. Export a ZIP archive from the Import / export page for the safest transfer.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }
}
