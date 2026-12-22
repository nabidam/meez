import QtQuick

// Small transient message. Used for launch failures and config errors so the board
// never fails silently (docs/06-architecture.md section 5.3).
Item {
    id: root

    property string message: ""
    property bool shown: false

    implicitWidth: bubble.width
    implicitHeight: bubble.height
    opacity: shown ? 1 : 0
    visible: opacity > 0

    function show(text) {
        root.message = text
        root.shown = true
        hideTimer.restart()
    }

    Behavior on opacity {
        NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
    }

    Rectangle {
        id: bubble

        width: label.implicitWidth + 36
        height: label.implicitHeight + 22
        radius: 14
        color: theme.cardAlt
        border.width: 1
        border.color: theme.line

        Text {
            id: label
            anchors.centerIn: parent
            text: root.message
            color: theme.text
            font.pixelSize: 14
        }
    }

    Timer {
        id: hideTimer
        interval: 5000
        onTriggered: root.shown = false
    }
}
