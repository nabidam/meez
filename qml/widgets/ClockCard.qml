import QtQuick

// Time, the Gregorian date and the Jalali date. Jalali is shown even in an English
// UI: it is a first-class calendar, not a translated string (ADR-005).
//
// Format, seconds and calendar are per card. `cardSettings` is the resolved
// settings object from BoardModel, so the defaults live in the widget catalogue
// and not here (docs/13-plugin-platform.md section 7). One host timer still ticks
// every clock: reading `clock.revision` re-evaluates the strings once a second.
Item {
    id: root

    objectName: "clockCard"
    property var cardSettings: ({})

    readonly property string timeFormat: cardSettings.format === "12h" ? "12h" : "24h"
    readonly property bool withSeconds: cardSettings.seconds !== false
    readonly property string calendar: cardSettings.calendar || "both"
    readonly property bool showsGregorian: calendar !== "jalali"
    readonly property bool showsJalali: calendar !== "gregorian"

    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr("Clock")

    // Contents mirror once, here: the board root never mirrors, and the clock's
    // three lines should start on the right in fa (R5, DESIGN "Direction").
    // Their explicit Text.AlignLeft is the inline start: Qt flips an explicit
    // alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Column {
        anchors.fill: parent
        anchors.margins: Math.round(Math.min(root.width, root.height) * 0.055) + 10
        spacing: Math.round(root.height * 0.02)

        Text {
            text: {
                clock.revision
                return clock.timeText(root.timeFormat, root.withSeconds)
            }
            color: theme.text
            font.pixelSize: Math.max(20, Math.min(root.height * 0.36, root.width * 0.2))
            font.weight: Font.Light
            font.letterSpacing: -1
            elide: Text.ElideRight
            width: parent.width
            horizontalAlignment: Text.AlignLeft
        }

        Text {
            visible: root.showsGregorian
            text: {
                clock.revision
                return clock.dateText("gregorian")
            }
            color: theme.muted
            font.pixelSize: Math.max(12, Math.min(root.height * 0.1, root.width * 0.042))
            elide: Text.ElideRight
            width: parent.width
            horizontalAlignment: Text.AlignLeft
        }

        Text {
            visible: root.showsJalali
            text: {
                clock.revision
                return clock.dateText("jalali") + " · " + qsTr("Jalali")
            }
            color: theme.muted
            opacity: 0.75
            font.pixelSize: Math.max(11, Math.min(root.height * 0.085, root.width * 0.036))
            elide: Text.ElideRight
            width: parent.width
            horizontalAlignment: Text.AlignLeft
        }
    }
}
