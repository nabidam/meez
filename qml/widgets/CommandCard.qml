import QtQuick
import QtQuick.Controls

// One configured command per card (R5, R6). Every value comes from
// CommandService: the card holds no timer, no process and no split command, so
// the six execution limits live in one place. stdout is plain text — never
// markup and never digit-converted — and the footer carries the run's state, with
// the timeout, exit-code, format and truncation lines in danger (DESIGN
// "Command").
Item {
    id: root

    objectName: "commandCard"
    property var cardSettings: ({})
    // Bound by Board.qml; the service keys its entry by this id.
    property string widgetId: ""

    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    // The service emits statesChanged after every run's lifecycle step. No timer
    // lives in the card, and it never decides freshness or exit status.
    property var state: ({})

    function refreshState() {
        state = root.widgetId.length > 0 ? command.stateFor(root.widgetId) : ({})
    }

    Component.onCompleted: refreshState()
    onWidgetIdChanged: refreshState()
    onCardSettingsChanged: refreshState()

    Connections {
        target: command
        function onStatesChanged() { root.refreshState() }
        // A refused command emits error without changing the stored run, so the
        // card re-reads the state to show the sentence validateCommand produced.
        function onError(cardId, message) {
            if (cardId === root.widgetId && message.length > 0)
                root.refreshState()
        }
    }

    // The service owns the interval, so a removed card tells it the entry is gone;
    // otherwise a deleted Command card would keep running its command.
    Component.onDestruction: {
        if (root.widgetId.length > 0)
            command.configure(root.widgetId, "", 300, "text")
    }

    readonly property string status: root.state.status !== undefined
                                     ? String(root.state.status) : "empty"
    readonly property string output: root.state.output !== undefined
                                     ? String(root.state.output) : ""
    readonly property string problem: root.state.message !== undefined
                                      ? String(root.state.message) : ""
    readonly property bool truncated: root.state.truncated === true
    readonly property string lastRunIso: root.state.lastRunIso !== undefined
                                         ? String(root.state.lastRunIso) : ""
    // The three failure states share one danger line: the service's sentence
    // names the exit code, the timeout or the format problem (R6).
    readonly property bool failed: root.status === "error" || root.status === "timeout"
                                   || root.status === "formatError"
    readonly property string lastRunText: root.lastRunIso.length > 0
        ? qsTr("Last run %1").arg(locale.timeLabel(root.lastRunIso)) : ""

    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr("Command")
    // The explicit Text.AlignLeft below is the inline start: Qt flips an explicit
    // alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Column {
        id: content

        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.35)

        Item {
            id: header

            width: parent.width
            height: Math.max(titleText.implicitHeight, refreshButton.height)

            Text {
                id: titleText

                objectName: "commandTitle"
                anchors.left: parent.left
                anchors.right: refreshButton.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Command")
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            CommandButton {
                id: refreshButton

                objectName: "commandRefreshButton"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                label: "\u21BB"
                accessibleName: qsTr("Run the command now")
                onTapped: {
                    if (root.widgetId.length > 0)
                        command.refresh(root.widgetId)
                }
            }
        }

        Item {
            id: body

            width: parent.width
            height: Math.max(0, content.height - header.height - footer.height
                             - content.spacing * 2)

            // No command: one sentence pointing at settings. A refusal replaces
            // that sentence, because the field holds a value the service refused.
            Text {
                objectName: "commandNeedsCommand"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: root.status === "empty" && root.problem.length === 0
                text: qsTr("Set a command in settings.")
                color: theme.muted
                font.pixelSize: 14
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            // R5: an oversize or malformed command is refused, and the reason is
            // visible here instead of leaving an empty card with no explanation.
            Text {
                objectName: "commandRefusal"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: root.status === "empty" && root.problem.length > 0
                text: root.problem
                color: theme.danger
                font.pixelSize: 13
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            // The previous output stays visible while a new run is in flight; the
            // run itself is a footer line, not a spinner over the text.
            Flickable {
                id: outputArea

                objectName: "commandOutputArea"
                anchors.fill: parent
                visible: root.status !== "empty"
                clip: true
                contentWidth: width
                contentHeight: Math.max(height, outputText.implicitHeight)
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick

                // Read-only: hover is the only way into the scroll focus, so the
                // board's edit-mode arrows keep the keyboard (same pattern as the
                // agenda list).
                activeFocusOnTab: false

                Accessible.role: Accessible.Pane
                Accessible.name: qsTr("Command output")

                Keys.onUpPressed: (event) => {
                    outputArea.contentY = Math.max(0, outputArea.contentY - outputArea.height * 0.25)
                    event.accepted = true
                }
                Keys.onDownPressed: (event) => {
                    const limit = Math.max(0, outputArea.contentHeight - outputArea.height)
                    outputArea.contentY = Math.min(limit, outputArea.contentY + outputArea.height * 0.25)
                    event.accepted = true
                }

                HoverHandler {
                    id: hover

                    onHoveredChanged: {
                        if (hovered)
                            outputArea.forceActiveFocus()
                        else
                            outputArea.focus = false
                    }
                }

                ScrollBar.vertical: ScrollBar {
                    policy: outputArea.contentHeight > outputArea.height ? ScrollBar.AsNeeded
                                                                         : ScrollBar.AlwaysOff
                    width: 4
                }

                Text {
                    id: outputText

                    objectName: "commandOutput"
                    width: outputArea.width
                    text: root.output
                    // stdout is data: plain text, no markup, no digit conversion.
                    textFormat: Text.PlainText
                    color: theme.text
                    font.family: "monospace"
                    font.pixelSize: 13
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    horizontalAlignment: Text.AlignLeft
                }
            }
        }

        Column {
            id: footer

            width: parent.width
            spacing: 2

            Text {
                objectName: "commandLastRun"
                width: parent.width
                visible: root.lastRunText.length > 0
                text: root.lastRunText
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                objectName: "commandStatus"
                width: parent.width
                visible: root.status === "running" || root.status === "ok"
                text: root.status === "running" ? qsTr("Running…") : qsTr("Succeeded")
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            // Exit code, timeout and format errors: the sentence, never the colour
            // alone (DESIGN "Focus and access").
            Text {
                objectName: "commandProblem"
                width: parent.width
                visible: root.failed && root.problem.length > 0
                text: root.problem
                color: theme.danger
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            // Truncation is its own line, and it does not replace the output: the
            // retained 64 KiB keep their state.
            Text {
                objectName: "commandTruncated"
                width: parent.width
                visible: root.truncated
                text: qsTr("Output truncated at 64 KiB.")
                color: theme.danger
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
        }
    }

    // The card's only button shape. Every use supplies the name a screen reader
    // reads and the glyph the pointer shows.
    component CommandButton: Rectangle {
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
