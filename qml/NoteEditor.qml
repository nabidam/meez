import QtQuick
import QtQuick.Controls

// Modal raw-Markdown editor. Created only while it is open, so every open starts
// from the file on disk and Cancel cannot leave half-typed state behind (DESIGN,
// Note editor). The board ignores F2, Delete and drags while this owns the window.
FocusScope {
    id: root

    objectName: "noteEditor"
    property string widgetId: ""
    property string cardTitle: ""
    // The text the editor opened with; `draft` is the working copy.
    property string original: ""
    property bool saveFailed: false
    property string saveError: ""
    // A read failure is not a save failure, but it is shown in the same place:
    // opening the editor on a file that could not be read must not present a
    // blank, editable draft that looks like the note's content (R7).
    property string readError: ""
    // R7: an open editor owns the file until Save or Cancel. A change made
    // elsewhere is announced, never applied over the draft: the user's text is
    // theirs. Saving then replaces the file, which is what the notice says.
    property bool externalChange: false
    // The file is gone (deleted while the editor was open, or never created).
    // A clean draft is not "dirty", but Save must still be able to recreate the
    // note (PLAN section 4, Note editor).
    property bool fileMissing: false

    readonly property bool dirty: draft !== original
    readonly property string problem: saveFailed
                                      ? qsTr("Could not save this note. %1").arg(root.saveError)
                                      : root.readError

    signal closed()

    focus: true
    // Explicit Text.AlignLeft on the prose below is the inline start: Qt flips an
    // explicit alignment inside a mirrored item, so it reads from the right in fa.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    property alias draft: area.text

    function load() {
        if (root.widgetId.length === 0)
            return
        // A read that failed returns empty, exactly like an empty note. Consult
        // the library's per-card error before adopting that empty string: a
        // failed read must never look like an empty file the user can type over
        // (R7).
        root.original = notesLibrary.read(root.widgetId)
        root.readError = notesLibrary.lastErrorFor(root.widgetId)
        root.draft = root.readError.length > 0 ? "" : root.original
        root.saveFailed = false
        root.externalChange = false
        root.fileMissing = !notesLibrary.exists(root.widgetId)
    }

    onWidgetIdChanged: root.load()

    Component.onCompleted: {
        root.load()
        root.forceActiveFocus()
        area.forceActiveFocus()
    }

    // The library emits this only for a change it did not make, and never for
    // this editor's own save (the library's write() stays silent here).
    Connections {
        target: notesLibrary
        function onNotesChanged(id) {
            if (id !== root.widgetId)
                return
            root.externalChange = true
            // A deletion is announced like any other external change, and it is
            // also the one case where a clean draft still has work to do: saving
            // puts the file back (PLAN section 4, Note editor).
            if (!notesLibrary.exists(root.widgetId))
                root.fileMissing = true
        }
    }

    function save() {
        // Save stays disabled, and this guard keeps Ctrl+Enter honest, while the
        // file that could not be read is still on disk: writing would replace
        // bytes the user never saw (R7).
        if (root.readError.length > 0)
            return
        if (notesLibrary.write(root.widgetId, root.draft)) {
            root.original = root.draft
            root.saveFailed = false
            root.saveError = ""
            root.readError = ""
            root.externalChange = false
            root.fileMissing = false
            root.closed()
        } else {
            // Stay open with the error: a failed save never loses the text.
            root.saveError = notesLibrary.lastErrorFor(root.widgetId)
            root.saveFailed = true
        }
    }

    function cancel() {
        root.closed()
    }

    // Tab stays inside the modal (DESIGN, Note editor). TextArea would otherwise
    // insert a tab, and Qt would let focus walk out to the board behind the dim.
    // Save is skipped while it is disabled, matching its tab stop.
    function handleTab(event) {
        if (event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backtab)
            return
        const chain = []
        if (area.enabled)
            chain.push(area)
        if (cancelButton.enabled)
            chain.push(cancelButton)
        if (saveButton.enabled)
            chain.push(saveButton)
        if (chain.length === 0)
            return
        const back = event.key === Qt.Key_Backtab
                      || (event.modifiers & Qt.ShiftModifier) !== 0
        let index = chain.indexOf(root.Window.activeFocusItem)
        if (index < 0)
            index = back ? 0 : chain.length
        const next = (index + (back ? -1 : 1) + chain.length) % chain.length
        chain[next].forceActiveFocus()
        event.accepted = true
    }

    // A Shortcut, not Keys.onPressed: the TextArea owns the key events while it
    // has focus. These exist only while the editor does, so the board underneath
    // never sees them.
    Shortcut {
        sequence: "Escape"
        onActivated: root.cancel()
    }

    Shortcut {
        sequence: "Ctrl+Return"
        onActivated: root.save()
    }

    Shortcut {
        sequence: "Ctrl+Enter"
        onActivated: root.save()
    }

    Rectangle {
        anchors.fill: parent
        // The same scrim the board uses for its own dim (Board.qml): a DESIGN
        // token, not raw black, so the palette stays the only colour source.
        color: theme.bg
        opacity: 0.45
    }

    // Absorb clicks on the dimmed board: the editor is modal.
    MouseArea {
        anchors.fill: parent
        onClicked: {}
    }

    Rectangle {
        id: panel

        anchors.centerIn: parent
        width: Math.min(560, root.width - 56)
        height: Math.min(body.implicitHeight + 44, root.height - 64)
        radius: theme.radius
        color: theme.cardAlt
        border.width: 1
        border.color: theme.line

        Column {
            id: body

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 22
            width: panel.width - 44
            spacing: 12

            Item {
                width: parent.width
                height: Math.max(titleText.implicitHeight, dirtyLabel.implicitHeight)

                Text {
                    id: titleText
                    anchors.left: parent.left
                    anchors.right: dirtyLabel.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.cardTitle.length > 0 ? root.cardTitle : qsTr("Note")
                    color: theme.text
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }

                Text {
                    id: dirtyLabel
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.dirty
                    text: qsTr("Unsaved changes")
                    color: theme.muted
                    font.pixelSize: 12
                }
            }

            Text {
                width: parent.width
                text: qsTr("Markdown, saved as plain UTF-8.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            // External-change notice: muted and non-interactive, so it adds no
            // button and no tab stop. The draft above it is untouched.
            Text {
                objectName: "noteEditorExternalChange"
                width: parent.width
                visible: root.externalChange
                text: qsTr("This file changed on disk. Saving replaces it.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            ScrollView {
                id: scroller

                width: parent.width
                height: Math.min(Math.max(140, root.height * 0.45),
                                 Math.max(140, root.height - 220))
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AsNeeded

                Accessible.role: Accessible.EditableText
                Accessible.name: qsTr("Note Markdown")

                TextArea {
                    id: area
                    objectName: "noteEditorText"
                    textFormat: TextEdit.PlainText
                    // A draft that opened on a read failure is a notice, not an
                    // editable copy: the text area refuses input so no one types
                    // over a file the app could not show (R7).
                    readOnly: root.readError.length > 0
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    color: theme.text
                    font.pixelSize: 14
                    padding: 12
                    background: Rectangle {
                        radius: 10
                        color: theme.card
                        border.width: 1
                        border.color: area.activeFocus ? theme.accent : theme.line
                    }

                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Note Markdown")

                    Keys.onPressed: (event) => root.handleTab(event)
                }
            }

            Text {
                id: errorText
                objectName: "noteEditorError"
                width: parent.width
                visible: root.problem.length > 0
                text: root.problem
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
                        id: cancelButton
                        objectName: "noteEditorCancel"
                        label: qsTr("Cancel")
                        onTapped: root.cancel()
                    }

                    PanelButton {
                        id: saveButton
                        objectName: "noteEditorSave"
                        label: qsTr("Save")
                        primary: true
                        // A clean draft still saves when the file disappeared:
                        // Save recreates it (PLAN section 4, Note editor). An
                        // unreadable file is the one case that stays closed.
                        enabled: (root.dirty || root.fileMissing)
                                 && root.readError.length === 0
                        onTapped: root.save()
                    }
                }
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
                               : (button.primary ? theme.accent : theme.card)
        border.width: 1
        border.color: button.activeFocus || (button.primary && button.enabled)
                      ? theme.accent : theme.line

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
            // Disabled is a muted label on a line-bordered field, never a faded
            // one: muted is never rendered at reduced opacity (DESIGN, Tokens).
            color: !button.enabled ? theme.muted
                                   : (button.primary ? theme.bg : theme.text)
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: {
                if (button.enabled)
                    button.tapped()
            }
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                root.handleTab(event)
                return
            }
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space) {
                if (button.enabled)
                    button.tapped()
                event.accepted = true
            }
        }
    }
}
