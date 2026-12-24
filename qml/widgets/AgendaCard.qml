import QtQuick
import QtQuick.Controls

// The next few days of read-only events (R9). Groups come from
// CalendarService::agenda() already ordered: all-day events first, then timed
// events by start, with empty days omitted. Labels come from Locale, so the card
// holds no date arithmetic and no second clock.
Item {
    id: root

    objectName: "agendaCard"
    property var cardSettings: ({})

    readonly property string heading: {
        const title = root.cardSettings.title
        return (typeof title === "string" && title.trim().length > 0) ? title : qsTr("Agenda")
    }
    readonly property int days: {
        const value = Number(root.cardSettings.days)
        if (!isFinite(value))
            return 7
        return Math.max(1, Math.min(14, Math.round(value)))
    }
    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    // Today's ISO date, as the agenda window's anchor. Locale stays the one date
    // source; the clock's tick is only a "ask again" nudge, and the property
    // changes when the date actually rolls over. Keeping clock.revision out of
    // `rows` means the row model is not rebuilt 1 Hz.
    property string today: locale.todayIso()

    Connections {
        target: clock
        function onTick() {
            const current = locale.todayIso()
            if (current !== root.today)
                root.today = current
        }
    }

    // Flattened rows: one day label, then its events. `rows` names its
    // dependencies explicitly, so a calendar reload, a language change or a new
    // day all rebuild it.
    readonly property var rows: {
        calendar.revision
        locale.code
        root.days
        root.today
        const groups = calendar.agenda(root.today, root.days)
        const result = []
        for (let g = 0; g < groups.length; ++g) {
            const group = groups[g]
            result.push({
                kind: "day",
                label: locale.dayLabel(group.dayIso, locale.calendarSystem()),
                time: "",
                allDay: false,
            })
            for (let e = 0; e < group.events.length; ++e) {
                const event = group.events[e]
                result.push({
                    kind: "event",
                    label: event.title.length > 0 ? event.title : qsTr("Untitled event"),
                    time: event.allDay ? "" : locale.timeLabel(event.startIso),
                    allDay: event.allDay,
                })
            }
        }
        return result
    }
    readonly property int eventCount: {
        let count = 0
        for (let i = 0; i < root.rows.length; ++i) {
            if (root.rows[i].kind === "event")
                ++count
        }
        return count
    }

    // The explicit Text.AlignLeft on the prose below is the inline start: Qt flips
    // an explicit alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Accessible.role: Accessible.Grouping
    Accessible.name: root.heading

    Column {
        id: content

        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.4)

        Item {
            id: header
            width: parent.width
            height: titleText.implicitHeight

            Text {
                id: titleText
                objectName: "agendaTitle"
                anchors.left: parent.left
                anchors.right: counter.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: root.heading
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                id: counter
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: locale.number(root.eventCount)
                color: theme.muted
                font.pixelSize: 13
            }
        }

        // Error: the calendar path could not be read. Not an empty agenda, and
        // never shown together with one of the empty sentences below.
        Text {
            id: errorText

            objectName: "agendaError"
            width: parent.width
            visible: calendar.lastError.length > 0
            text: calendar.lastError
            color: theme.danger
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignLeft
        }

        // Empty states: no calendar events at all, versus nothing in this window.
        Text {
            id: emptyText

            objectName: "agendaEmpty"
            width: parent.width
            visible: calendar.lastError.length === 0 && root.rows.length === 0
            text: calendar.eventCount === 0
                  ? qsTr("No calendar events yet.")
                  : qsTr("Nothing coming up in the next days.")
            color: theme.muted
            font.pixelSize: 14
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignLeft
        }

        // Read-only rows: no selection, no tab stop. Hover is the only way into
        // the list; while the pointer is over it the arrows scroll, and the wheel
        // goes through Flickable. Column skips the hidden texts, so only a visible
        // sentence takes height away from the list.
        ListView {
            id: list

            objectName: "agendaList"
            width: parent.width
            height: Math.max(0, content.height - header.height
                             - (errorText.visible ? errorText.height : 0)
                             - (emptyText.visible ? emptyText.height : 0)
                             - content.spacing * (1 + (errorText.visible ? 1 : 0)
                                                  + (emptyText.visible ? 1 : 0)))
            visible: root.rows.length > 0
            clip: true
            model: root.rows
            boundsBehavior: Flickable.StopAtBounds

            // R9: rows are not tab stops and nothing is selectable. Hover is the
            // only way into the list's focus, so the board's edit-mode arrows keep
            // the keyboard while the card is being moved or resized.
            activeFocusOnTab: false
            keyNavigationEnabled: false

            Accessible.role: Accessible.List
            Accessible.name: qsTr("Upcoming events")

            Keys.onUpPressed: function(event) {
                list.contentY = Math.max(list.originY, list.contentY - list.height * 0.25)
                event.accepted = true
            }
            Keys.onDownPressed: function(event) {
                const limit = Math.max(list.originY, list.contentHeight - list.height)
                list.contentY = Math.min(limit, list.contentY + list.height * 0.25)
                event.accepted = true
            }

            HoverHandler {
                id: hover

                // Hover is the only way in and out of the list's keyboard focus.
                // `forceActiveFocus` is deliberate: the board root may hold the
                // active focus, and a plain `focus: true` would not win the scope.
                onHoveredChanged: {
                    if (hovered)
                        list.forceActiveFocus()
                    else
                        list.focus = false
                }
            }

            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AsNeeded
                                                         : ScrollBar.AlwaysOff
                width: 4
            }

            delegate: Item {
                id: rowItem

                required property var modelData

                width: list.width
                height: rowItem.modelData.kind === "day" ? 26 : 24

                Text {
                    id: dayText
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    visible: rowItem.modelData.kind === "day"
                    text: rowItem.modelData.label
                    color: theme.text
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Text {
                    id: timeText
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    visible: rowItem.modelData.kind === "event"
                             && String(rowItem.modelData.time).length > 0
                    text: rowItem.modelData.time
                    color: theme.muted
                    font.pixelSize: 12
                }

                Text {
                    id: eventText
                    anchors.left: timeText.visible ? timeText.right : parent.left
                    anchors.leftMargin: timeText.visible ? 10 : 0
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: rowItem.modelData.kind === "event"
                    text: rowItem.modelData.label
                    color: theme.text
                    font.pixelSize: 14
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }
            }
        }
    }
}
