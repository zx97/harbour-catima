/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property var groups: []
    property string editingGroup
    property string errorText

    function reload() {
        groups = CardStore.groups();
    }

    function saveGroup() {
        var name = groupField.text.trim();
        if (name === "") {
            return;
        }
        if (page.editingGroup !== "" && page.editingGroup !== name) {
            CardStore.renameGroup(page.editingGroup, name);
        } else {
            CardStore.saveGroup(name, page.groups.length);
        }
    }

    Component.onCompleted: reload()

    Connections {
        target: CardStore
        onChanged: page.reload()
        onError: page.errorText = message
    }

    RemorsePopup { id: remorse }

    SilicaListView {
        id: listView
        anchors.fill: parent
        model: page.groups

        header: PageHeader {
            width: listView.width
            title: qsTr("Groups")
            description: qsTr("Organise cards into lists")
        }

        delegate: ListItem {
            id: groupItem
            property var groupData: modelData
            contentHeight: Theme.itemSizeMedium

            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Rename")
                    onClicked: {
                        page.editingGroup = groupItem.groupData.id;
                        groupField.text = groupItem.groupData.id;
                        groupDialog.open();
                    }
                }
                MenuItem {
                    text: qsTr("Delete")
                    onClicked: {
                        remorse.execute(qsTr("Deleting group"), function() {
                            CardStore.deleteGroup(groupItem.groupData.id);
                        });
                    }
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                text: groupItem.groupData.id
                truncationMode: TruncationMode.Fade
            }

            Label {
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: groupItem.groupData.cardCount
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
            }
        }

        PullDownMenu {
            MenuItem {
                text: qsTr("Add a group")
                onClicked: {
                    page.editingGroup = "";
                    groupField.text = "";
                    groupDialog.open();
                }
            }
        }

        ViewPlaceholder {
            enabled: page.groups.length === 0
            text: qsTr("No group yet")
            hintText: qsTr("Use the pulley menu to create one")
        }

        VerticalScrollDecorator { }
    }

    Dialog {
        id: groupDialog
        parent: page
        canAccept: groupField.text.trim() !== ""
        onAccepted: page.saveGroup()

        Column {
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: page.editingGroup === "" ? qsTr("New group")
                                               : qsTr("Rename group")
                acceptText: qsTr("Save")
            }

            TextField {
                id: groupField
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                label: qsTr("Group name")
                placeholderText: qsTr("Food")
                onTextChanged: page.errorText = ""
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.errorText
                visible: page.errorText !== ""
                color: Theme.highlightColor
                wrapMode: Text.Wrap
            }
        }
    }
}
