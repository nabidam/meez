import QtQuick

// Time, the Gregorian date and the Jalali date. Jalali is shown even in an English
// UI: it is a first-class calendar, not a translated string (ADR-005).
Item {
    id: root

    Column {
        anchors.fill: parent
        anchors.margins: Math.round(Math.min(root.width, root.height) * 0.055) + 10
        spacing: Math.round(root.height * 0.02)

        Text {
            text: clock.time
            color: theme.text
            font.pixelSize: Math.max(20, Math.min(root.height * 0.36, root.width * 0.2))
            font.weight: Font.Light
            font.letterSpacing: -1
            elide: Text.ElideRight
            width: parent.width
        }

        Text {
            text: clock.date
            color: theme.muted
            font.pixelSize: Math.max(12, Math.min(root.height * 0.1, root.width * 0.042))
            elide: Text.ElideRight
            width: parent.width
        }

        Text {
            text: clock.jalaliDate + " · " + qsTr("Jalali")
            color: theme.muted
            opacity: 0.75
            font.pixelSize: Math.max(11, Math.min(root.height * 0.085, root.width * 0.036))
            elide: Text.ElideRight
            width: parent.width
        }
    }
}
