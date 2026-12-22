import QtQuick
import "widgets"

// One card per layout entry. Not a GridView: cards carry their own col/row/spans
// and the board never scrolls (docs/06-architecture.md section 6.1).
Item {
    id: root

    Repeater {
        model: boardModel

        delegate: Rectangle {
            id: card

            required property int index
            required property string widgetId
            required property string widgetType
            required property int col
            required property int row
            required property int colSpan
            required property int rowSpan

            // `rect()` is a method, so the dependencies are touched explicitly:
            // otherwise a resize would move the background but not the cards.
            readonly property rect cell: {
                grid.width
                grid.height
                grid.margin
                grid.gap
                grid.columns
                grid.mirrored
                return grid.rect(col, row, colSpan, rowSpan)
            }

            x: cell.x
            y: cell.y
            width: cell.width
            height: cell.height
            radius: theme.radius
            color: theme.card
            border.width: 1
            border.color: theme.line
            clip: true

            Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on height { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

            Loader {
                anchors.fill: parent
                sourceComponent: {
                    switch (card.widgetType) {
                    case "clock": return clockCard
                    case "todo": return todoCard
                    case "shortcuts": return shortcutsCard
                    default: return unknownCard
                    }
                }
            }
        }
    }

    Component {
        id: clockCard
        ClockCard {}
    }

    Component {
        id: todoCard
        TodoCard {}
    }

    Component {
        id: shortcutsCard
        ShortcutsCard {}
    }

    Component {
        id: unknownCard

        Item {
            Text {
                anchors.centerIn: parent
                text: qsTr("Unknown widget")
                color: theme.muted
                font.pixelSize: 14
            }
        }
    }
}
