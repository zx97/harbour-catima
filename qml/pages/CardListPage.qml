/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property string searchText
    property string groupFilter
    property int archiveFilter: 1 // 1 = active cards, 2 = archived only
    property var cards: []
    property var groupItems: []
    property string errorText

    function reload() {
        cards = CardStore.cards(searchText, groupFilter, archiveFilter, "alpha", true);
    }

    function reloadGroups() {
        var items = [{ id: "", "cardCount": CardStore.cardCount() }];
        var stored = CardStore.groups();
        for (var i = 0; i < stored.length; ++i) {
            items.push(stored[i]);
        }
        groupItems = items;
    }

    function showMessage(text) {
        errorText = text;
        messageTimer.restart();
    }

    Component.onCompleted: {
        reload();
        reloadGroups();
        if (!databaseOpened) {
            showMessage(CardStore.lastError());
        }
    }

    Connections {
        target: CardStore
        onChanged: {
            page.reload();
            page.reloadGroups();
        }
        onError: page.showMessage(message)
    }

    Connections {
        target: ImageFetcher
        onIconFailed: page.showMessage(message)
    }

    Timer {
        id: messageTimer
        interval: 4000
        onTriggered: page.errorText = ""
    }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: page.cards

        header: Column {
            width: listView.width

            PageHeader {
                width: parent.width
                title: qsTr("Loyalty cards")
                description: qsTr("Cards: %1").arg(page.cards.length)
            }

            SearchField {
                id: searchField
                width: parent.width
                placeholderText: qsTr("Search store or note")
                onTextChanged: {
                    page.searchText = text;
                    page.reload();
                }
            }

            ComboBox {
                id: groupCombo
                width: parent.width
                label: qsTr("Group")
                currentIndex: 0

                menu: ContextMenu {
                    Repeater {
                        model: page.groupItems
                        MenuItem {
                            text: modelData.id === "" ? qsTr("All groups") : modelData.id
                            onClicked: {
                                page.groupFilter = modelData.id;
                                groupCombo.currentIndex = index;
                            }
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: page.errorText !== "" ? errorLabel.height + Theme.paddingMedium : 0

                Label {
                    id: errorLabel
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    visible: page.errorText !== ""
                    text: page.errorText
                    color: Theme.highlightColor
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }

        delegate: ListItem {
            id: cardItem
            property var cardData: modelData
            contentHeight: Theme.itemSizeLarge

            menu: ContextMenu {
                MenuItem {
                    text: cardItem.cardData.starStatus ? qsTr("Remove star") : qsTr("Star")
                    onClicked: CardStore.setStar(cardItem.cardData.id,
                                                 !cardItem.cardData.starStatus)
                }
                MenuItem {
                    text: cardItem.cardData.archiveStatus ? qsTr("Unarchive") : qsTr("Archive")
                    onClicked: CardStore.setArchived(cardItem.cardData.id,
                                                     !cardItem.cardData.archiveStatus)
                }
                MenuItem {
                    text: qsTr("Groups")
                    onClicked: pageStack.push(Qt.resolvedUrl("CardGroupsPage.qml"),
                                              { cardId: cardItem.cardData.id })
                }
            }

            onClicked: pageStack.push(Qt.resolvedUrl("CardPage.qml"),
                                      { cardId: cardItem.cardData.id })

            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: parent.height
                spacing: Theme.paddingMedium

                Item {
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.paddingSmall
                        color: cardItem.cardData.headerColorHex
                    }

                    Image {
                        id: iconImage
                        anchors.fill: parent
                        source: {
                            var revision = CardStore.revision;
                            var path = CardStore.imagePath(cardItem.cardData.id, "icon");
                            return path !== "" ? "file://" + path + "?v=" + revision : "";
                        }
                        fillMode: Image.PreserveAspectCrop
                        visible: status === Image.Ready
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: iconImage.status !== Image.Ready
                        text: cardItem.cardData.store.length > 0
                              ? cardItem.cardData.store.charAt(0).toUpperCase() : "?"
                        font.pixelSize: Theme.fontSizeLarge
                        font.bold: true
                        color: "white"
                    }
                }

                Column {
                    width: parent.width - Theme.itemSizeSmall - Theme.paddingMedium
                            - starLabel.width - Theme.paddingMedium
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.paddingSmall / 2

                    Label {
                        width: parent.width
                        text: cardItem.cardData.store
                        truncationMode: TruncationMode.Fade
                        font.pixelSize: Theme.fontSizeMedium
                    }

                    Label {
                        width: parent.width
                        text: {
                            var parts = [];
                            if (cardItem.cardData.balance !== "0"
                                    && cardItem.cardData.balance !== "") {
                                parts.push(cardItem.cardData.balanceType !== ""
                                           ? cardItem.cardData.balance + " "
                                             + cardItem.cardData.balanceType
                                           : cardItem.cardData.balance + " " + qsTr("points"));
                            }
                            if (cardItem.cardData.hasExpiry) {
                                parts.push(cardItem.cardData.expired
                                           ? qsTr("Expired")
                                           : qsTr("Expires %1").arg(
                                                 Qt.formatDate(new Date(cardItem.cardData.expiry),
                                                               Qt.DefaultLocaleShortDate)));
                            }
                            if (parts.length === 0) {
                                parts.push(cardItem.cardData.barcodeType !== ""
                                           ? cardItem.cardData.barcodeTypeName
                                           : cardItem.cardData.cardId);
                            }
                            return parts.join(" · ");
                        }
                        color: cardItem.cardData.expired ? Theme.highlightColor
                                                         : Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                        truncationMode: TruncationMode.Fade
                    }
                }

                Label {
                    id: starLabel
                    anchors.verticalCenter: parent.verticalCenter
                    text: "★"
                    visible: cardItem.cardData.starStatus === 1
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeLarge
                }
            }
        }

        PullDownMenu {
            MenuItem {
                text: qsTr("Add a card")
                onClicked: pageStack.push(Qt.resolvedUrl("CardEditPage.qml"),
                                          { cardId: -1,
                                            initialGroup: page.groupFilter })
            }
            MenuItem {
                text: qsTr("Scan a barcode")
                onClicked: pageStack.push(Qt.resolvedUrl("ScanPage.qml"),
                                          { scanCallback: page.scanForNewCard })
            }
            MenuItem {
                text: page.archiveFilter === 1 ? qsTr("Show archived cards")
                                               : qsTr("Show active cards")
                onClicked: {
                    page.archiveFilter = page.archiveFilter === 1 ? 2 : 1;
                    page.reload();
                }
            }
            MenuItem {
                text: qsTr("Import / export")
                onClicked: pageStack.push(Qt.resolvedUrl("ImportExportPage.qml"))
            }
            MenuItem {
                text: qsTr("Groups")
                onClicked: pageStack.push(Qt.resolvedUrl("GroupsPage.qml"))
            }
            MenuItem {
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
        }

        ViewPlaceholder {
            enabled: page.cards.length === 0
            text: page.searchText !== "" ? qsTr("No matching card")
                  : page.groupFilter !== "" ? qsTr("No card in this group")
                  : page.archiveFilter === 2 ? qsTr("No archived card")
                  : qsTr("No card yet")
            hintText: page.groupFilter !== ""
                      ? qsTr("Choose All groups to see every card")
                      : page.searchText !== "" ? qsTr("Clear the search field")
                      : qsTr("Use the pulley menu to add a card or scan a barcode")
        }

        VerticalScrollDecorator { }
    }

    // Called from ScanPage after it has popped itself. The pop transition is
    // still running at this point, and PageStack refuses a push during it, so
    // keep the result here and open the editor once the animation is over.
    property string pendingScanText
    property string pendingScanFormat
    property string pendingScanGroup
    property int scanPushAttempts

    function scanForNewCard(text, format) {
        pendingScanText = text;
        pendingScanFormat = format;
        pendingScanGroup = groupFilter;
        scanPushAttempts = 0;
        scanPushTimer.interval = 700;
        scanPushTimer.restart();
    }

    function openScanEditor() {
        if (pageStack.currentPage !== page) {
            return;
        }
        var edit = pageStack.push(Qt.resolvedUrl("CardEditPage.qml"), {
            cardId: -1,
            initialCardId: page.pendingScanText,
            initialBarcodeType: page.pendingScanFormat,
            initialGroup: page.pendingScanGroup
        });
        if (edit === null && scanPushAttempts < 10) {
            ++scanPushAttempts;
            scanPushTimer.interval = 300;
            scanPushTimer.restart();
        } else {
            scanPushAttempts = 0;
        }
    }

    Timer {
        id: scanPushTimer
        interval: 700
        onTriggered: page.openScanEditor()
    }
}
