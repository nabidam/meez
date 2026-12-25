import QtQuick

// Current conditions for one configured location (R1, R3). Every value comes from
// WeatherService: the card holds no clock, no network and no cache of its own, and
// formats through Locale so Persian digits are a rendering choice (R4). A missing
// location is one sentence pointing at settings; a stale reading stays at full
// strength with an accent offline line (DESIGN "Weather").
Item {
    id: root

    objectName: "weatherCard"
    property var cardSettings: ({})
    // Bound by Board.qml; the service keys its reading and cache by this id.
    property string widgetId: ""

    readonly property int pad: Math.round(Math.min(root.width, root.height) * 0.055) + 10

    // The service emits readingsChanged after a hydrate, a successful fetch or a
    // failure. No timer lives in the card, and it never computes freshness.
    property var reading: ({})

    function refreshReading() {
        reading = root.widgetId.length > 0 ? weather.readingFor(root.widgetId) : ({})
    }

    Component.onCompleted: refreshReading()
    onWidgetIdChanged: refreshReading()
    onCardSettingsChanged: refreshReading()

    Connections {
        target: weather
        function onReadingsChanged() { root.refreshReading() }
    }

    readonly property string label: {
        const value = root.cardSettings.label
        return typeof value === "string" ? value : ""
    }
    readonly property real latitude: root.cardSettings.latitude === undefined
                                     ? NaN : Number(root.cardSettings.latitude)
    readonly property real longitude: root.cardSettings.longitude === undefined
                                      ? NaN : Number(root.cardSettings.longitude)
    // R3: absent or out-of-range coordinates issue no request and show the
    // settings sentence instead of an error the service never produced.
    readonly property bool hasLocation: isFinite(root.latitude) && isFinite(root.longitude)
                                        && root.latitude >= -90 && root.latitude <= 90
                                        && root.longitude >= -180 && root.longitude <= 180

    readonly property bool hasData: root.reading.hasData === true
    readonly property bool stale: root.reading.stale === true
    readonly property string problem: root.reading.error !== undefined
                                      ? String(root.reading.error) : ""
    readonly property string fetchedAtIso: root.reading.fetchedAtIso !== undefined
                                           ? String(root.reading.fetchedAtIso) : ""

    // The service returns a condition key, never a translated sentence.
    readonly property string conditionText: {
        switch (root.reading.conditionKey) {
        case "clear": return qsTr("Clear")
        case "mostlyClear": return qsTr("Mostly clear")
        case "cloudy": return qsTr("Cloudy")
        case "fog": return qsTr("Fog")
        case "drizzle": return qsTr("Drizzle")
        case "rain": return qsTr("Rain")
        case "snow": return qsTr("Snow")
        case "thunder": return qsTr("Thunderstorm")
        default: return qsTr("Unknown conditions")
        }
    }
    readonly property string temperatureText: root.hasData
        ? locale.digits(Number(root.reading.temperatureC).toFixed(1)) + "\u00B0" : ""
    readonly property string fetchedText: root.hasData && root.fetchedAtIso.length > 0
        ? qsTr("Fetched %1").arg(locale.timeLabel(root.fetchedAtIso)) : ""
    // The age is the service's own arithmetic, formatted here: a reading that
    // crossed the ten-minute window is visible as old even before a refresh fails,
    // and its digits are Persian in fa (R4). No timer and no clock live in the card.
    readonly property int ageSeconds: root.reading.ageSeconds !== undefined
                                      ? Number(root.reading.ageSeconds) : -1
    readonly property string ageText: {
        if (!root.hasData || root.ageSeconds < 0)
            return ""
        if (root.ageSeconds < 60)
            return qsTr("Just now")
        if (root.ageSeconds < 3600)
            return qsTr("%1 min ago").arg(locale.digits(String(Math.floor(root.ageSeconds / 60))))
        return qsTr("%1 h ago").arg(locale.digits(String(Math.floor(root.ageSeconds / 3600))))
    }

    // KJ7: the card is one named group and its name carries the reading itself,
    // so a screen reader announces the summary, not just the location.
    readonly property string summaryText: {
        if (!root.hasData)
            return root.label.length > 0 ? root.label : qsTr("Weather")
        const parts = []
        if (root.label.length > 0)
            parts.push(root.label)
        parts.push(root.temperatureText)
        parts.push(root.conditionText)
        if (root.ageText.length > 0)
            parts.push(root.ageText)
        return parts.join(", ")
    }

    Accessible.role: Accessible.Grouping
    Accessible.name: root.summaryText
    // The explicit Text.AlignLeft on the prose below is the inline start: Qt flips
    // an explicit alignment inside a mirrored item.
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

                objectName: "weatherTitle"
                anchors.left: parent.left
                anchors.right: refreshButton.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Weather")
                color: theme.text
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            WeatherButton {
                id: refreshButton

                objectName: "weatherRefreshButton"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                label: "\u21BB"
                accessibleName: qsTr("Refresh the weather")
                onTapped: {
                    if (root.widgetId.length > 0)
                        weather.refresh(root.widgetId)
                }
            }
        }

        Item {
            id: body

            width: parent.width
            height: Math.max(0, content.height - header.height - footer.implicitHeight
                             - content.spacing * 2)

            // No location: one sentence and the settings hint, no request (R3).
            Text {
                objectName: "weatherNeedsLocation"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: !root.hasLocation
                text: qsTr("Set a location in settings.")
                color: theme.muted
                font.pixelSize: 14
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            // Error with no reading: the line, never the colour alone, plus Retry.
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                visible: root.hasLocation && !root.hasData && root.problem.length > 0

                Text {
                    objectName: "weatherError"
                    width: parent.width
                    text: root.problem
                    color: theme.danger
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignLeft
                }

                WeatherButton {
                    objectName: "weatherRetryButton"
                    label: qsTr("Retry")
                    accessibleName: qsTr("Retry fetching the weather")
                    onTapped: {
                        if (root.widgetId.length > 0)
                            weather.refresh(root.widgetId)
                    }
                }
            }

            // Loading keeps the last value visible when there is one; this case is
            // a first fetch with nothing to keep.
            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: root.hasLocation && !root.hasData && root.problem.length === 0
                text: qsTr("Loading…")
                color: theme.muted
                font.pixelSize: 14
                horizontalAlignment: Text.AlignLeft
            }

            // Current (or stale) reading. Temperature is the largest type in the
            // card; condition and location are secondary.
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                visible: root.hasData

                Text {
                    objectName: "weatherTemperature"
                    width: parent.width
                    text: root.temperatureText
                    color: theme.text
                    font.pixelSize: Math.round(Math.min(64, Math.max(26, root.height * 0.22)))
                    font.weight: Font.Light
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }

                Text {
                    objectName: "weatherCondition"
                    width: parent.width
                    text: root.conditionText
                    color: theme.text
                    font.pixelSize: 14
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }

                Text {
                    objectName: "weatherLocation"
                    width: parent.width
                    visible: root.label.length > 0
                    text: root.label
                    color: theme.muted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }
            }
        }

        Column {
            id: footer

            width: parent.width
            spacing: 2

            Text {
                objectName: "weatherFetched"
                width: parent.width
                visible: root.fetchedText.length > 0
                text: root.fetchedText
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                objectName: "weatherAge"
                width: parent.width
                visible: root.ageText.length > 0
                text: root.ageText
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            // A failed refresh keeps the reading and says so; it is never shown as
            // a fresh one (R2).
            Text {
                objectName: "weatherOffline"
                width: parent.width
                visible: root.stale
                text: qsTr("Offline — showing the last reading.")
                color: theme.accent
                font.pixelSize: 12
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                objectName: "weatherAttribution"
                width: parent.width
                text: qsTr("Weather data by Open-Meteo")
                color: theme.muted
                font.pixelSize: 11
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
            }
        }
    }

    // The card's only button shape. Every use supplies the name a screen reader
    // reads and the glyph the pointer shows.
    component WeatherButton: Rectangle {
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
