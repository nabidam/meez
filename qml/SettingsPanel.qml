import QtQuick
import QtQuick.Controls

// Generated settings form for one card. The fields, the defaults and the
// validation all come from the widget's schema (docs/13-plugin-platform.md
// section 7), so three built-ins share one panel and adding a fourth needs no QML
// here. Nothing is written until Save: opening the form only reads, and Cancel
// throws the edits away.
FocusScope {
    id: root

    objectName: "settingsPanel"
    property int index: -1
    property var fields: []
    // The form's working copy. `seed` keeps the values the form opened with, so
    // an editor fills itself in once and its text does not rebind while typing.
    property var values: ({})
    property var seed: ({})
    property bool saveFailed: false

    signal closed()

    readonly property var errors: index >= 0 ? boardModel.settingsErrors(index, values) : ({})
    readonly property bool canSave: Object.keys(errors).length === 0

    focus: true

    // One mirror, here: the form is loaded above the (never mirrored) board root,
    // so its labels, the inline-start switch and the button row flip once (R5).
    // Their explicit Text.AlignLeft is the inline start: Qt flips an explicit
    // alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    onIndexChanged: reload()
    Component.onCompleted: {
        reload()
        forceActiveFocus()
    }

    function reload() {
        saveFailed = false
        if (index < 0) {
            fields = []
            values = ({})
            seed = ({})
            return
        }
        const stored = boardModel.settingsValues(index)
        // Seed first: setting `fields` builds the editors synchronously, and each
        // one reads its initial value from `seed` as it loads.
        seed = stored
        values = Object.assign({}, stored)
        fields = boardModel.settingsFields(index)
    }

    function setValue(key, value) {
        const next = Object.assign({}, root.values)
        if (value === undefined)
            delete next[key]
        else
            next[key] = value
        root.values = next
    }

    function save() {
        if (!root.canSave) {
            // Save stays clickable; an invalid form scrolls to the field that
            // explains itself rather than leaving a dead button with no reason.
            root.revealFirstProblem()
            return
        }
        // Whole-object replacement: BoardModel validates again, keeps unknown
        // keys that were already in the file, and debounces the write.
        if (boardModel.setWidgetSettings(root.index, root.values))
            root.closed()
        else
            root.saveFailed = true
    }

    function revealFirstProblem() {
        const keys = Object.keys(root.errors)
        if (keys.length === 0)
            return
        const target = keys[0]
        for (let i = 0; i < form.children.length; ++i) {
            const child = form.children[i]
            if (child && child.modelData && child.modelData.key === target) {
                const limit = Math.max(0, scroller.contentHeight - scroller.height)
                scroller.contentY = Math.max(0, Math.min(child.y, limit))
                return
            }
        }
    }

    Keys.onEscapePressed: (event) => {
        root.closed()
        event.accepted = true
    }

    // R11: while the form is open it owns the keyboard. Tab and Shift+Tab wrap
    // inside the panel instead of walking the window's tab chain to the toolbar
    // and cards behind the dim; Enter submits the form.
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
            root.handleTab(event)
            return
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.save()
            event.accepted = true
        }
    }

    // Every focusable control in the panel, in declaration order. Walking the
    // visual children keeps the chain correct for a form whose fields are
    // generated from a schema, and a Loader's item is one of its children.
    function collectTabChain(item, chain) {
        const children = item.children
        for (let index = 0; index < children.length; ++index) {
            const child = children[index]
            if (!child)
                continue
            if (child.visible && child.enabled && child.activeFocusOnTab)
                chain.push(child)
            root.collectTabChain(child, chain)
        }
        return chain
    }

    // Wraps Tab/Shift+Tab inside the form. Returns true when it consumed the key,
    // so every editor's Keys handler can delegate here and never let Qt run its
    // own focus chain out of the panel.
    function handleTab(event) {
        if (event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backtab)
            return false
        const chain = root.collectTabChain(panel, [])
        if (chain.length === 0)
            return true
        const back = event.key === Qt.Key_Backtab
                      || (event.modifiers & Qt.ShiftModifier) !== 0
        let index = chain.indexOf(root.Window.activeFocusItem)
        if (index < 0)
            index = back ? 0 : chain.length - 1
        const next = (index + (back ? -1 : 1) + chain.length) % chain.length
        chain[next].forceActiveFocus()
        event.accepted = true
        return true
    }

    // Arrow keys scroll a tall form instead of reaching the board underneath.
    Keys.onUpPressed: (event) => {
        if (scroller.contentY > 0)
            scroller.contentY = Math.max(0, scroller.contentY - 40)
        event.accepted = true
    }
    Keys.onDownPressed: (event) => {
        const limit = scroller.contentHeight - scroller.height
        if (limit > 0)
            scroller.contentY = Math.min(limit, scroller.contentY + 40)
        event.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: 0.55
    }

    // Absorb clicks on the dimmed board: an open form stays modal, and only its
    // own controls change anything.
    MouseArea {
        anchors.fill: parent
        onClicked: {}
    }

    Rectangle {
        id: panel

        anchors.centerIn: parent
        width: Math.min(460, root.width - 56)
        height: Math.min(body.implicitHeight + 44, root.height - 64)
        radius: theme.radius
        color: theme.cardAlt
        border.width: 1
        border.color: theme.line

        Accessible.role: Accessible.Dialog
        Accessible.name: qsTr("Settings")

        Column {
            id: body

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 22
            width: panel.width - 44
            spacing: 14

            Text {
                width: parent.width
                text: qsTr("Settings")
                color: theme.text
                font.pixelSize: 17
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignLeft
                Accessible.name: text
            }

            Text {
                width: parent.width
                text: qsTr("Saved in config.json as plain text.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            Flickable {
                id: scroller

                width: parent.width
                height: Math.min(form.implicitHeight, Math.max(120, root.height * 0.5))
                contentHeight: form.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: scroller.contentHeight > scroller.height ? ScrollBar.AsNeeded
                                                                     : ScrollBar.AlwaysOff
                    width: 6
                }

                Column {
                    id: form

                    width: scroller.width
                    spacing: 16

                    Repeater {
                        model: root.fields

                        delegate: Column {
                            id: fieldColumn

                            required property var modelData
                            required property int index

                            readonly property bool isChoice:
                                modelData.type === "boolean" || modelData.type === "enum"

                            width: form.width
                            spacing: 6

                            Text {
                                width: parent.width
                                text: (fieldColumn.modelData.title || fieldColumn.modelData.key)
                                      + (fieldColumn.modelData.required ? " *" : "")
                                color: theme.text
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignLeft
                            }

                            Loader {
                                id: editorLoader

                                width: parent.width
                                height: fieldColumn.isChoice ? 34 : 44
                                sourceComponent: {
                                    switch (fieldColumn.modelData.type) {
                                    case "boolean": return booleanEditorComponent
                                    case "enum": return enumEditorComponent
                                    case "color": return colorEditorComponent
                                    case "app": return appEditorComponent
                                    default: return textEditorComponent
                                    }
                                }

                                onLoaded: item.load(fieldColumn.modelData,
                                                    root.seed[fieldColumn.modelData.key])
                            }

                            Text {
                                width: parent.width
                                visible: fieldColumn.modelData.description !== undefined
                                text: fieldColumn.modelData.description || ""
                                color: theme.muted
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                horizontalAlignment: Text.AlignLeft
                            }

                            Text {
                                id: fieldError

                                readonly property string problem:
                                    root.errors[fieldColumn.modelData.key] || ""

                                width: parent.width
                                visible: problem.length > 0
                                text: problem
                                color: theme.danger
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                horizontalAlignment: Text.AlignLeft
                            }
                        }
                    }
                }
            }

            Text {
                width: parent.width
                visible: root.saveFailed
                text: qsTr("Could not save these settings.")
                color: theme.danger
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            Item {
                width: parent.width
                height: buttonRow.height

                Row {
                    id: buttonRow

                    anchors.centerIn: parent
                    spacing: 12

                    PanelButton {
                        label: qsTr("Cancel")
                        onTapped: root.closed()
                    }

                    PanelButton {
                        label: qsTr("Save")
                        primary: true
                        onTapped: root.save()
                    }
                }
            }
        }
    }

    // What the editor Loader instantiates. An inline `component` type is not a
    // value the Loader accepts, so each editor gets a Component wrapper.
    Component {
        id: textEditorComponent
        TextEditor {}
    }

    Component {
        id: colorEditorComponent
        ColorEditor {}
    }

    Component {
        id: booleanEditorComponent
        BooleanEditor {}
    }

    Component {
        id: enumEditorComponent
        EnumEditor {}
    }

    Component {
        id: appEditorComponent
        AppEditor {}
    }

    // One editor per schema type. Each fills itself from the seed value and
    // writes every edit into the working copy; validation stays in C++.
    component TextEditor: TextField {
        id: editor

        objectName: "settingsField"
        property var field

        function load(fieldData, initial) {
            field = fieldData
            text = (initial === undefined || initial === null) ? "" : String(initial)
        }

        function commit() {
            if (!field)
                return
            const raw = text.trim()
            if (field.type === "string" || field.type === "color") {
                root.setValue(field.key, raw)
            } else if (raw.length === 0) {
                root.setValue(field.key, undefined)
            } else {
                const number = Number(raw)
                root.setValue(field.key, Number.isNaN(number) ? raw : number)
            }
        }

        activeFocusOnTab: true
        placeholderText: field !== undefined && field.default !== undefined
                         ? String(field.default) : ""
        color: theme.text
        placeholderTextColor: theme.muted
        font.pixelSize: 14
        leftPadding: 12
        rightPadding: 12
        background: Rectangle {
            radius: 10
            color: theme.card
            border.width: 1
            border.color: editor.activeFocus ? theme.accent : theme.line
        }
        Accessible.role: Accessible.EditableText
        Accessible.name: editor.field !== undefined ? editor.field.title : ""
        // Tab wraps inside the form and Enter submits it, even while a field has
        // the keyboard (R11).
        Keys.onPressed: (event) => root.handleTab(event)
        onAccepted: root.save()
        onTextChanged: commit()
    }

    component ColorEditor: Row {
        id: editor

        property var field

        function load(fieldData, initial) {
            field = fieldData
            hexInput.text = (initial === undefined || initial === null) ? "" : String(initial)
        }

        spacing: 10

        TextField {
            id: hexInput

            objectName: "settingsColorField"
            width: editor.width - 52
            color: theme.text
            placeholderText: "#rrggbb"
            placeholderTextColor: theme.muted
            font.pixelSize: 14
            leftPadding: 12
            rightPadding: 12
            background: Rectangle {
                radius: 10
                color: theme.card
                border.width: 1
                border.color: hexInput.activeFocus ? theme.accent : theme.line
            }
            Accessible.role: Accessible.EditableText
            Accessible.name: editor.field !== undefined ? editor.field.title : ""
            Keys.onPressed: (event) => root.handleTab(event)
            onAccepted: root.save()
            onTextChanged: {
                if (!editor.field)
                    return
                const raw = text.trim()
                root.setValue(editor.field.key, raw.length === 0 ? undefined : raw)
            }
        }

        // A hex field plus a preview swatch: no colour-dialog dependency.
        Rectangle {
            readonly property string candidate: hexInput.text.trim()

            width: 42
            height: 42
            radius: 10
            border.width: 1
            border.color: theme.line
            color: /^#[0-9a-fA-F]{6}$/.test(candidate) ? candidate : theme.card
        }
    }

    component BooleanEditor: Item {
        id: editor

        objectName: "settingsBoolean"
        property var field
        property bool checked: false

        function load(fieldData, initial) {
            field = fieldData
            checked = initial === true
        }

        function toggle() {
            if (!field)
                return
            checked = !checked
            root.setValue(field.key, checked)
        }

        activeFocusOnTab: true
        Accessible.role: Accessible.CheckBox
        Accessible.name: field !== undefined ? field.title : ""
        Accessible.checkable: true
        Accessible.checked: checked
        Accessible.onPressAction: {
            editor.toggle()
        }

        Rectangle {
            id: track

            width: 46
            height: 26
            radius: 13
            anchors.verticalCenter: parent.verticalCenter
            color: editor.checked ? theme.accent : theme.card
            border.width: 1
            border.color: editor.activeFocus ? theme.accent
                                             : (editor.checked ? theme.accent : theme.line)

            Rectangle {
                width: 20
                height: 20
                radius: 10
                y: 3
                x: editor.checked ? track.width - width - 3 : 3
                color: editor.checked ? theme.bg : theme.muted
                Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            }
        }

        Text {
            anchors.left: track.right
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: editor.checked ? qsTr("On") : qsTr("Off")
            color: theme.muted
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: editor.toggle()
        }

        Keys.onPressed: (event) => {
            if (root.handleTab(event))
                return
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space) {
                editor.toggle()
                event.accepted = true
            }
        }
    }

    component EnumEditor: Row {
        id: editor

        property var field
        property string current: ""

        function load(fieldData, initial) {
            field = fieldData
            current = (initial === undefined || initial === null) ? "" : String(initial)
        }

        function choose(value) {
            if (!field)
                return
            current = value
            root.setValue(field.key, value)
        }

        spacing: 8

        Repeater {
            model: editor.field !== undefined ? editor.field.values : []

            delegate: Rectangle {
                id: choice

                objectName: "settingsChoice"
                required property string modelData
                required property int index

                readonly property bool selected: editor.current === modelData

                width: choiceLabel.implicitWidth + 26
                height: 34
                radius: 17
                color: selected ? theme.accent : theme.card
                border.width: 1
                border.color: selected ? theme.accent
                                       : (choice.activeFocus ? theme.accent : theme.line)

                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: choice.modelData
                Accessible.checkable: true
                Accessible.checked: choice.selected
                Accessible.onPressAction: {
                    editor.choose(choice.modelData)
                }

                Text {
                    id: choiceLabel
                    anchors.centerIn: parent
                    text: choice.modelData
                    color: choice.selected ? theme.bg : theme.text
                    font.pixelSize: 13
                }

                TapHandler {
                    onTapped: editor.choose(choice.modelData)
                }

                Keys.onPressed: (event) => {
                    if (root.handleTab(event))
                        return
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                        || event.key === Qt.Key_Space) {
                        editor.choose(choice.modelData)
                        event.accepted = true
                    }
                }
            }
        }
    }

    // A searchable .desktop picker. The list is built when the form opens, so an
    // app installed after startup is still offered. An id that no longer
    // resolves stays visible as "(not installed)" instead of silently becoming
    // None. Typing filters by name or id; Up/Down and Enter work without a mouse.
    component AppEditor: FocusScope {
        id: editor

        objectName: "settingsAppField"
        property var field
        property string currentId: ""
        property var entries: []
        property int highlighted: 0
        readonly property int count: editor.entries.length
        readonly property string displayText: editor.nameForId(editor.currentId)

        function load(fieldData, initial) {
            field = fieldData
            editor.currentId = (initial === undefined || initial === null)
                                ? "" : String(initial)
            editor.entries = editor.buildEntries()
            editor.highlighted = Math.max(0, editor.indexOfId(editor.currentId))
        }

        function buildEntries() {
            const result = [{ id: "", name: qsTr("None") }]
            for (let i = 0; i < shortcutModel.count; ++i) {
                const id = shortcutModel.idAt(i)
                if (id.length > 0)
                    result.push({ id: id, name: shortcutModel.nameAt(i) })
            }
            if (editor.currentId.length > 0
                && !result.some(entry => entry.id === editor.currentId)) {
                result.push({ id: editor.currentId,
                              name: qsTr("%1 (not installed)").arg(editor.currentId) })
            }
            return result
        }

        function nameForId(id) {
            for (let i = 0; i < editor.entries.length; ++i) {
                if (editor.entries[i].id === id)
                    return editor.entries[i].name
            }
            return qsTr("None")
        }

        function indexOfId(id) {
            for (let i = 0; i < editor.entries.length; ++i) {
                if (editor.entries[i].id === id)
                    return i
            }
            return 0
        }

        function filteredEntries() {
            const query = search.text.trim().toLocaleLowerCase()
            if (query.length === 0)
                return editor.entries
            return editor.entries.filter(entry =>
                entry.name.toLocaleLowerCase().includes(query)
                || entry.id.toLocaleLowerCase().includes(query))
        }

        function open() {
            if (!editor.field)
                return
            search.text = ""
            list.model = editor.filteredEntries()
            editor.highlighted = 0
            popup.open()
            search.forceActiveFocus()
        }

        function close() {
            popup.close()
            editor.forceActiveFocus()
        }

        function select(id) {
            if (!editor.field)
                return
            editor.currentId = id
            root.setValue(editor.field.key, id)
            editor.close()
        }

        function move(delta) {
            const model = list.model
            if (!model || model.length === 0)
                return
            editor.highlighted =
                (editor.highlighted + delta + model.length) % model.length
            list.positionViewAtIndex(editor.highlighted, ListView.Contain)
        }

        width: parent ? parent.width : 0
        height: 44

        activeFocusOnTab: true
        Accessible.role: Accessible.ComboBox
        Accessible.name: editor.field !== undefined ? editor.field.title : ""
        Accessible.onPressAction: editor.open()

        Keys.onPressed: (event) => {
            if (root.handleTab(event))
                return
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space || event.key === Qt.Key_Down) {
                editor.open()
                event.accepted = true
                return
            }
            if (event.text.length > 0 && event.text.charCodeAt(0) >= 32
                && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
                editor.open()
                search.text = event.text
                search.cursorPosition = search.text.length
                event.accepted = true
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 10
            color: theme.card
            border.width: 1
            border.color: editor.activeFocus || popup.visible ? theme.accent : theme.line

            Text {
                anchors.left: parent.left
                anchors.right: chevron.left
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: editor.displayText
                color: theme.text
                font.pixelSize: 14
                elide: Text.ElideRight
            }

            Text {
                id: chevron
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: "\u25be"
                color: theme.muted
                font.pixelSize: 13
            }
        }

        TapHandler {
            onTapped: editor.open()
        }

        Popup {
            id: popup

            parent: editor
            x: 0
            y: editor.height + 4
            width: editor.width
            padding: 6
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
            implicitHeight: Math.min(contentColumn.implicitHeight + 12, 320)

            onOpened: search.forceActiveFocus()

            contentItem: Column {
                id: contentColumn
                spacing: 6
                width: popup.availableWidth

                TextField {
                    id: search
                    objectName: "settingsAppSearch"
                    width: parent.width
                    height: 40
                    color: theme.text
                    placeholderText: qsTr("Search applications")
                    placeholderTextColor: theme.muted
                    font.pixelSize: 14
                    leftPadding: 10
                    rightPadding: 10
                    activeFocusOnTab: false
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Search applications")
                    background: Rectangle {
                        radius: 8
                        color: theme.card
                        border.width: 1
                        border.color: search.activeFocus ? theme.accent : theme.line
                    }
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_Escape) {
                            editor.close()
                            event.accepted = true
                            return
                        }
                        if (event.key === Qt.Key_Down) {
                            editor.move(1)
                            event.accepted = true
                            return
                        }
                        if (event.key === Qt.Key_Up) {
                            editor.move(-1)
                            event.accepted = true
                            return
                        }
                        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            const model = list.model
                            if (model && model.length > 0)
                                editor.select(model[editor.highlighted].id)
                            event.accepted = true
                            return
                        }
                        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                            popup.close()
                            editor.forceActiveFocus()
                            root.handleTab(event)
                        }
                    }
                    onTextChanged: {
                        list.model = editor.filteredEntries()
                        editor.highlighted = 0
                    }
                }

                ListView {
                    id: list
                    objectName: "settingsAppList"
                    width: parent.width
                    height: Math.min(contentHeight, 220)
                    clip: true
                    model: []
                    boundsBehavior: Flickable.StopAtBounds
                    currentIndex: editor.highlighted
                    ScrollIndicator.vertical: ScrollIndicator {}

                    delegate: Rectangle {
                        id: appChoice
                        required property var modelData
                        required property int index

                        width: list.width
                        height: 38
                        radius: 8
                        color: index === editor.highlighted ? theme.accent : "transparent"

                        activeFocusOnTab: false
                        Accessible.role: Accessible.ListItem
                        Accessible.name: appChoice.modelData.name
                        Accessible.onPressAction: editor.select(appChoice.modelData.id)

                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            text: appChoice.modelData.name
                            color: index === editor.highlighted ? theme.bg : theme.text
                            font.pixelSize: 13
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }

                        TapHandler {
                            onTapped: editor.select(appChoice.modelData.id)
                        }
                    }
                }

                Text {
                    visible: list.count === 0
                    width: parent.width
                    text: qsTr("No applications found.")
                    color: theme.muted
                    font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                }
            }

            background: Rectangle {
                radius: 10
                color: theme.cardAlt
                border.width: 1
                border.color: theme.line
            }
        }
    }

    component PanelButton: Rectangle {
        id: button

        property string label
        property bool primary: false

        signal tapped

        width: buttonLabel.implicitWidth + 32
        height: 36
        radius: 18
        color: !button.enabled ? theme.card
                               : (button.primary ? theme.accent : theme.cardAlt)
        border.width: 1
        border.color: (button.activeFocus || (button.primary && button.enabled))
                      ? theme.accent : theme.line
        opacity: button.enabled ? 1 : 0.5

        activeFocusOnTab: button.enabled
        Accessible.role: Accessible.Button
        Accessible.name: button.label
        Accessible.onPressAction: {
            if (button.enabled)
                button.tapped()
        }

        Text {
            id: buttonLabel
            anchors.centerIn: parent
            text: button.label
            color: button.primary && button.enabled ? theme.bg : theme.text
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: {
                if (button.enabled)
                    button.tapped()
            }
        }

        Keys.onPressed: (event) => {
            if (root.handleTab(event))
                return
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space) {
                if (button.enabled)
                    button.tapped()
                event.accepted = true
            }
        }
    }
}
