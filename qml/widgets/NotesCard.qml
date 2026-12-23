import QtQuick
import QtQuick.Controls

// One Markdown note per card (R6). The file is the source of truth: the preview is
// rendered from notesLibrary.read(id), and a missing file shows the empty state
// rather than a blank card. An unreadable file keeps the previous preview and
// shows its error (R7).
//
// `markdown`, `notesLibrary`, `locale` and `theme` are context properties; QML
// holds no parser and no file access.
Item {
    id: root

    objectName: "notesCard"
    property var cardSettings: ({})
    property string widgetId: ""
    // The board opens the modal editor; the card only asks.
    signal editRequested()

    readonly property string heading: {
        const title = root.cardSettings.title
        return (typeof title === "string" && title.trim().length > 0) ? title : qsTr("Notes")
    }
    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10
    // The current per-card error, updated by reload() and by the library itself.
    // It is a property, not a call into the service, so the error text is a real
    // binding dependency and appears as soon as the read fails.
    property string errorText: ""
    readonly property string problem: errorText
    // Last successfully rendered document. A failed reload keeps it on screen.
    property string previewHtml: ""

    Accessible.role: Accessible.Grouping
    Accessible.name: root.heading
    // The explicit Text.AlignLeft on the prose below is the inline start: Qt flips
    // an explicit alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    function reload() {
        if (root.widgetId.length === 0) {
            root.previewHtml = ""
            root.errorText = ""
            return
        }
        // Keep whatever is on screen until a read succeeds: a failed reload shows
        // the error row above the previous preview, never a blank frame (R7).
        const previous = root.previewHtml
        const text = notesLibrary.read(root.widgetId)
        const failure = notesLibrary.lastErrorFor(root.widgetId)
        if (failure.length > 0) {
            root.errorText = failure
            root.previewHtml = previous
            return
        }
        root.errorText = ""
        root.previewHtml = markdown.toHtml(text)
    }

    Component.onCompleted: root.reload()
    onWidgetIdChanged: root.reload()

    Connections {
        target: notesLibrary
        function onChanged() {
            root.reload()
        }
        function onNotesChanged(id) {
            if (id === root.widgetId)
                root.reload()
        }
        function onError(id, message) {
            if (id === root.widgetId)
                root.errorText = message
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.4)

        Item {
            id: header
            width: parent.width
            height: Math.max(titleText.implicitHeight, editButton.height)

            Text {
                id: titleText
                objectName: "notesTitle"
                anchors.left: parent.left
                anchors.right: editButton.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: root.heading
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            CardButton {
                id: editButton
                objectName: "notesEditButton"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                label: qsTr("Edit")
                accessibleName: qsTr("Edit note")
                // While the error row is showing, Edit would open an editor on
                // bytes the app could not read. Retry is the only honest action,
                // so the button goes quiet instead of suggesting a normal edit
                // (R7, DESIGN "Notes card").
                available: root.problem.length === 0
                onTapped: root.editRequested()
            }
        }

        // Error state: message plus Retry, with the last good preview still below.
        Item {
            id: errorRow
            width: parent.width
            height: visible ? Math.max(problemText.implicitHeight, retryButton.height) : 0
            visible: root.problem.length > 0

            Text {
                id: problemText
                anchors.left: parent.left
                anchors.right: retryButton.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: root.problem
                color: theme.danger
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            CardButton {
                id: retryButton
                objectName: "notesRetryButton"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                label: qsTr("Retry")
                accessibleName: qsTr("Retry loading the note")
                onTapped: root.reload()
            }
        }

        Item {
            id: body
            width: parent.width
            height: Math.max(0, root.height - root.pad * 2 - header.height
                             - errorRow.height - parent.spacing
                             - (errorRow.visible ? parent.spacing : 0))

            // Empty state: one sentence and Write.
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(root.pad * 0.5)
                visible: root.problem.length === 0 && root.previewHtml.length === 0

                Text {
                    width: parent.width
                    text: qsTr("This note is empty.")
                    color: theme.muted
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignLeft
                }

                CardButton {
                    objectName: "notesWriteButton"
                    label: qsTr("Write")
                    accessibleName: qsTr("Write the note")
                    primary: true
                    onTapped: root.editRequested()
                }
            }

            // Preview. Clicking or Enter opens the editor; the rows are otherwise
            // read-only.
            Item {
                id: previewArea
                objectName: "notesPreviewArea"

                anchors.fill: parent
                visible: root.previewHtml.length > 0
                activeFocusOnTab: true

                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Open the note editor")
                Accessible.onPressAction: root.editRequested()

                ScrollView {
                    id: scroller
                    anchors.fill: parent
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                    Text {
                        objectName: "notesPreview"
                        width: scroller.availableWidth
                        text: root.previewHtml
                        textFormat: Text.RichText
                        color: theme.text
                        // The renderer leaves links uncoloured so this is the one
                        // link colour: accent on card, 8.62:1 (R6, DESIGN).
                        linkColor: theme.accent
                        font.pixelSize: 14
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignLeft
                        onLinkActivated: (link) => Qt.openUrlExternally(link)
                    }
                }

                TapHandler {
                    onTapped: root.editRequested()
                }

                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        root.editRequested()
                        event.accepted = true
                    }
                }
            }
        }
    }

    // The card's only button shape. Every use states its accessible name.
    component CardButton: Rectangle {
        id: button

        property string label
        property string accessibleName
        property bool primary: false
        // An unavailable button is not a hidden one: the error row beside it says
        // why. It just stops looking and behaving like the normal action.
        property bool available: true
        signal tapped

        width: buttonLabel.implicitWidth + 28
        height: 32
        radius: 16
        color: !button.available ? theme.card
                                 : (button.primary ? theme.accent : theme.cardAlt)
        border.width: 1
        border.color: !button.available ? theme.line
                                        : (button.primary ? theme.accent
                                                          : (button.activeFocus ? theme.accent
                                                                                : theme.line))

        activeFocusOnTab: button.available
        Accessible.role: Accessible.Button
        Accessible.name: button.accessibleName
        Accessible.onPressAction: {
            if (button.available)
                button.tapped()
        }

        Text {
            id: buttonLabel
            anchors.centerIn: parent
            text: button.label
            color: !button.available ? theme.muted
                                     : (button.primary ? theme.bg : theme.text)
            font.pixelSize: 13
        }

        TapHandler {
            onTapped: {
                if (button.available)
                    button.tapped()
            }
        }

        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Space) {
                if (button.available)
                    button.tapped()
                event.accepted = true
            }
        }
    }
}
