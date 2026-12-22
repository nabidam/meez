import QtQuick
import QtQuick.Window

// Root window. C++ sets the title and shows it (maximized by default, fullscreen
// when configured) before the window is visible, because the Hyprland rule matches
// the title at map time (Spike A, ADR-012).
Window {
    id: window

    visible: false
    color: theme.bg
    title: qsTr("Meez")

    onVisibleChanged: clock.setActive(visible)
    Component.onCompleted: clock.setActive(visible)

    Board {
        id: board
        anchors.fill: parent

        onWidthChanged: syncGrid()
        onHeightChanged: syncGrid()
        Component.onCompleted: syncGrid()

        function syncGrid() {
            grid.width = width
            grid.height = height
            grid.margin = Math.round(Math.min(width, height) * 0.032)
            grid.gap = Math.round(grid.margin * 0.36)
        }
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 32
    }

    Connections {
        target: platform
        function onLaunchFailed(desktopId, reason) {
            toast.show(reason)
        }
    }
}
