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

    // Services follow what is actually on screen, not focus. Hyprland has no
    // minimize action, so switching workspace leaves the window mapped, visible
    // and un-minimized: Platform::boardExposed asks the compositor whether the
    // board's workspace is shown on a monitor, from the event socket. Hiding or
    // minimizing stops the clock's tick and aborts any weather request without
    // discarding a good reading; a visible but unfocused board still refreshes.
    readonly property bool servicesActive:
        visible && visibility !== Window.Minimized && platform.boardExposed
    onServicesActiveChanged: {
        clock.setActive(servicesActive)
        weather.setActive(servicesActive)
        command.setActive(servicesActive)
    }
    Component.onCompleted: {
        clock.setActive(servicesActive)
        weather.setActive(servicesActive)
        command.setActive(servicesActive)
    }

    // RTL mirrors the logical columns once, inside GridGeometry; each card, panel,
    // toolbar and editor then mirrors itself with LayoutMirroring. The board root
    // is deliberately not mirrored and the application layout direction stays LTR
    // in every language (main.cpp), so drag and arrow math stay in logical columns
    // and no surface can flip twice (R5, DESIGN "Direction").
    Binding {
        target: grid
        property: "mirrored"
        value: locale.rtl
    }

    Board {
        id: board
        anchors.fill: parent

        onWidthChanged: {
            syncGrid()
            syncBreakpoint()
        }
        onHeightChanged: {
            syncGrid()
            syncBreakpoint()
        }
        Component.onCompleted: {
            syncGrid()
            syncBreakpoint()
        }

        function syncGrid() {
            grid.width = width
            grid.height = height
            grid.margin = Math.round(Math.min(width, height) * 0.032)
            grid.gap = Math.round(grid.margin * 0.36)
        }

        // Narrow boards get their own 6x8 layout; the wide board keeps 12x8.
        // Before the window has a size the ratio is meaningless, so wait.
        function syncBreakpoint() {
            if (width < 120 || height < 120)
                return
            const columns = (width < 1000 || width / height < 1.15) ? 6 : 12
            if (boardModel.columns !== columns) {
                boardModel.switchColumns(columns)
                grid.columns = columns
            }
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

    Connections {
        target: board
        function onNotice(text) {
            toast.show(text)
        }
    }
}
