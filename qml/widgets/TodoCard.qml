import QtQuick
import QtQuick.Controls
import Meez 1.0

// Markdown todo list: the file is the source of truth and is hand-editable.
// Only `- [ ]` / `- [x]` lines are shown; everything else is preserved (M1).
//
// `title` and `showCompleted` come from the card's settings. Filtering is a real
// proxy over the shared model: ticking a visible row still writes the right todo,
// and adding keeps working (docs/13-plugin-platform.md section 7).
Item {
    id: root

    objectName: "todoCard"
    property var cardSettings: ({})

    readonly property string heading: {
        const title = root.cardSettings.title
        return (typeof title === "string" && title.trim().length > 0) ? title : qsTr("Todo")
    }
    readonly property bool showCompleted: root.cardSettings.showCompleted !== false
    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    // Contents mirror once, here (R5): the checkbox and the drag-free rows start
    // on the right in fa, and the board root stays LTR. Their explicit
    // Text.AlignLeft is the inline start: Qt flips an explicit alignment inside a
    // mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Accessible.role: Accessible.Grouping
    Accessible.name: root.heading

    TodoFilterModel {
        id: visibleTodos
        sourceModel: todoModel
        showCompleted: root.showCompleted
    }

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
                text: root.heading
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                width: parent.width - counter.width - 8
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                id: counter
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: list.count === 0 ? qsTr("empty") : String(list.count)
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
            model: visibleTodos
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

                Accessible.role: Accessible.CheckBox
                Accessible.name: rowItem.text
                Accessible.checkable: true
                Accessible.checked: rowItem.done
                Accessible.onPressAction: visibleTodos.toggle(rowItem.index)

                Rectangle {
                    id: hover
                    anchors.fill: parent
                    radius: 8
                    color: hoverArea.containsMouse ? theme.cardAlt : "transparent"
                }

                Rectangle {
                    id: box

                    objectName: "todoCheck"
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
                    horizontalAlignment: Text.AlignLeft
                }

                MouseArea {
                    id: hoverArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: visibleTodos.toggle(rowItem.index)
                }
            }
        }

        TextField {
            id: input

            objectName: "todoInput"
            width: parent.width
            placeholderText: qsTr("Add a task and press Enter")
            placeholderTextColor: theme.muted
            color: theme.text
            font.pixelSize: 14
            leftPadding: 12
            rightPadding: 12

            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("New task")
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
