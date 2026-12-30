import QtQuick
import "widgets"

// One card per layout entry. Not a GridView: cards carry their own col/row/spans
// and the board never scrolls (docs/06-architecture.md section 6.1).
//
// Edit mode is a property of the board, not a second screen: cards keep their
// contents, an overlay takes the pointer, and every mutation goes through
// BoardModel, which rejects collisions. The file stays the source of truth.
Item {
    id: root

    objectName: "board"
    property bool editing: false
    property bool pickerOpen: false
    property int selectedIndex: -1
    // Index of the card whose generated settings form is open, or -1.
    property int settingsIndex: -1
    // Widget id whose note editor is open, or empty. The editor is created only
    // while it is open and owns the keyboard and the pointer until it closes.
    property string editorWidgetId: ""
    readonly property bool noteEditorOpen: editorWidgetId.length > 0

    signal notice(string text)

    focus: editing
    Keys.onPressed: (event) => handleKey(event)

    // The board is one named group in the accessible tree; its cards and their
    // controls carry their own names (R11).
    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Board")

    onEditingChanged: {
        pickerOpen = false
        settingsIndex = -1
        if (editing) {
            selectedIndex = boardModel.count > 0 ? 0 : -1
            forceActiveFocus()
        } else {
            selectedIndex = -1
        }
    }

    function openNoteEditor(widgetId) {
        if (widgetId.length === 0)
            return
        pickerOpen = false
        settingsIndex = -1
        editorWidgetId = widgetId
    }

    function closeNoteEditor() {
        editorWidgetId = ""
        forceActiveFocus()
    }

    // Board.qml is the single consumer of widgetCreated: a new Notes card gets its
    // own file, and a duplicate copies the original's note (empty sourceId = add).
    Connections {
        target: boardModel
        function onWidgetCreated(type, id, sourceId) {
            if (type === "notes")
                notesLibrary.create(id, sourceId)
        }
        // R12: a removed Weather card takes only its own cache entry with it.
        function onWidgetRemoved(type, id) {
            if (type === "weather")
                weather.removeCard(id)
        }
    }

    function openSettings(index) {
        if (!root.editing || index < 0 || index >= boardModel.count)
            return
        pickerOpen = false
        settingsIndex = index
    }

    function closeSettings() {
        settingsIndex = -1
        forceActiveFocus()
    }

    // The picker's one add path, shared by the pointer and the screen reader.
    function addWidget(type) {
        const added = boardModel.addWidget(type)
        if (added >= 0) {
            pickerOpen = false
            selectedIndex = added
            forceActiveFocus()
        } else {
            root.notice(qsTr("No free space for this widget."))
        }
    }

    function cellWidth() {
        return (grid.width - 2 * grid.margin - (grid.columns - 1) * grid.gap) / grid.columns
    }

    function cellHeight() {
        return (grid.height - 2 * grid.margin - (grid.rows - 1) * grid.gap) / grid.rows
    }

    // Visual x to logical column. The mirror arithmetic itself lives in
    // GridGeometry::logicalColumn(), so a drag can never flip a column twice;
    // `span` keeps a card from being pushed past the mirrored edge.
    function columnAt(x, span) {
        const step = cellWidth() + grid.gap
        if (step <= 0)
            return 0
        return grid.logicalColumn(Math.round((x - grid.margin) / step), span)
    }

    function rowAt(y) {
        const step = cellHeight() + grid.gap
        if (step <= 0)
            return 0
        return Math.max(0, Math.min(grid.rows - 1, Math.round((y - grid.margin) / step)))
    }

    function selectCard(index) {
        selectedIndex = index
        forceActiveFocus()
    }

    // One removal path for the pointer and the screen reader: both must leave the
    // selection on a real card and the board holding the keyboard (R11).
    function removeCard(index) {
        if (boardModel.removeWidget(index)) {
            selectedIndex = Math.min(selectedIndex, boardModel.count - 1)
            forceActiveFocus()
        }
    }

    function handleKey(event) {
        // The note editor owns the keyboard while it is open: F2, Delete and the
        // arrows must not reach the board underneath it.
        if (noteEditorOpen)
            return

        if (!editing) {
            if (event.key === Qt.Key_F2) {
                editing = true
                event.accepted = true
            }
            return
        }

        // The settings form owns the keyboard while it is open: it closes itself
        // on Esc, and F2 must not drop out of edit mode underneath it.
        if (settingsIndex >= 0) {
            if (event.key === Qt.Key_Escape) {
                closeSettings()
                event.accepted = true
            }
            return
        }

        if (event.key === Qt.Key_Escape) {
            if (pickerOpen)
                pickerOpen = false
            else
                editing = false
            event.accepted = true
            return
        }

        if (selectedIndex < 0 || selectedIndex >= boardModel.count) {
            event.accepted = false
            return
        }

        // Enter opens the selected card's generated settings form.
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            openSettings(selectedIndex)
            event.accepted = true
            return
        }

        if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) {
            if (boardModel.removeWidget(selectedIndex))
                selectedIndex = Math.min(selectedIndex, boardModel.count - 1)
            event.accepted = true
            return
        }

        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
            if (boardModel.count > 0) {
                const back = (event.modifiers & Qt.ShiftModifier) !== 0
                selectedIndex = (selectedIndex + (back ? -1 : 1) + boardModel.count)
                                % boardModel.count
            }
            event.accepted = true
            return
        }

        if (event.key === Qt.Key_D && (event.modifiers & Qt.ControlModifier) !== 0) {
            const copy = boardModel.duplicateWidget(selectedIndex)
            if (copy >= 0)
                selectedIndex = copy
            else
                root.notice(qsTr("No free space for a copy."))
            event.accepted = true
            return
        }

        let dCol = 0
        let dRow = 0
        switch (event.key) {
        // Left and Right are visual steps: GridGeometry turns one into the logical
        // delta the model needs, so a mirrored board moves the card the way the
        // arrow points (R5, KJ7).
        case Qt.Key_Left: dCol = grid.logicalStep(-1); break
        case Qt.Key_Right: dCol = grid.logicalStep(1); break
        case Qt.Key_Up: dRow = -1; break
        case Qt.Key_Down: dRow = 1; break
        default:
            event.accepted = false
            return
        }

        // Alt resizes; a plain arrow moves. Both are rejected by the model when
        // they would collide or leave the grid.
        const resize = (event.modifiers & Qt.AltModifier) !== 0
        boardModel.stepWidget(selectedIndex, dCol, dRow, resize)
        event.accepted = true
    }

    // F2 rather than Ctrl+E: Ctrl+E belongs to whatever text field has focus.
    // Disabled while the note editor is open, so the modal really is modal.
    Shortcut {
        sequence: "F2"
        // The settings form owns the keyboard while it is open: F2 must not drop
        // out of edit mode (and close the form) underneath it (R11).
        enabled: !root.noteEditorOpen && root.settingsIndex < 0
        onActivated: root.editing = !root.editing
    }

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
            // Resolved settings: schema defaults are applied on read, so a card
            // shows the documented default without anything being written.
            required property var settings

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
            readonly property bool isSelected: root.editing && root.selectedIndex === index
            // Board chrome is not inside a mirrored item: the board root is never
            // mirrored, so the delegate decides its own inline end (right in LTR,
            // left in RTL) from the locale instead of relying on anchors to flip
            // (DESIGN "Direction").
            readonly property bool inlineEndRight: !locale.rtl
            property real moveGhostX: 0
            property real moveGhostY: 0
            property real sizeGhostX: 0
            property real sizeGhostWidth: 0
            property real sizeGhostHeight: 0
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
                id: cardLoader

                anchors.fill: parent
                sourceComponent: {
                    switch (card.widgetType) {
                    case "clock": return clockCard
                    case "todo": return todoCard
                    case "shortcuts": return shortcutsCard
                    case "launcher": return launcherCard
                    case "notes": return notesCard
                    case "calendar": return calendarCard
                    case "agenda": return agendaCard
                    case "weather": return weatherCard
                    case "command": return commandCard
                    default: return unknownCard
                    }
                }
            }

            // Cards read their own settings object; the binding follows a save
            // through BoardModel without recreating the card.
            Binding {
                target: cardLoader.item
                property: "cardSettings"
                value: card.settings
                when: cardLoader.item !== null
            }

            // The Notes card owns one file, named after this card's id, and the
            // Weather and Command cards identify their service entry by the same
            // id.
            Binding {
                target: cardLoader.item
                property: "widgetId"
                value: card.widgetId
                when: cardLoader.item !== null
                      && (card.widgetType === "notes" || card.widgetType === "weather"
                          || card.widgetType === "command" || card.widgetType === "launcher")
            }

            // Weather: one board-level service, one location per card. R1 says the
            // board calls setLocation() on creation and whenever settings change;
            // the service is the only thing that hydrates the cache or fetches.
            function syncWeather() {
                if (card.widgetType !== "weather" || cardLoader.item === null)
                    return
                const values = card.settings
                weather.setLocation(card.widgetId,
                                    typeof values.label === "string" ? values.label : "",
                                    values.latitude === undefined ? NaN : Number(values.latitude),
                                    values.longitude === undefined ? NaN : Number(values.longitude))
            }

            // Command: one board-level service, one command per card. R5 says the
            // board calls configure() on creation and whenever settings change;
            // the service validates, clamps and owns every timer and process.
            function syncCommand() {
                if (card.widgetType !== "command" || cardLoader.item === null)
                    return
                const values = card.settings
                command.configure(card.widgetId,
                                  typeof values.command === "string" ? values.command : "",
                                  values.interval === undefined ? 300 : Number(values.interval),
                                  typeof values.format === "string" ? values.format : "text")
            }

            Component.onCompleted: {
                syncWeather()
                syncCommand()
            }
            onSettingsChanged: {
                syncWeather()
                syncCommand()
            }
            onWidgetIdChanged: {
                syncWeather()
                syncCommand()
            }

            // The card asks; the board opens the modal editor above everything.
            Connections {
                target: cardLoader.item
                ignoreUnknownSignals: true
                function onEditRequested() {
                    root.openNoteEditor(card.widgetId)
                }
            }

            // Dimmed contents while editing: the chrome belongs to the layout, not
            // to the widget's own buttons.
            Rectangle {
                anchors.fill: parent
                visible: root.editing
                color: theme.bg
                opacity: 0.45
                radius: card.radius
            }

            Item {
                id: editOverlay

                anchors.fill: parent
                visible: root.editing && !root.noteEditorOpen
                z: 10

                // Board chrome around the card; the badges inside carry their own
                // names, so a screen reader reaches remove and settings in edit
                // mode as well as through the board's own keys (R11).

                Rectangle {
                    anchors.fill: parent
                    radius: card.radius
                    color: "transparent"
                    border.width: card.isSelected ? 2 : 1
                    border.color: card.isSelected ? theme.accent : theme.line
                    opacity: card.isSelected ? 1 : 0.6
                }

                TapHandler {
                    onTapped: root.selectCard(card.index)
                }

                DragHandler {
                    id: moveHandler

                    target: null
                    cursorShape: Qt.SizeAllCursor
                    enabled: root.editing

                    onActiveChanged: {
                        if (active) {
                            root.selectCard(card.index)
                            card.moveGhostX = card.x
                            card.moveGhostY = card.y
                            moveGhost.visible = true
                        } else {
                            const targetCol = root.columnAt(card.moveGhostX, card.colSpan)
                            const targetRow = root.rowAt(card.moveGhostY)
                            if (boardModel.moveWidget(card.index, targetCol, targetRow)) {
                                moveGhost.visible = false
                            } else {
                                flashRect.opacity = 1
                                flashFade.restart()
                                moveBack.restart()
                            }
                        }
                    }

                    onTranslationChanged: {
                        if (active) {
                            card.moveGhostX = Math.max(0, Math.min(root.width - card.width,
                                                                   card.x + translation.x))
                            card.moveGhostY = Math.max(0, Math.min(root.height - card.height,
                                                                   card.y + translation.y))
                        }
                    }
                }

                Rectangle {
                    id: resizeHandle

                    objectName: "resizeHandle"
                    width: 22
                    height: 22
                    radius: 11
                    // Inline end: bottom-right in LTR, bottom-left in RTL. The
                    // anchors are set explicitly because the board root never
                    // mirrors, so nothing would flip them for us (R5).
                    anchors.bottom: parent.bottom
                    anchors.left: card.inlineEndRight ? undefined : parent.left
                    anchors.right: card.inlineEndRight ? parent.right : undefined
                    anchors.margins: 8
                    color: theme.accent
                    border.width: 2
                    border.color: theme.bg

                    DragHandler {
                        id: resizeHandler

                        target: null
                        cursorShape: Qt.SizeFDiagCursor
                        enabled: root.editing

                        onActiveChanged: {
                            if (active) {
                                root.selectCard(card.index)
                                card.sizeGhostX = card.x
                                card.sizeGhostWidth = card.width
                                card.sizeGhostHeight = card.height
                                resizeGhost.visible = true
                            } else {
                                const stepX = root.cellWidth() + grid.gap
                                const stepY = root.cellHeight() + grid.gap
                                const targetColSpan = Math.round((card.sizeGhostWidth + grid.gap) / stepX)
                                const targetRowSpan = Math.round((card.sizeGhostHeight + grid.gap) / stepY)
                                if (boardModel.resizeWidget(card.index, targetColSpan, targetRowSpan)) {
                                    resizeGhost.visible = false
                                } else {
                                    flashRect.opacity = 1
                                    flashFade.restart()
                                    resizeBack.restart()
                                }
                            }
                        }

                        onTranslationChanged: {
                            if (active) {
                                const stepX = root.cellWidth() + grid.gap
                                const stepY = root.cellHeight() + grid.gap
                                const minWidth = Math.max(stepX, 48)
                                const minHeight = Math.max(stepY, 48)
                                // The ghost follows the pointer: with the handle
                                // on the left the card grows to the left and its
                                // far (right) edge stays put. Both directions stop
                                // at the grid edge, so a ghost never leaves the
                                // board.
                                const widthDelta = card.inlineEndRight ? translation.x
                                                                       : -translation.x
                                const maxWidth = card.inlineEndRight
                                                 ? root.width - grid.margin - card.x
                                                 : card.x + card.width - grid.margin
                                card.sizeGhostWidth = Math.max(minWidth,
                                                               Math.min(maxWidth,
                                                                        card.width + widthDelta))
                                card.sizeGhostX = card.inlineEndRight
                                                  ? card.x
                                                  : card.x + card.width - card.sizeGhostWidth
                                card.sizeGhostHeight = Math.max(minHeight,
                                                                Math.min(root.height - card.y,
                                                                         card.height + translation.y))
                            }
                        }
                    }
                }

                // Remove badge. Deliberately above the drag surface so a click
                // removes instead of starting a drag. Inline start: top-left in
                // LTR, top-right in RTL.
                Rectangle {
                    id: removeBadge

                    objectName: "removeBadge"
                    width: 26
                    height: 26
                    radius: 13
                    anchors.top: parent.top
                    anchors.left: card.inlineEndRight ? parent.left : undefined
                    anchors.right: card.inlineEndRight ? undefined : parent.right
                    anchors.margins: 8
                    color: theme.cardAlt
                    border.width: 1
                    border.color: theme.line

                    Text {
                        anchors.centerIn: parent
                        text: "\u00d7"
                        color: theme.muted
                        font.pixelSize: 16
                    }

                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Remove widget")
                    Accessible.onPressAction: root.removeCard(card.index)

                    TapHandler {
                        onTapped: root.removeCard(card.index)
                    }
                }

                // Settings badge: the same form Enter opens for the selected
                // card. Beside the remove badge on the inline-start side, not in
                // the far corner, which the floating toolbar covers on the
                // top-left card.
                Rectangle {
                    id: settingsBadge

                    objectName: "settingsBadge"
                    width: 26
                    height: 26
                    radius: 13
                    anchors.top: removeBadge.top
                    anchors.left: card.inlineEndRight ? removeBadge.right : undefined
                    anchors.right: card.inlineEndRight ? undefined : removeBadge.left
                    anchors.leftMargin: card.inlineEndRight ? 6 : 0
                    anchors.rightMargin: card.inlineEndRight ? 0 : 6
                    color: card.isSelected ? theme.accent : theme.cardAlt
                    border.width: 1
                    border.color: card.isSelected ? theme.accent : theme.line

                    Text {
                        anchors.centerIn: parent
                        text: "\u2699"
                        color: card.isSelected ? theme.bg : theme.muted
                        font.pixelSize: 15
                    }

                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Widget settings")
                    Accessible.onPressAction: root.openSettings(card.index)

                    TapHandler {
                        onTapped: root.openSettings(card.index)
                    }
                }
            }

            // Rejection flash, under the overlay but above the card.
            Rectangle {
                id: flashRect

                anchors.fill: parent
                radius: card.radius
                color: "transparent"
                border.width: 2
                border.color: theme.danger
                opacity: 0
                visible: opacity > 0
                z: 9
            }

            NumberAnimation {
                id: flashFade
                target: flashRect
                property: "opacity"
                from: 1
                to: 0
                duration: 320
                easing.type: Easing.OutCubic
            }

            // Ghosts live on the board root, not inside the clipped card, so a
            // drag can leave its original cell.
            Rectangle {
                id: moveGhost

                parent: root
                visible: false
                z: 150
                x: card.moveGhostX
                y: card.moveGhostY
                width: card.width
                height: card.height
                radius: theme.radius
                color: theme.accent
                opacity: 0.18
                border.width: 2
                border.color: theme.accent
            }

            SequentialAnimation {
                id: moveBack

                NumberAnimation {
                    target: card
                    property: "moveGhostX"
                    to: card.x
                    duration: 160
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: card
                    property: "moveGhostY"
                    to: card.y
                    duration: 160
                    easing.type: Easing.OutCubic
                }
                ScriptAction { script: moveGhost.visible = false }
            }

            Rectangle {
                id: resizeGhost

                parent: root
                visible: false
                z: 150
                x: card.sizeGhostX
                y: card.y
                width: card.sizeGhostWidth
                height: card.sizeGhostHeight
                radius: theme.radius
                color: "transparent"
                border.width: 2
                border.color: theme.accent
            }

            SequentialAnimation {
                id: resizeBack

                ParallelAnimation {
                    NumberAnimation {
                        target: card
                        property: "sizeGhostWidth"
                        to: card.width
                        duration: 160
                        easing.type: Easing.OutCubic
                    }
                    NumberAnimation {
                        target: card
                        property: "sizeGhostHeight"
                        to: card.height
                        duration: 160
                        easing.type: Easing.OutCubic
                    }
                }
                ScriptAction { script: resizeGhost.visible = false }
            }
        }
    }

    // Edit chrome: one toolbar and one picker. Kept out of the delegates so it
    // never scales or clips with a card.
    Rectangle {
        id: toolbar

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Math.max(12, grid.margin)
        width: toolbarRow.width + 36
        height: 52
        radius: 26
        color: theme.cardAlt
        border.width: 1
        border.color: theme.line
        visible: root.editing && !root.noteEditorOpen
        z: 300

        // The toolbar row mirrors once, here: the board root itself never does
        // (R5). Its buttons stay tab stops and Esc is unchanged. An explicitly
        // set Text.AlignLeft below is the inline start: Qt flips an explicit
        // alignment inside a mirrored item, so labels read from the right in fa.
        LayoutMirroring.enabled: locale.rtl
        LayoutMirroring.childrenInherit: true

        Row {
            id: toolbarRow

            objectName: "toolbarRow"
            anchors.centerIn: parent
            spacing: 18

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Edit layout")
                color: theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }

            // R2: the button writes the key and asks for a restart; the running
            // Locale was built at startup, so nothing mirrors until then.
            ToolButton {
                objectName: "languageButton"
                label: config.locale === "fa" ? qsTr("English") : qsTr("فارسی")
                onTapped: {
                    if (config.setLocale(config.locale === "fa" ? "en" : "fa"))
                        root.notice(qsTr("Restart Meez to apply"))
                }
            }

            ToolButton {
                label: qsTr("Add widget")
                onTapped: root.pickerOpen = !root.pickerOpen
            }

            ToolButton {
                label: qsTr("Done")
                onTapped: root.editing = false
            }
        }
    }

    Rectangle {
        id: picker

        anchors.centerIn: parent
        width: 360
        height: pickerColumn.height + 40
        radius: theme.radius
        color: theme.cardAlt
        border.width: 1
        border.color: theme.line
        visible: root.editing && root.pickerOpen && !root.noteEditorOpen
        z: 400

        // One mirror for the picker: its rows, their start-aligned labels and the
        // helper sentence all follow the locale from here (DESIGN "Direction").
        // Text.AlignLeft is the inline start here; Qt flips an explicit alignment
        // inside a mirrored item.
        LayoutMirroring.enabled: locale.rtl
        LayoutMirroring.childrenInherit: true

        Column {
            id: pickerColumn

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 40
            spacing: 10

            Text {
                width: parent.width
                text: qsTr("Add a widget")
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignLeft
            }

            Repeater {
                model: boardModel.catalog()

                delegate: Rectangle {
                    objectName: "pickerRow"

                    required property var modelData

                    width: pickerColumn.width
                    height: 56
                    radius: 14
                    color: theme.card
                    border.width: 1
                    border.color: theme.line

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: theme.text
                        font.pixelSize: 15
                    }

                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name
                    Accessible.onPressAction: root.addWidget(modelData.type)

                    TapHandler {
                        onTapped: root.addWidget(modelData.type)
                    }
                }
            }

            Text {
                width: parent.width
                text: qsTr("Arrows move · Alt+arrows resize · Delete removes · Esc exits")
                color: theme.muted
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }
        }
    }

    // Generated settings form for the selected card. Above the toolbar (300) and
    // the picker (400), and created only while it is open, so every open starts
    // from the stored values and no half-typed state survives a Cancel.
    Loader {
        id: settingsLoader

        anchors.fill: parent
        z: 500
        active: root.settingsIndex >= 0 && root.editing
        source: "SettingsPanel.qml"

        onLoaded: {
            item.index = root.settingsIndex
            item.closed.connect(function() { root.closeSettings() })
        }
    }

    // The note editor: created only while open, above the settings form, and
    // modal. Board.qml owns the lifetime; the card only asks.
    Loader {
        id: noteEditorLoader

        anchors.fill: parent
        z: 600
        active: root.noteEditorOpen
        source: "NoteEditor.qml"

        onLoaded: {
            item.widgetId = root.editorWidgetId
            const index = root.noteIndex(root.editorWidgetId)
            item.cardTitle = index >= 0 && index < boardModel.count
                             ? String(boardModel.widgetAt(index).settings.title || "") : ""
            item.closed.connect(function() { root.closeNoteEditor() })
        }
    }

    function noteIndex(widgetId) {
        for (let i = 0; i < boardModel.count; ++i) {
            if (boardModel.widgetAt(i).id === widgetId)
                return i
        }
        return -1
    }

    component ToolButton: Rectangle {
        id: button

        property string label
        signal tapped

        implicitWidth: labelText.implicitWidth + 26
        implicitHeight: 34
        radius: 17
        color: theme.card
        border.width: 1
        border.color: theme.line

        // DESIGN "Edit toolbar": the buttons are tab stops, so tabbing reaches
        // the Language button too and a screen reader gets its label.
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: button.label
        Accessible.onPressAction: button.tapped()

        Keys.onReturnPressed: button.tapped()
        Keys.onSpacePressed: button.tapped()
        Keys.onEnterPressed: button.tapped()

        Text {
            id: labelText
            anchors.centerIn: parent
            text: button.label
            color: theme.text
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: button.tapped()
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
        id: launcherCard
        LauncherCard {}
    }

    Component {
        id: notesCard
        NotesCard {}
    }

    Component {
        id: calendarCard
        CalendarCard {}
    }

    Component {
        id: agendaCard
        AgendaCard {}
    }

    Component {
        id: weatherCard
        WeatherCard {}
    }

    Component {
        id: commandCard
        CommandCard {}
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
