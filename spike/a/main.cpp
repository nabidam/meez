// Spike A: the smallest window that can answer the compositor questions in
// docs/06-architecture.md section 17. Deliberately not the application skeleton.
//
// It sets the Wayland app_id to "meez" and the title to "Meez" before the window is
// shown, so the Hyprland rule can match exact values. Run with --self-test to verify
// construction without a compositor.

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

#include <cstdio>

namespace {

constexpr auto kQml = R"QML(
import QtQuick
import QtQuick.Window

Window {
    id: root

    visible: false
    color: "#101014"

    property string clockText: ""

    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: root.clockText = Qt.formatTime(new Date(), "HH:mm:ss")
    }

    Column {
        anchors.centerIn: parent
        spacing: 16

        Text {
            text: "Meez"
            color: "#f2f2f7"
            font.pixelSize: 72
            font.weight: Font.DemiBold
        }

        Text {
            text: root.clockText
            color: "#f2f2f7"
            font.pixelSize: 48
            font.family: "monospace"
        }

        Text {
            text: root.active ? "window focused" : "window not focused"
            color: root.active ? "#7ee787" : "#ff7b72"
            font.pixelSize: 20
        }

        Text {
            text: "Spike A - placement, fullscreen, restart focus"
            color: "#8b949e"
            font.pixelSize: 16
        }
    }
}
)QML";

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Meez"));
    QGuiApplication::setDesktopFileName(QStringLiteral("meez"));

    QQmlApplicationEngine engine;
    engine.loadData(QByteArray(kQml));
    if (engine.rootObjects().isEmpty())
        return 2;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 3;

    // Must happen before show(): Hyprland evaluates the rule at map time.
    window->setTitle(QStringLiteral("Meez"));

    if (app.arguments().contains(QStringLiteral("--self-test"))) {
        const QByteArray appId = QGuiApplication::desktopFileName().toUtf8();
        const QByteArray title = window->title().toUtf8();
        std::fprintf(stderr, "app_id: %s title: %s\n", appId.constData(), title.constData());
        return 0;
    }

    window->showFullScreen();
    return app.exec();
}
