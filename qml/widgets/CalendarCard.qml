import QtQuick

// The month card (R10). Every month fact comes from the service: the 42 cells,
// the previous and next month's anchors, the day length, today's cell and the
// event counts. QML does no date arithmetic and holds no second clock; names and
// digits come from Locale, so a Jalali card is the same layout with other labels.
//
// `calendar`, `locale`, `theme` and `clock` are context properties. The card never
// writes: the service is read-only and no card removes a file (R12).
Item {
    id: root

    objectName: "calendarCard"
    property var cardSettings: ({})

    // "auto" is the schema default and follows the interface locale through
    // Locale::calendarSystem(); an explicit setting always wins.
    readonly property string system: {
        const value = root.cardSettings.system
        return (value === "gregorian" || value === "jalali") ? value : locale.calendarSystem()
    }

    // The visible month and the selected day, both Gregorian ISO strings, because
    // the stored dates and the .ics values are Gregorian. The service normalizes
    // the anchor and owns the month boundaries; QML never adds or subtracts days.
    property string anchorIso: locale.todayIso()
    property string selectedIso: locale.todayIso()

    // Locale stays the one date source. The clock's tick is only a nudge, so the
    // 42-cell model is not rebuilt once a second and `isToday` still moves at
    // midnight.
    property string today: locale.todayIso()

    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    Connections {
        target: clock
        function onTick() {
            const current = locale.todayIso()
            if (current !== root.today)
                root.today = current
        }
    }

    // `view` names its dependencies explicitly: a calendar reload, a language
    // change, a new setting, a new month or a new day all rebuild it.
    readonly property var view: {
        calendar.revision
        locale.code
        root.system
        root.anchorIso
        root.today
        return calendar.monthView(root.anchorIso, root.system, locale.firstDayOfWeek(),
                                  root.today)
    }
    readonly property var cells: root.view.cells !== undefined ? root.view.cells : []
    readonly property string monthLabel: root.anchorIso.length > 0
                                       ? locale.monthLabel(root.anchorIso, root.system) : ""

    // The weekday row rides on the first seven cells: cell 0 is the week start the
    // service used, so the header can never disagree with the grid's first column.
    readonly property var weekdayLabels: {
        const result = []
        const list = root.cells
        for (let index = 0; index < 7; ++index) {
            result.push(list.length > index ? locale.weekdayLabel(list[index].iso, root.system)
                                            : "")
        }
        return result
    }

    readonly property int monthEventCount: {
        let count = 0
        const list = root.cells
        for (let index = 0; index < list.length; ++index) {
            if (list[index].inMonth && list[index].eventCount > 0)
                ++count
        }
        return count
    }

    // Empty states, one sentence at a time. The error row is never shown next to
    // one of these, and none of them is a blank frame (PLAN §4).
    readonly property string emptySentence: {
        if (calendar.paths.length === 0)
            return qsTr("No calendar configured.")
        // A month beyond the materialized window is expanded on demand (R9), so
        // an empty month here is genuinely empty, not unseen.
        if (calendar.eventCount === 0)
            return qsTr("No calendar events yet.")
        return qsTr("No events this month.")
    }

    // Selected-day footer: all-day first, then timed rows with their 24-hour time.
    // The service already ordered them; only the cut to three happens here.
    readonly property var selectedEvents: {
        calendar.revision
        return root.selectedIso.length > 0 ? calendar.eventsForDay(root.selectedIso) : []
    }
    readonly property var footerRows: {
        locale.code
        const events = root.selectedEvents
        const rows = []
        const limit = Math.min(3, events.length)
        for (let index = 0; index < limit; ++index) {
            const event = events[index]
            rows.push({
                time: event.allDay ? "" : locale.timeLabel(event.startIso),
                label: String(event.title).length > 0 ? String(event.title)
                                                      : qsTr("Untitled event"),
            })
        }
        return rows
    }
    readonly property int moreCount: Math.max(0, root.selectedEvents.length - 3)
    readonly property string selectedLabel: root.selectedIso.length > 0
                                           ? locale.dayLabel(root.selectedIso, root.system) : ""

    // The accessible name of one day cell: the localized day first, then the state
    // a sighted user reads from the fill, the outline and the dot.
    function cellName(cell) {
        if (!cell || cell.iso === undefined)
            return ""
        const parts = [locale.dayLabel(cell.iso, root.system)]
        if (cell.isToday)
            parts.push(qsTr("today"))
        if (cell.eventCount > 0) {
            // %n is filled by Qt's own locale, which is not the board's, so the
            // count is localized here too (KJ6: Persian digits everywhere).
            const events = qsTr("%n event(s)", "", cell.eventCount)
            parts.push(events.replace(String(cell.eventCount),
                                      locale.digits(String(cell.eventCount))))
        }
        return parts.join(", ")
    }

    // The selected day's day number in the current month, read from the service's
    // cells. -1 when the selected day is not in this grid.
    function selectedDayNumber() {
        const list = root.cells
        for (let index = 0; index < list.length; ++index) {
            if (list[index].iso === root.selectedIso)
                return list[index].day
        }
        return -1
    }

    // Keep the same day number in the new month, clamped to its last day. The
    // cells run in date order, so the last in-month cell is that month's end: no
    // month length is computed here and no date is constructed here.
    function selectInMonth(cellsOfMonth, dayNumber) {
        if (dayNumber < 0)
            return ""
        let last = ""
        let match = ""
        for (let index = 0; index < cellsOfMonth.length; ++index) {
            const cell = cellsOfMonth[index]
            if (!cell.inMonth)
                continue
            last = cell.iso
            if (cell.day === dayNumber)
                match = cell.iso
        }
        return match.length > 0 ? match : last
    }

    function showMonth(anchorIso, dayNumber) {
        if (anchorIso.length === 0)
            return
        const view = calendar.monthView(anchorIso, root.system, locale.firstDayOfWeek(),
                                        root.today)
        if (view.cells === undefined)
            return
        root.anchorIso = String(view.anchorIso)
        const selected = root.selectInMonth(view.cells, dayNumber)
        if (selected.length > 0)
            root.selectedIso = selected
    }

    function goPrevious() {
        root.showMonth(root.view.prevAnchorIso, root.selectedDayNumber())
    }

    function goNext() {
        root.showMonth(root.view.nextAnchorIso, root.selectedDayNumber())
    }

    function goToday() {
        const iso = locale.todayIso()
        root.anchorIso = iso
        root.selectedIso = iso
    }

    // A delegate may not drop its tab stop while it is the active focus item
    // (Qt refuses and the grid would keep two), so a month move parks the
    // keyboard on the card for the length of one call. The card is not a focus
    // item otherwise: a persistent `focus: true` would steal the window's first
    // focus at launch and shift the whole tab order (KJ7).
    function parkFocusFromCell() {
        const item = root.cellForIso(root.selectedIso)
        if (!item || !item.activeFocus)
            return
        root.focus = true
        root.forceActiveFocus()
        root.focus = false
    }

    // The delegate for one ISO day, or null while the grid has not built it.
    function cellForIso(iso) {
        for (let index = 0; index < cellsRepeater.count; ++index) {
            const item = cellsRepeater.itemAt(index)
            if (item && item.modelData !== undefined && item.modelData.iso === iso)
                return item
        }
        return null
    }

    // Selection always moves the focus first, then the value: the newly selected
    // cell is the one tab stop, and the old one stops being a tab stop only after
    // the focus has left it (R11).
    function selectDay(iso) {
        if (iso.length === 0)
            return
        const item = root.cellForIso(iso)
        if (item)
            item.forceActiveFocus()
        root.selectedIso = iso
    }

    // Roving focus (R11, DESIGN "Focus and access"): the grid is one tab stop on
    // the selected day. After a move the newly selected cell takes the active
    // focus, so the next arrow lands there and a screen reader reads that day.
    function focusSelectedDay() {
        const item = root.cellForIso(root.selectedIso)
        if (item)
            item.forceActiveFocus()
    }

    // One arrow step. The day offset is a visual step converted by
    // GridGeometry::logicalStep(), the same mirror the drag and the board arrows
    // use, so the mirrored grid moves with the arrow and never twice. The month
    // label follows only when the target leaves the visible six weeks.
    function stepSelection(days) {
        if (days === 0 || root.selectedIso.length === 0)
            return
        const target = calendar.dateStep(root.selectedIso, days)
        if (target.length === 0)
            return
        const item = root.cellForIso(target)
        if (item) {
            item.forceActiveFocus()
            root.selectedIso = target
            return
        }
        // The target is off the visible six weeks: leave the grid, then let the
        // rebuilt month take the focus on its selected cell.
        root.parkFocusFromCell()
        root.selectedIso = target
        root.anchorIso = target
        Qt.callLater(root.focusSelectedDay)
    }

    function handleDayKey(event) {
        switch (event.key) {
        // Left and Right are visual steps: GridGeometry turns one into the day
        // delta the calendar needs (R11, KJ7).
        case Qt.Key_Left: root.stepSelection(grid.logicalStep(-1)); break
        case Qt.Key_Right: root.stepSelection(grid.logicalStep(1)); break
        case Qt.Key_Up: root.stepSelection(-7); break
        case Qt.Key_Down: root.stepSelection(7); break
        case Qt.Key_PageUp:
            root.parkFocusFromCell()
            root.goPrevious()
            Qt.callLater(root.focusSelectedDay)
            break
        case Qt.Key_PageDown:
            root.parkFocusFromCell()
            root.goNext()
            Qt.callLater(root.focusSelectedDay)
            break
        case Qt.Key_Home:
            root.parkFocusFromCell()
            root.goToday()
            Qt.callLater(root.focusSelectedDay)
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            root.selectDay(root.selectedIso)
            break
        default:
            event.accepted = false
            return
        }
        event.accepted = true
    }

    Accessible.role: Accessible.Grouping
    Accessible.name: root.monthLabel
    // The explicit Text.AlignLeft on the prose below is the inline start: Qt flips
    // an explicit alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Column {
        id: content

        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.35)

        // Header: the month label, then previous / today / next. The buttons are
        // tab stops with names; the label is the only title this card has (the
        // schema carries no title field, by design).
        Item {
            id: header

            width: parent.width
            height: 30

            Text {
                id: monthText

                objectName: "calendarMonthLabel"
                anchors.left: parent.left
                anchors.right: headerRow.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: root.monthLabel
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Row {
                id: headerRow

                objectName: "calendarNavRow"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6

                // The row is inside the mirrored card, so the arrow glyphs are
                // bound to the locale direction: "previous" always points at the
                // reading start, and the accessible name stays the same (R5).
                NavButton {
                    objectName: "calendarPrevButton"
                    label: locale.rtl ? "\u203A" : "\u2039"
                    accessibleName: qsTr("Previous month")
                    onTapped: root.goPrevious()
                }

                NavButton {
                    objectName: "calendarTodayButton"
                    label: qsTr("Today")
                    accessibleName: qsTr("Show today")
                    onTapped: root.goToday()
                }

                NavButton {
                    objectName: "calendarNextButton"
                    label: locale.rtl ? "\u2039" : "\u203A"
                    accessibleName: qsTr("Next month")
                    onTapped: root.goNext()
                }
            }
        }

        // Error: the calendar path could not be read. Never shown together with an
        // empty sentence; the grid below still shows the days it can name.
        Text {
            id: errorText

            objectName: "calendarError"
            width: parent.width
            visible: calendar.lastError.length > 0
            text: calendar.lastError
            color: theme.danger
            font.pixelSize: 12
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft
        }

        // Empty states: no calendar at all, no events at all, or none this month.
        Text {
            id: emptyText

            objectName: "calendarEmpty"
            width: parent.width
            visible: calendar.lastError.length === 0 && root.monthEventCount === 0
            text: root.emptySentence
            color: theme.muted
            font.pixelSize: 12
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft
        }

        // Weekday row: seven labels taken from the grid's own first week.
        Item {
            id: weekdayRow

            width: parent.width
            height: 18

            Row {
                anchors.fill: parent

                Repeater {
                    model: root.weekdayLabels

                    delegate: Text {
                        required property string modelData

                        width: weekdayRow.width / 7
                        height: weekdayRow.height
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: modelData
                        color: theme.muted
                        font.pixelSize: 12
                        // Uppercase is an English habit; Persian weekdays keep their
                        // own letter case (DESIGN "Type and spacing").
                        font.capitalization: locale.rtl ? Font.MixedCase : Font.AllUppercase
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // The 42 cells: exactly the service's grid, 7 columns by 6 rows. The height
        // is whatever the header, the weekday row and the footer leave, so a small
        // card shrinks the grid instead of overlapping the footer.
        Item {
            id: cellsArea

            width: parent.width
            height: Math.max(0, content.height - header.height - weekdayRow.height
                             - footer.implicitHeight
                             - (errorText.visible ? errorText.height : 0)
                             - (emptyText.visible ? emptyText.height : 0)
                             - content.spacing * (3 + (errorText.visible ? 1 : 0)
                                                  + (emptyText.visible ? 1 : 0)))
            clip: true

            Grid {
                id: cellsGrid

                width: parent.width
                height: parent.height
                columns: 7

                Repeater {
                    id: cellsRepeater

                    model: root.cells

                    delegate: Rectangle {
                        id: cell

                        required property int index
                        required property var modelData

                        readonly property bool inMonth: cell.modelData.inMonth === true
                        readonly property bool isToday: cell.modelData.isToday === true
                        readonly property bool isSelected: root.selectedIso === cell.modelData.iso
                        readonly property int eventCount: Number(cell.modelData.eventCount)

                        objectName: "calendarDayCell"
                        width: cellsGrid.width / 7
                        height: cellsGrid.height / 6
                        radius: 8
                        color: cell.isSelected ? theme.cardAlt : "transparent"
                        // Today is an accent outline, selected is a fill with an
                        // accent border, focus is the 2 px ring (DESIGN "Calendar
                        // month"); out-of-month days lose emphasis through weight.
                        border.width: cell.activeFocus ? 2
                                                       : ((cell.isToday || cell.isSelected) ? 1 : 0)
                        border.color: theme.accent

                        // One tab stop, on the selected day (R11). The other 41
                        // cells stay pointer targets and screen-reader children,
                        // not tab stops; arrows rove the focus.
                        activeFocusOnTab: cell.isSelected
                        Accessible.role: Accessible.Button
                        Accessible.name: root.cellName(cell.modelData)
                        Accessible.onPressAction: root.selectDay(cell.modelData.iso)

                        Text {
                            id: dayNumber

                            objectName: "calendarDayNumber"
                            anchors.top: parent.top
                            anchors.topMargin: Math.round(cell.height * 0.12)
                            anchors.horizontalCenter: parent.horizontalCenter
                            visible: cell.inMonth
                            text: locale.number(cell.modelData.day)
                            color: cell.inMonth ? theme.text : theme.muted
                            font.pixelSize: 13
                            font.weight: cell.inMonth ? Font.Normal : Font.Light
                        }

                        Item {
                            id: marker

                            readonly property bool shown: cell.inMonth && cell.eventCount > 0

                            visible: marker.shown
                            height: 12
                            width: dot.width + (cell.eventCount > 1
                                                ? 4 + countText.implicitWidth : 0)
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: Math.round(cell.height * 0.06)
                            anchors.horizontalCenter: parent.horizontalCenter

                            Rectangle {
                                id: dot

                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: 5
                                height: 5
                                radius: 2.5
                                color: theme.accent
                            }

                            Text {
                                id: countText

                                visible: cell.eventCount > 1
                                anchors.left: dot.right
                                anchors.leftMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                text: locale.number(cell.eventCount)
                                color: theme.accent
                                font.pixelSize: 12
                            }
                        }

                        TapHandler {
                            onTapped: {
                                cell.forceActiveFocus()
                                root.selectDay(cell.modelData.iso)
                            }
                        }

                        Keys.onPressed: (event) => root.handleDayKey(event)
                    }
                }
            }
        }

        // Footer: the selected day, up to three of its titles, then "+N more".
        Column {
            id: footer

            width: parent.width
            spacing: 2

            Text {
                objectName: "calendarSelectedDay"
                width: parent.width
                visible: root.selectedLabel.length > 0
                text: root.selectedLabel
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Repeater {
                model: root.footerRows

                delegate: Item {
                    id: footerRow

                    required property var modelData

                    width: footer.width
                    height: 20

                    Text {
                        id: rowTime

                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        visible: footerRow.modelData.time.length > 0
                        text: footerRow.modelData.time
                        color: theme.muted
                        font.pixelSize: 12
                    }

                    Text {
                        objectName: "calendarFooterRow"
                        anchors.left: rowTime.visible ? rowTime.right : parent.left
                        anchors.leftMargin: rowTime.visible ? 8 : 0
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: footerRow.modelData.label
                        color: theme.text
                        font.pixelSize: 14
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignLeft
                    }
                }
            }

            Text {
                objectName: "calendarMore"
                width: parent.width
                visible: root.moreCount > 0
                text: qsTr("+%1 more").arg(locale.number(root.moreCount))
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
        }
    }

    // The card's only button shape. Every use supplies the label a screen reader
    // reads and the glyph the pointer shows.
    component NavButton: Rectangle {
        id: button

        property string label
        property string accessibleName
        signal tapped

        width: buttonLabel.implicitWidth + 20
        height: 28
        radius: 14
        color: theme.cardAlt
        border.width: 1
        border.color: button.activeFocus ? theme.accent : theme.line

        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: button.accessibleName
        Accessible.onPressAction: button.tapped()

        Text {
            id: buttonLabel
            anchors.centerIn: parent
            text: button.label
            color: theme.text
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: button.tapped()
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space) {
                button.tapped()
                event.accepted = true
            }
        }
    }
}
