import QtQuick
import QtQuick.Controls

// Application tiles. Clicking one launches the app on another workspace and
// leaves the board where it is (ADR-010). The model reads .desktop files.
//
// `title` and `columns` are per card. An unset column count keeps the automatic
// width-based grid, so a card without settings looks exactly as it did before
// (docs/13-plugin-platform.md section 7).
Item {
    id: root

    objectName: "shortcutsCard"
    property var cardSettings: ({})

    readonly property string heading: {
        const title = root.cardSettings.title
        return (typeof title === "string" && title.trim().length > 0) ? title : qsTr("Apps")
    }
    readonly property int columns: {
        const override = root.cardSettings.columns
        if (typeof override === "number" && override >= 2 && override <= 6)
            return Math.round(override)
        return Math.max(2, Math.min(6, Math.floor(root.width / 150)))
    }
    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.05) + 8

    // Contents mirror once, here (R5): the heading starts on the right and the
    // tile grid flows from the right in fa. The heading's explicit Text.AlignLeft
    // is the inline start: Qt flips an explicit alignment inside a mirrored item.
    LayoutMirroring.enabled: locale.rtl
    LayoutMirroring.childrenInherit: true

    Accessible.role: Accessible.Grouping
    Accessible.name: root.heading

    Column {
        anchors.fill: parent
        anchors.margins: root.pad
        spacing: Math.round(root.pad * 0.4)

        Text {
            text: root.heading
            color: theme.text
            font.pixelSize: 16
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            width: parent.width
            horizontalAlignment: Text.AlignLeft
        }

        GridView {
            id: gridView
            width: parent.width
            height: root.height - root.pad * 2 - parent.spacing
            clip: true
            cellWidth: Math.floor(width / root.columns)
            cellHeight: Math.max(86, Math.round(cellWidth * 0.92))
            model: shortcutModel
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: gridView.contentHeight > gridView.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                width: 4
            }

            delegate: Item {
                id: tile

                required property int index
                required property string shortcutId
                required property string name
                required property string icon

                readonly property bool isFile: icon.startsWith("/")

                width: gridView.cellWidth
                height: gridView.cellHeight

                Accessible.role: Accessible.Button
                Accessible.name: tile.name
                Accessible.onPressAction: platform.openApp(tile.shortcutId)

                Rectangle {
                    id: surface
                    anchors.fill: parent
                    anchors.margins: 5
                    radius: 14
                    color: hoverArea.containsMouse ? theme.cardAlt : "transparent"
                    border.width: 1
                    border.color: hoverArea.containsMouse ? theme.line : "transparent"

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 16
                        spacing: 6

                        Image {
                            id: iconImage
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 44
                            height: 44
                            fillMode: Image.PreserveAspectFit
                            source: tile.icon.length > 0
                                    ? (tile.isFile
                                       ? "file://" + tile.icon
                                       : "image://theme/" + encodeURIComponent(tile.icon))
                                    : ""
                            sourceSize.width: 88
                            sourceSize.height: 88
                            visible: status === Image.Ready
                        }

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            visible: iconImage.status !== Image.Ready
                            width: 44
                            height: 44
                            radius: 12
                            color: theme.cardAlt

                            Text {
                                anchors.centerIn: parent
                                text: tile.name.length > 0 ? tile.name.charAt(0).toUpperCase() : "?"
                                color: theme.accent
                                font.pixelSize: 19
                                font.weight: Font.DemiBold
                            }
                        }

                        Text {
                            width: parent.width
                            text: tile.name
                            color: theme.text
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                    }
                }

                MouseArea {
                    id: hoverArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: platform.openApp(tile.shortcutId)
                }
            }
        }
    }
}
