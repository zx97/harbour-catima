/*
 * Displays a barcode rendered to a PNG by BarcodeRenderer.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0

Item {
    id: root

    property string value
    property string format
    property string imageSource

    function refresh() {
        if (value.length === 0 || format.length === 0 || width < 2 || height < 2) {
            imageSource = "";
            return;
        }
        imageSource = "file://" + BarcodeRenderer.render(value, format,
                                                         Math.round(width),
                                                         Math.round(height));
    }

    onValueChanged: refresh()
    onFormatChanged: refresh()
    onWidthChanged: refresh()
    onHeightChanged: refresh()
    Component.onCompleted: refresh()

    Image {
        anchors.fill: parent
        source: root.imageSource
        fillMode: Image.Pad
        smooth: false
        cache: false
        visible: root.imageSource !== ""
    }
}
