import QtQuick
import QtQuick.Controls

// Markdown todo list: the file is the source of truth and is hand-editable.
// Only `- [ ]` / `- [x]` lines are shown; everything else is preserved (M1).
Item {
    id: root

    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    Column {
        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.4)

        Item {
            id: header
            width: parent.width
            height: title.implicitHeight

            Text {
                id: title
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Todo")
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: todoModel.count === 0 ? qsTr("empty") : todoModel.count
                color: theme.muted
                font.pixelSize: 13
            }
        }

        ListView {
            id: list
            width: parent.width
            height: Math.max(0, root.height - root.pad * 2 - header.height
                                - input.implicitHeight - parent.spacing * 2)
            clip: true
            model: todoModel
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                width: 4
            }

            delegate: Item {
                id: rowItem

                required property int index
                required property string text
                required property bool done

                width: list.width
                height: 34

                Rectangle {
                    id: hover
                    anchors.fill: parent
                    radius: 8
                    color: hoverArea.containsMouse ? theme.cardAlt : "transparent"
                }

                Rectangle {
                    id: box
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: 18
                    height: 18
                    radius: 6
                    color: rowItem.done ? theme.accent : "transparent"
                    border.width: 1
                    border.color: rowItem.done ? theme.accent : theme.muted
                    opacity: rowItem.done ? 0.9 : 1

                    Text {
                        anchors.centerIn: parent
                        visible: rowItem.done
                        text: "✓"
                        color: theme.bg
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }
                }

                Text {
                    anchors.left: box.right
                    anchors.leftMargin: 12
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: rowItem.text
                    color: rowItem.done ? theme.muted : theme.text
                    font.pixelSize: 14
                    font.strikeout: rowItem.done
                    elide: Text.ElideRight
                }

                MouseArea {
                    id: hoverArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: todoModel.toggle(rowItem.index)
                }
            }
        }

        TextField {
            id: input
            width: parent.width
            placeholderText: qsTr("Add a task and press Enter")
            placeholderTextColor: theme.muted
            color: theme.text
            font.pixelSize: 14
            leftPadding: 12
            rightPadding: 12
            background: Rectangle {
                radius: 10
                color: theme.cardAlt
                border.width: 1
                border.color: input.activeFocus ? theme.accent : theme.line
            }
            onAccepted: {
                if (text.trim().length === 0)
                    return
                todoModel.add(text)
                text = ""
            }
        }
    }
}
