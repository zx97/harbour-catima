/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property string imageSource
    property string title

    allowedOrientations: Orientation.All

    Rectangle {
        anchors.fill: parent
        color: "black"

        Image {
            anchors.fill: parent
            anchors.margins: Theme.paddingSmall
            source: page.imageSource
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }

        Label {
            anchors {
                left: parent.left
                right: parent.right
                top: parent.top
                margins: Theme.paddingLarge
            }
            text: page.title
            color: "white"
            font.pixelSize: Theme.fontSizeLarge
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
