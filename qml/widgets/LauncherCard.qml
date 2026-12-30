import QtQuick
import QtQuick.Controls

// One application or command behind a single tile. The app supplies the name,
// icon and window class; a non-empty command overrides what actually runs. A
// click launches through Platform, which places the window on the chosen
// workspace and focuses it only after it maps (ADR-010).
//
// The card never starts a process itself: launchTarget() owns validation, the
// terminal lookup, the working directory and every Hyprland dispatch.
Item {
    id: root

    objectName: "launcherCard"
    property var cardSettings: ({})
    // Bound by Board.qml; launch failures are routed back by this id.
    property string widgetId: ""

    property string problem: ""
    property bool confirming: false

    readonly property string appId: {
        const value = root.cardSettings.app
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property string command: {
        const value = root.cardSettings.command
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property string appName: root.appId.length > 0
                                        ? shortcutModel.nameForId(root.appId) : ""
    readonly property bool appMissing: root.appId.length > 0 && root.appName.length === 0
    readonly property string labelOverride: {
        const value = root.cardSettings.label
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property string commandName: {
        if (root.command.length === 0)
            return ""
        const first = root.command.split(/\s+/)[0]
        return first.split("/").pop()
    }
    readonly property string label: root.labelOverride.length > 0
                                    ? root.labelOverride
                                    : (root.appName.length > 0
                                       ? root.appName
                                       : (root.commandName.length > 0
                                          ? root.commandName
                                          : qsTr("Launcher")))
    readonly property string iconOverride: {
        const value = root.cardSettings.icon
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property string iconName: root.iconOverride.length > 0
                                       ? root.iconOverride
                                       : (root.appId.length > 0
                                          ? shortcutModel.iconForId(root.appId) : "")
    readonly property string iconSource: root.iconName.length > 0
        ? (root.iconName.startsWith("/")
           ? "file://" + root.iconName
           : "image://theme/" + encodeURIComponent(root.iconName))
        : ""
    readonly property string workspaceMode: {
        const value = root.cardSettings.workspaceMode
        return value === "current" || value === "named" ? value : "new"
    }
    readonly property string workspaceName: {
        const value = root.cardSettings.workspace
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property bool terminal: root.cardSettings.terminal === true
    readonly property string workingDirectory: {
        const value = root.cardSettings.workingDirectory
        return typeof value === "string" ? value.trim() : ""
    }
    readonly property bool askFirst: root.cardSettings.confirm === true
    readonly property bool runnable: root.command.length > 0
                                     || (root.appId.length > 0 && !root.appMissing)

    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.07) + 8

    // Contents mirror once, here (R5): the icon and label are centred, but the
    // confirmation row and its labels still follow the locale.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    activeFocusOnTab: root.runnable
    Accessible.role: Accessible.Button
    Accessible.name: root.label
    Accessible.onPressAction: root.activate()

    function activate() {
        if (!root.runnable)
            return
        root.problem = ""
        if (root.askFirst) {
            root.confirming = true
            confirmScope.forceActiveFocus()
            return
        }
        root.launch()
    }

    function launch() {
        root.confirming = false
        if (!root.runnable)
            return
        platform.launchTarget(root.appId, root.command, root.workspaceMode,
                              root.workspaceName, root.terminal,
                              root.workingDirectory, root.widgetId)
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
            || event.key === Qt.Key_Space) {
            root.activate()
            event.accepted = true
        }
    }

    Connections {
        target: platform
        function onLaunched(requestId) {
            if (requestId === root.widgetId)
                root.problem = ""
        }
        // The card shows the reason in place as well as the board toast, so a
        // refused command is never a dead tile with no explanation.
        function onLaunchFailed(requestId, reason) {
            if (requestId === root.widgetId)
                root.problem = reason
        }
    }

    Rectangle {
        id: surface

        anchors.fill: parent
        anchors.margins: 5
        radius: 14
        color: clickArea.containsMouse && root.runnable ? theme.cardAlt : "transparent"
        border.width: 1
        border.color: root.activeFocus ? theme.accent
                                       : (clickArea.containsMouse && root.runnable
                                          ? theme.line : "transparent")
    }

    Column {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - root.pad * 2)
        spacing: Math.round(root.pad * 0.35)
        visible: root.runnable

        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(72, Math.max(40, Math.round(Math.min(root.width, root.height) * 0.34)))
            height: width

            Image {
                id: iconImage
                anchors.fill: parent
                source: root.iconSource
                sourceSize.width: Math.round(parent.width * 2)
                sourceSize.height: Math.round(parent.height * 2)
                fillMode: Image.PreserveAspectFit
                visible: status === Image.Ready
            }

            Rectangle {
                anchors.fill: parent
                visible: iconImage.status !== Image.Ready
                radius: 14
                color: theme.cardAlt

                Text {
                    anchors.centerIn: parent
                    text: root.label.length > 0 ? root.label.charAt(0).toUpperCase() : "?"
                    color: theme.accent
                    font.pixelSize: Math.round(parent.height * 0.42)
                    font.weight: Font.DemiBold
                }
            }
        }

        Text {
            width: parent.width
            text: root.label
            color: theme.text
            font.pixelSize: 16
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            maximumLineCount: 2
            wrapMode: Text.Wrap
        }

        Text {
            width: parent.width
            visible: root.problem.length > 0
            text: root.problem
            color: theme.danger
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }

    // Missing app and no command: the tile is still a real card, so it explains
    // what settings need before a click can do anything.
    Text {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - root.pad * 2)
        visible: !root.runnable
        text: root.appMissing ? qsTr("This app is not installed.")
                              : qsTr("Set an app or a command in settings.")
        color: theme.muted
        font.pixelSize: 14
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }

    MouseArea {
        id: clickArea
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.runnable && !root.confirming
        cursorShape: Qt.PointingHandCursor
        onClicked: root.activate()
    }

    FocusScope {
        id: confirmScope

        anchors.fill: parent
        visible: root.confirming
        focus: root.confirming
        z: 20

        Keys.onEscapePressed: (event) => {
            root.confirming = false
            root.forceActiveFocus()
            event.accepted = true
        }

        Rectangle {
            anchors.fill: parent
            radius: 14
            color: theme.bg
            opacity: 0.92
        }

        MouseArea {
            anchors.fill: parent
            // Absorb clicks: only the two explicit buttons decide.
            onClicked: {}
        }

        Column {
            anchors.centerIn: parent
            width: Math.max(0, parent.width - root.pad * 2)
            spacing: 12

            Text {
                width: parent.width
                text: qsTr("Launch %1?").arg(root.label)
                color: theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 10

                LauncherButton {
                    label: qsTr("Cancel")
                    onTapped: {
                        root.confirming = false
                        root.forceActiveFocus()
                    }
                }

                LauncherButton {
                    label: qsTr("Launch")
                    primary: true
                    onTapped: root.launch()
                }
            }
        }
    }

    component LauncherButton: Rectangle {
        id: button

        property string label
        property bool primary: false
        signal tapped

        width: Math.max(76, buttonLabel.implicitWidth + 26)
        height: 34
        radius: 17
        color: button.primary ? theme.accent : theme.cardAlt
        border.width: 1
        border.color: button.activeFocus ? theme.accent : theme.line

        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: button.label
        Accessible.onPressAction: button.tapped()

        Text {
            id: buttonLabel
            anchors.centerIn: parent
            text: button.label
            color: button.primary ? theme.bg : theme.text
            font.pixelSize: 13
            font.weight: button.primary ? Font.DemiBold : Font.Normal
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
