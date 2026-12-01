/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import Sailfish.Pickers 1.0

Page {
    id: page

    property int cardId: -1
    property string initialCardId
    property string initialBarcodeType
    property string initialGroup

    property var loadedCard: ({})
    property bool isNew: cardId <= 0

    property string store
    property string note
    property string cardIdText
    property string barcodeId
    property string barcodeType
    property string barcodeEncoding: "ISO-8859-1"
    property string balance: "0"
    property string balanceType
    property bool hasHeaderColor
    property string headerColor
    property bool hasValidFrom
    property double validFrom
    property bool hasExpiry
    property double expiry
    property int starStatus
    property int archiveStatus
    property double lastUsed
    property var selectedGroups: []
    property var groupItems: []
    property string pendingFront
    property string pendingBack
    property string iconPath
    property string iconUrlText
    property string pendingIconUrl
    property string iconMessage
    property bool iconBusy
    property string errorText
    property bool loading: true

    property var presets: [ "#f16364", "#f58559", "#f9a43e", "#67bf74",
                            "#59a2be", "#2093cd", "#ad62a7" ]
    property var typeModel: [ "" ].concat(CardStore.barcodeFormats())

    function load() {
        loading = true;
        groupItems = CardStore.groups();
        if (cardId > 0) {
            loadedCard = CardStore.card(cardId);
            if (loadedCard.id === undefined) {
                pageStack.pop();
                return;
            }
            store = loadedCard.store;
            note = loadedCard.note;
            cardIdText = loadedCard.cardId;
            barcodeId = loadedCard.barcodeId;
            barcodeType = loadedCard.barcodeType;
            barcodeEncoding = loadedCard.barcodeEncoding;
            balance = loadedCard.balance;
            balanceType = loadedCard.balanceType;
            hasHeaderColor = loadedCard.hasHeaderColor;
            headerColor = loadedCard.headerColorHex;
            hasValidFrom = loadedCard.hasValidFrom;
            validFrom = loadedCard.validFrom;
            hasExpiry = loadedCard.hasExpiry;
            expiry = loadedCard.expiry;
            starStatus = loadedCard.starStatus;
            archiveStatus = loadedCard.archiveStatus;
            lastUsed = loadedCard.lastUsed;
            selectedGroups = CardStore.cardGroups(cardId);
            iconPath = CardStore.imagePath(cardId, "icon");
            iconUrlText = ImageFetcher.iconUrl(cardId);
        } else {
            store = "";
            note = "";
            cardIdText = initialCardId !== undefined ? initialCardId : "";
            barcodeId = "";
            barcodeType = initialBarcodeType !== undefined ? initialBarcodeType : "";
            barcodeEncoding = "ISO-8859-1";
            balance = "0";
            balanceType = "";
            hasHeaderColor = false;
            headerColor = "";
            hasValidFrom = false;
            validFrom = 0;
            hasExpiry = false;
            expiry = 0;
            starStatus = 0;
            archiveStatus = 0;
            lastUsed = 0;
            selectedGroups = initialGroup !== undefined && initialGroup !== ""
                    ? [ initialGroup ] : [];
            iconPath = "";
            iconUrlText = "";
            pendingIconUrl = "";
        }
        // The menu controller takes over currentIndex when the menu is built,
        // so the selection is set imperatively from the loaded value.
        typeCombo.currentIndex = Math.max(0, typeModel.indexOf(barcodeType));
        loading = false;
    }

    Component.onCompleted: load()

    function toggleGroup(id) {
        var result = [];
        var found = false;
        for (var i = 0; i < selectedGroups.length; ++i) {
            if (selectedGroups[i] === id) {
                found = true;
            } else {
                result.push(selectedGroups[i]);
            }
        }
        if (!found) {
            result.push(id);
        }
        selectedGroups = result;
    }

    function save() {
        if (store.trim() === "") {
            errorText = qsTr("The store name is required");
            return;
        }
        if (cardIdText === "") {
            errorText = qsTr("The card number is required");
            return;
        }

        var card = {
            "id": cardId,
            "store": store,
            "note": note,
            "cardId": cardIdText,
            "barcodeId": barcodeId,
            "barcodeType": barcodeType,
            "barcodeEncoding": barcodeEncoding,
            "balance": balance === "" ? "0" : balance,
            "balanceType": balanceType,
            "hasHeaderColor": hasHeaderColor,
            "headerColorHex": hasHeaderColor ? headerColor : "",
            "validFrom": hasValidFrom ? validFrom : 0,
            "expiry": hasExpiry ? expiry : 0,
            "starStatus": starStatus,
            "archiveStatus": archiveStatus,
            "lastUsed": lastUsed
        };

        var id = CardStore.saveCard(card);
        if (id <= 0) {
            errorText = CardStore.lastError();
            return;
        }
        CardStore.setCardGroups(id, selectedGroups);

        if (pendingFront !== "") {
            CardStore.setImage(id, "front", pendingFront);
        }
        if (pendingBack !== "") {
            CardStore.setImage(id, "back", pendingBack);
        }
        if (pendingIconUrl !== "") {
            // Fire and forget: the image appears in the list when it is ready.
            ImageFetcher.fetchIcon(id, pendingIconUrl);
            pendingIconUrl = "";
        }

        pageStack.pop();
    }

    function applyIconUrl() {
        var url = iconUrlText.trim();
        if (url === "") {
            return;
        }
        iconMessage = "";
        if (cardId > 0) {
            ImageFetcher.fetchIcon(cardId, url);
        } else {
            pendingIconUrl = url;
            iconMessage = qsTr("The logo is downloaded when the card is saved");
        }
    }

    function clearIcon() {
        pendingIconUrl = "";
        iconUrlText = "";
        iconMessage = "";
        if (cardId > 0) {
            CardStore.removeImage(cardId, "icon");
            CardStore.setIconUrl(cardId, "");
        }
        iconPath = "";
    }

    Connections {
        target: ImageFetcher
        onBusyChanged: page.iconBusy = ImageFetcher.busy
        onIconReady: {
            if (cardId !== page.cardId) {
                return;
            }
            page.iconPath = path;
            page.iconBusy = false;
            page.iconMessage = qsTr("Logo saved");
        }
        onIconFailed: {
            if (cardId !== page.cardId) {
                return;
            }
            page.iconBusy = false;
            page.iconMessage = message;
        }
    }

    function pickImage(side) {
        pageStack.push(imagePickerComponent, { side: side });
    }

    Component {
        id: imagePickerComponent
        FilePickerPage {
            property string side
            nameFilters: [ "*.png", "*.jpg", "*.jpeg", "*.webp" ]
            onSelectedContentPropertiesChanged: {
                var path = selectedContentProperties.filePath;
                if (path === undefined) {
                    return;
                }
                if (page.cardId > 0) {
                    CardStore.setImage(page.cardId, side, path);
                } else if (side === "front") {
                    page.pendingFront = path;
                } else {
                    page.pendingBack = path;
                }
            }
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Save")
                onClicked: page.save()
            }
            MenuItem {
                text: qsTr("Delete")
                visible: !page.isNew
                onClicked: {
                    remorse.execute(qsTr("Deleting card"), function() {
                        CardStore.deleteCard(page.cardId);
                        pageStack.pop();
                    });
                }
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                width: parent.width
                title: page.isNew ? qsTr("New card") : qsTr("Edit card")
            }

            TextField {
                id: storeField
                width: parent.width
                label: qsTr("Store")
                placeholderText: qsTr("Store name")
                text: page.store
                onTextChanged: {
                    page.store = text;
                    if (!page.loading && !page.hasHeaderColor) {
                        page.headerColor = CardStore.defaultColorHex(text);
                    }
                }
            }

            Row {
                width: parent.width

                TextField {
                    id: cardIdField
                    width: parent.width - scanButton.width
                    label: qsTr("Card number")
                    placeholderText: qsTr("Number printed on the card")
                    text: page.cardIdText
                    onTextChanged: page.cardIdText = text
                }

                IconButton {
                    id: scanButton
                    icon.source: "image://theme/icon-m-camera"
                    onClicked: pageStack.push(Qt.resolvedUrl("ScanPage.qml"), {
                        scanCallback: function(text, format) {
                            page.cardIdText = text;
                            if (page.barcodeType === "") {
                                page.barcodeType = format;
                                typeCombo.currentIndex =
                                        Math.max(0, page.typeModel.indexOf(format));
                            }
                        }
                    })
                }
            }

            ComboBox {
                id: typeCombo
                width: parent.width
                label: qsTr("Barcode type")
                currentIndex: Math.max(0, page.typeModel.indexOf(page.barcodeType))
                // The Silica controller takes over currentIndex when the menu
                // is built, which drops the binding above; the label is bound
                // to the card value directly so it is always right.
                value: page.barcodeType === ""
                       ? qsTr("No barcode")
                       : CardStore.barcodePrettyName(page.barcodeType)

                menu: ContextMenu {
                    Repeater {
                        model: page.typeModel
                        MenuItem {
                            text: modelData === "" ? qsTr("No barcode")
                                                   : CardStore.barcodePrettyName(modelData)
                            onClicked: {
                                page.barcodeType = modelData;
                                typeCombo.currentIndex = index;
                            }
                        }
                    }
                }
            }

            TextField {
                width: parent.width
                label: qsTr("Barcode value")
                placeholderText: qsTr("Leave empty to use the card number")
                text: page.barcodeId
                visible: page.barcodeType !== ""
                onTextChanged: page.barcodeId = text
            }

            Rectangle {
                width: parent.width - 2 * Theme.horizontalPageMargin
                x: Theme.horizontalPageMargin
                height: page.barcodeType !== "" ? Theme.itemSizeExtraLarge * 1.6 : 0
                visible: page.barcodeType !== ""
                color: "white"
                radius: Theme.paddingSmall

                BarcodeView {
                    anchors.fill: parent
                    anchors.margins: Theme.paddingMedium
                    value: page.barcodeId !== "" ? page.barcodeId : page.cardIdText
                    format: page.barcodeType
                }
            }

            ComboBox {
                width: parent.width
                label: qsTr("Barcode encoding")
                currentIndex: page.barcodeEncoding === "UTF-8" ? 1 : 0
                menu: ContextMenu {
                    MenuItem {
                        text: "ISO-8859-1"
                        onClicked: page.barcodeEncoding = "ISO-8859-1"
                    }
                    MenuItem {
                        text: "UTF-8"
                        onClicked: page.barcodeEncoding = "UTF-8"
                    }
                }
            }

            TextArea {
                width: parent.width
                label: qsTr("Note")
                placeholderText: qsTr("Optional note")
                text: page.note
                onTextChanged: page.note = text
            }

            SectionHeader { text: qsTr("Balance") }

            Row {
                width: parent.width

                TextField {
                    width: parent.width * 0.6
                    label: qsTr("Value")
                    text: page.balance
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    onTextChanged: page.balance = text
                }

                TextField {
                    width: parent.width * 0.4
                    label: qsTr("Currency")
                    placeholderText: qsTr("Points")
                    text: page.balanceType
                    onTextChanged: page.balanceType = text.toUpperCase()
                }
            }

            SectionHeader { text: qsTr("Validity") }

            ValueButton {
                label: qsTr("Valid from")
                value: page.hasValidFrom
                       ? Qt.formatDate(new Date(page.validFrom), Qt.DefaultLocaleShortDate)
                       : qsTr("Not set")
                onClicked: pageStack.push(validFromPickerComponent, {
                    date: page.hasValidFrom ? new Date(page.validFrom) : new Date()
                })
            }

            ValueButton {
                label: qsTr("Expires")
                value: page.hasExpiry
                       ? Qt.formatDate(new Date(page.expiry), Qt.DefaultLocaleShortDate)
                       : qsTr("Not set")
                onClicked: pageStack.push(expiryPickerComponent, {
                    date: page.hasExpiry ? new Date(page.expiry) : new Date()
                })
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Button {
                    text: qsTr("Clear dates")
                    visible: page.hasValidFrom || page.hasExpiry
                    onClicked: {
                        page.hasValidFrom = false;
                        page.hasExpiry = false;
                    }
                }
            }

            SectionHeader { text: qsTr("Colour") }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Repeater {
                    model: page.presets

                    Rectangle {
                        width: Theme.itemSizeSmall
                        height: Theme.itemSizeSmall
                        radius: width / 2
                        color: modelData
                        border.width: page.hasHeaderColor && page.headerColor === modelData
                                      ? Theme.paddingSmall : 0
                        border.color: Theme.primaryColor

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                page.hasHeaderColor = true;
                                page.headerColor = modelData;
                            }
                        }
                    }
                }

                Rectangle {
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    radius: width / 2
                    color: CardStore.defaultColorHex(page.store)
                    border.width: !page.hasHeaderColor ? Theme.paddingSmall : 0
                    border.color: Theme.primaryColor

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            page.hasHeaderColor = false;
                            page.headerColor = CardStore.defaultColorHex(page.store);
                        }
                    }
                }
            }

            SectionHeader { text: qsTr("Pictures") }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Repeater {
                    model: [ "front", "back" ]

                    Column {
                        width: (parent.width - Theme.paddingMedium) / 2
                        spacing: Theme.paddingSmall

                        Image {
                            width: parent.width
                            height: width * 0.62
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            source: {
                                if (modelData === "front" && page.pendingFront !== "") {
                                    return "file://" + page.pendingFront;
                                }
                                if (modelData === "back" && page.pendingBack !== "") {
                                    return "file://" + page.pendingBack;
                                }
                                var revision = CardStore.revision;
                                var path = page.cardId > 0
                                        ? CardStore.imagePath(page.cardId, modelData) : "";
                                return path !== "" ? "file://" + path : "";
                            }
                            visible: source !== ""
                        }

                        Button {
                            width: parent.width
                            text: modelData === "front" ? qsTr("Front picture")
                                                        : qsTr("Back picture")
                            onClicked: page.pickImage(modelData)
                        }
                    }
                }
            }

            SectionHeader { text: qsTr("Logo") }

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Item {
                    width: Theme.itemSizeLarge
                    height: Theme.itemSizeLarge
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.paddingSmall
                        color: page.hasHeaderColor ? page.headerColor
                                                   : CardStore.defaultColorHex(page.store)
                    }

                    Image {
                        id: iconPreview
                        anchors.fill: parent
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        source: page.iconPath !== ""
                                ? "file://" + page.iconPath + "?v=" + CardStore.revision
                                : ""
                        visible: status === Image.Ready
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: iconPreview.status !== Image.Ready && !page.iconBusy
                        text: page.store.length > 0
                              ? page.store.charAt(0).toUpperCase() : "?"
                        color: "white"
                        font.pixelSize: Theme.fontSizeLarge
                        font.bold: true
                    }

                    BusyIndicator {
                        anchors.centerIn: parent
                        size: BusyIndicatorSize.Small
                        running: page.iconBusy
                        visible: running
                    }
                }

                Column {
                    width: parent.width - Theme.itemSizeLarge - Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.paddingSmall

                    TextField {
                        id: iconUrlField
                        width: parent.width
                        label: qsTr("Logo link")
                        placeholderText: "https://example.com/logo.png"
                        inputMethodHints: Qt.ImhUrlCharactersOnly
                                           | Qt.ImhNoPredictiveText
                        text: page.iconUrlText
                        onTextChanged: page.iconUrlText = text
                        EnterKey.onClicked: page.applyIconUrl()
                    }

                    Button {
                        width: parent.width
                        text: qsTr("Download")
                        enabled: !page.iconBusy && page.iconUrlText.trim() !== ""
                        onClicked: page.applyIconUrl()
                    }
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.iconMessage !== ""
                      ? page.iconMessage
                      : qsTr("The logo is resized to 256x256 and stored as a PNG.")
                color: page.iconMessage !== "" ? Theme.highlightColor
                                               : Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
            }

            Button {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Remove logo")
                visible: page.iconPath !== "" || page.pendingIconUrl !== ""
                onClicked: page.clearIcon()
            }

            SectionHeader { text: qsTr("Groups") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("No group yet. Create one in the Groups page.")
                visible: page.groupItems.length === 0
                color: Theme.secondaryColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            Repeater {
                model: page.groupItems
                TextSwitch {
                    text: modelData.id
                    checked: page.selectedGroups.indexOf(modelData.id) >= 0
                    onCheckedChanged: {
                        if (page.loading) {
                            return;
                        }
                        var selected = page.selectedGroups.indexOf(modelData.id) >= 0;
                        if (checked !== selected) {
                            page.toggleGroup(modelData.id);
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: errorLabel.visible ? errorLabel.height : 0

                Label {
                    id: errorLabel
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    visible: page.errorText !== ""
                    text: page.errorText
                    color: Theme.highlightColor
                    wrapMode: Text.Wrap
                }
            }

            Button {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Save")
                onClicked: page.save()
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }

    RemorsePopup { id: remorse }

    Component {
        id: validFromPickerComponent
        DatePickerDialog {
            onAccepted: {
                page.validFrom = date.getTime();
                page.hasValidFrom = true;
            }
        }
    }

    Component {
        id: expiryPickerComponent
        DatePickerDialog {
            onAccepted: {
                page.expiry = date.getTime();
                page.hasExpiry = true;
            }
        }
    }
}
