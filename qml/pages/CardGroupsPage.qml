/*
 * Assign a card to one or more groups.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property int cardId: -1
    property var selectedGroups: []
    property var groupItems: []
    property bool loading: true

    function reload() {
        loading = true;
        groupItems = CardStore.groups();
        selectedGroups = CardStore.cardGroups(cardId);
        loading = false;
    }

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

    function createGroup() {
        var name = newGroupField.text.trim();
        if (name === "") {
            return;
        }
        CardStore.saveGroup(name, groupItems.length);
        loading = true;
        groupItems = CardStore.groups();
        if (selectedGroups.indexOf(name) < 0) {
            selectedGroups = selectedGroups.concat([ name ]);
        }
        loading = false;
        newGroupField.text = "";
    }

    function save() {
        if (cardId <= 0) {
            return;
        }
        CardStore.setCardGroups(cardId, selectedGroups);
        pageStack.pop();
    }

    Component.onCompleted: reload()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Save")
                onClicked: page.save()
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                width: parent.width
                title: qsTr("Groups")
                description: qsTr("Tap to add or remove this card")
            }

            SectionHeader { text: qsTr("Available groups") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("No group yet. Create one below.")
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

            SectionHeader { text: qsTr("New group") }

            Row {
                width: parent.width

                TextField {
                    id: newGroupField
                    width: parent.width - createButton.width
                    label: qsTr("Group name")
                    placeholderText: qsTr("Food")
                }

                IconButton {
                    id: createButton
                    icon.source: "image://theme/icon-m-add"
                    onClicked: page.createGroup()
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
}
