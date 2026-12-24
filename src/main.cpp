#include "app/Doctor.h"
#include "app/Fonts.h"
#include "app/HyprlandSnippet.h"
#include "app/SingleInstance.h"
#include "board/BoardModel.h"
#include "board/GridGeometry.h"
#include "core/Config.h"
#include "platform/Platform.h"
#include "services/CalendarService.h"
#include "services/ClockService.h"
#include "services/CommandService.h"
#include "services/IconProvider.h"
#include "services/Locale.h"
#include "services/MarkdownRenderer.h"
#include "services/NotesLibrary.h"
#include "services/ShortcutModel.h"
#include "services/TodoModel.h"
#include "services/TodoFilterModel.h"
#include "services/UsageLog.h"
#include "services/WeatherService.h"

#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <QTranslator>
#include <QVariantMap>
#include <qqml.h>

#include <cstdio>

#ifndef MEEZ_VERSION
#define MEEZ_VERSION "0.1.0"
#endif

namespace {

int usage(bool ok = false)
{
    std::fprintf(ok ? stdout : stderr,
                 "meez - a home board for Wayland desktops\n"
                 "\n"
                 "usage:\n"
                 "  meez                 start or show the board\n"
                 "  meez show            show a running board\n"
                 "  meez doctor          read-only setup report; exit 0 clean, 1 failed, 2 bad invocation\n"
                 "  meez setup --print   print the Hyprland snippet (does not edit config)\n"
                 "  meez usage           dogfood log: focused time and launches, last 14 days\n"
                 "  meez --self-test     load config and models, print counts, exit\n"
                 "  meez --version\n");
    return ok ? 0 : 2;
}

bool isSubcommand(const QString &value)
{
    return value == QLatin1String("show") || value == QLatin1String("setup")
           || value == QLatin1String("usage") || value == QLatin1String("doctor");
}

} // namespace

int main(int argc, char *argv[])
{
    // Plain argv scan first: --help, --version and setup --print must work on a
    // headless machine, and constructing QGuiApplication there aborts without a
    // display. Only the board itself needs a platform plugin.
    QStringList args;
    args.reserve(argc);
    for (int i = 1; i < argc; ++i)
        args.append(QString::fromLocal8Bit(argv[i]));

    if (args.contains(QStringLiteral("--help")) || args.contains(QStringLiteral("-h")))
        return usage(true);
    if (args.contains(QStringLiteral("--version"))) {
        std::printf("meez %s\n", MEEZ_VERSION);
        return 0;
    }

    const QString command = args.value(0);
    if (!command.isEmpty() && command.startsWith(QLatin1Char('-'))
        && command != QLatin1String("--self-test"))
        return usage();
    if (!command.isEmpty() && !command.startsWith(QLatin1Char('-')) && !isSubcommand(command))
        return usage();

    if (command == QLatin1String("setup")) {
        if (!args.contains(QStringLiteral("--print"))) {
            std::fprintf(stderr, "usage: meez setup --print\n");
            return 2;
        }

        QCoreApplication cli(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("meez"));

        // The snippet must match the app's own window mode (ADR-012). Reading the
        // config here only creates it on a first run; it is never edited.
        Config config;
        if (!config.load()) {
            std::fprintf(stderr, "meez: using defaults; check %s\n",
                         qUtf8Printable(config.configPath()));
        }

        const QString monitor = HyprlandSnippet::detectMonitor();
        const QByteArray snippet = HyprlandSnippet::text(monitor, config.windowMode()).toUtf8();
        std::fwrite(snippet.constData(), 1, snippet.size(), stdout);

        // A bind the user already owns is the one mistake the snippet can cause.
        // Only the live compositor is consulted; the app never parses Hyprland configs.
        const QStringList conflicts = HyprlandSnippet::bindConflicts();
        if (!conflicts.isEmpty()) {
            std::fprintf(stderr,
                         "meez: warning: %s already bound. Change the key in the snippet "
                         "before pasting; meez will not do it for you.\n",
                         qUtf8Printable(conflicts.join(QStringLiteral(", "))));
        }
        return 0;
    }

    if (command == QLatin1String("usage")) {
        QCoreApplication cli(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("meez"));
        const QByteArray summary = UsageLog::report().toUtf8();
        std::fwrite(summary.constData(), 1, summary.size(), stdout);
        return 0;
    }

    if (command == QLatin1String("doctor")) {
        // R8: a doctor invocation takes no arguments; anything else is exit 2.
        if (args.size() > 1) {
            std::fprintf(stderr, "usage: meez doctor\n");
            return 2;
        }

        QCoreApplication cli(argc, argv);
        QCoreApplication::setApplicationName(QStringLiteral("meez"));
        QCoreApplication::setApplicationVersion(QStringLiteral(MEEZ_VERSION));

        // R8: doctor is read-only. loadReadOnly() reports a missing or broken
        // file instead of seeding one, so running doctor changes nothing.
        Config config;
        config.loadReadOnly();

        DoctorProbe probe;
        const QVector<DoctorResult> results = runChecks(probe, config, DoctorPaths{});
        const QByteArray text = renderText(results).toUtf8();
        std::fwrite(text.constData(), 1, text.size(), stdout);
        return exitCode(results);
    }

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setApplicationVersion(QStringLiteral(MEEZ_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Meez"));
    QGuiApplication::setDesktopFileName(QStringLiteral("meez"));

    // The bundled faces must be in the font database before the QML engine builds
    // its first text node. Vazirmatn is the UI face; the system families stay in
    // the list as the fallback for any glyph it does not carry.
    const QStringList bundledFamilies = MeezFonts::load();
    if (bundledFamilies.isEmpty()) {
        std::fprintf(stderr, "meez: could not load the bundled Vazirmatn fonts\n");
    } else {
        QFont appFont = QGuiApplication::font();
        QStringList families{QStringLiteral("Vazirmatn")};
        for (const QString &family : appFont.families()) {
            if (!family.isEmpty() && !families.contains(family))
                families.append(family);
        }
        appFont.setFamilies(families);
        QGuiApplication::setFont(appFont);
    }

    SingleInstance instance;

    // `meez show` talks to the running instance. A plain launch does the same if one
    // exists, then exits; this keeps the process model at one window (ADR-009).
    if (instance.notifyExisting())
        return 0;

    Config config;
    if (!config.load()) {
        std::fprintf(stderr, "meez: using defaults; check %s\n",
                     qUtf8Printable(config.configPath()));
    }

    // The interface locale is the app's own setting, not the system's. It is
    // resolved first because the catalogue, the schemas and the QML pages all
    // translate at construction time: installing the translator after any of them
    // has run would leave half a board in English (R2, R3).
    Locale locale(config.locale());

    // fa installs the built catalogue; en installs nothing, so every M1/M2 string
    // stays byte-identical. The restart toast is the only live-switch mechanism.
    QTranslator translator;
    if (locale.code() == QLatin1String("fa")) {
        if (translator.load(QStringLiteral(":/i18n/meez_fa.qm")))
            QCoreApplication::installTranslator(&translator);
        else
            std::fprintf(stderr, "meez: could not load the Persian translation\n");
    }

    BoardModel board;
    board.setLayouts(config.layouts());

    // The note and calendar services read their paths from the same config.
    NotesLibrary notes(config.notesDirectory());
    MarkdownRenderer markdown;
    CalendarService calendar(config.calendarPaths());

    // Direction has exactly one owner per layer: GridGeometry mirrors the logical
    // columns, and each card, panel, toolbar and editor flips itself with
    // LayoutMirroring. The application layout direction therefore stays LTR in
    // every language; setting it to RTL here would flip the same Row and anchor
    // twice, cancelling the per-card mirror (R5, DESIGN "Direction").
    QGuiApplication::setLayoutDirection(Qt::LeftToRight);

    ClockService clock;
    clock.setLanguage(locale.code());
    ShortcutModel shortcuts;
    TodoModel todo(config.todoPath());
    WeatherService weather;
    CommandService commandService;
    GridGeometry grid;
    Platform platform(&shortcuts);
    UsageLog usage;

    if (args.contains(QStringLiteral("--self-test"))) {
        std::fprintf(stderr,
                     "config: %s\nlayout: %d\nshortcuts: %d\ntodos: %d\nhyprland: %s\n"
                     "locale: %s\nnotes: %d\ncalendar: %d\n",
                     qUtf8Printable(config.configPath()), board.rowCount(), shortcuts.count(),
                     todo.count(), platform.hyprlandAvailable() ? "yes" : "no",
                     qUtf8Printable(locale.code()), notes.revision(), calendar.eventCount());
        return 0;
    }

    if (!instance.listen()) {
        std::fprintf(stderr, "meez: could not create the single-instance socket; "
                             "another instance may be starting.\n");
        return 4;
    }

    // Edit-mode writes are debounced and atomic: a drag never causes a write per
    // pixel, and a crash keeps the last committed layout (architecture 6.2).
    QTimer layoutSave;
    layoutSave.setSingleShot(true);
    layoutSave.setInterval(300);
    QObject::connect(&board, &BoardModel::layoutEdited, &layoutSave,
                     qOverload<>(&QTimer::start));
    QObject::connect(&layoutSave, &QTimer::timeout, &app, [&board, &config] {
        config.setLayouts(board.layouts());
        if (!config.save()) {
            std::fprintf(stderr, "meez: could not save %s\n",
                         qUtf8Printable(config.configPath()));
        }
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &layoutSave, [&board, &config] {
        if (!board.layouts().isEmpty()) {
            config.setLayouts(board.layouts());
            config.save();
        }
    });

    QVariantMap theme{
        {QStringLiteral("bg"), QStringLiteral("#0b0b0f")},
        {QStringLiteral("card"), QStringLiteral("#16161d")},
        {QStringLiteral("cardAlt"), QStringLiteral("#1d1d26")},
        {QStringLiteral("line"), QStringLiteral("#2a2a35")},
        {QStringLiteral("text"), QStringLiteral("#f2f2f7")},
        {QStringLiteral("muted"), QStringLiteral("#9a9aa8")},
        {QStringLiteral("accent"), QStringLiteral("#8ab4ff")},
        {QStringLiteral("danger"), QStringLiteral("#ff7b72")},
        {QStringLiteral("radius"), 22},
    };

    QQmlApplicationEngine engine;

    // One C++ type reaches QML: the per-card todo view. It is a view, not a
    // widget registry; the catalogue stays the static built-in list (ADR-005).
    qmlRegisterType<TodoFilterModel>("Meez", 1, 0, "TodoFilterModel");

    engine.addImageProvider(QStringLiteral("theme"), new IconProvider);
    engine.rootContext()->setContextProperty(QStringLiteral("boardModel"), &board);
    engine.rootContext()->setContextProperty(QStringLiteral("clock"), &clock);
    engine.rootContext()->setContextProperty(QStringLiteral("shortcutModel"), &shortcuts);
    engine.rootContext()->setContextProperty(QStringLiteral("todoModel"), &todo);
    engine.rootContext()->setContextProperty(QStringLiteral("grid"), &grid);
    engine.rootContext()->setContextProperty(QStringLiteral("platform"), &platform);
    engine.rootContext()->setContextProperty(QStringLiteral("config"), &config);
    engine.rootContext()->setContextProperty(QStringLiteral("locale"), &locale);
    engine.rootContext()->setContextProperty(QStringLiteral("notesLibrary"), &notes);
    engine.rootContext()->setContextProperty(QStringLiteral("markdown"), &markdown);
    engine.rootContext()->setContextProperty(QStringLiteral("calendar"), &calendar);
    engine.rootContext()->setContextProperty(QStringLiteral("weather"), &weather);
    engine.rootContext()->setContextProperty(QStringLiteral("command"), &commandService);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), theme);

    // Main.qml starts hidden and binds services to visible && not minimized.
    // Start them inactive here: a card built during engine.load() must not run
    // its command, or issue a weather request, before the window is mapped.
    weather.setActive(false);
    commandService.setActive(false);

    // The QML qrc lives in the static meez_core library, whose resource object
    // the linker would otherwise drop. Referencing its initializer keeps the real
    // qrc:/qml/Main.qml available at runtime.
    Q_INIT_RESOURCE(qml);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 3;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 3;

    // Title before show: the Hyprland rule matches it at map time (Spike A).
    window->setTitle(QStringLiteral("Meez"));

    // ADR-011 instrumentation: focused time and shortcut launches, local only.
    // Focus, not QWindow::visible: a window on an inactive Hyprland workspace can
    // stay mapped, so visibility would overcount.
    QObject::connect(window, &QWindow::activeChanged, &usage,
                     [window, &usage] { usage.setActive(window->isActive()); });
    // The calendar's five-minute reload is a fallback that stops while the board is
    // hidden, following the same visibility pattern as the clock.
    QObject::connect(window, &QWindow::activeChanged, &calendar,
                     [window, &calendar] { calendar.setActive(window->isActive()); });
    QObject::connect(&platform, &Platform::launched, &usage, &UsageLog::recordLaunch);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &usage,
                     [&usage] { usage.setActive(false); });
    usage.setActive(window->isActive());
    calendar.setActive(window->isActive());

    // ADR-012: maximized by default so the bar stays visible; fullscreen is opt-in.
    const bool fullscreen = config.windowMode() == QLatin1String("fullscreen");
    auto presentWindow = [window, fullscreen] {
        if (fullscreen)
            window->showFullScreen();
        else
            window->showMaximized();
    };

    QObject::connect(&instance, &SingleInstance::showRequested, window,
                     [window, &platform, presentWindow] {
                         presentWindow();
                         // `meez show` must bring the board to the user: focus its window
                         // (which follows it to `home`), not an empty workspace.
                         platform.showBoard();
                         window->raise();
                         window->requestActivate();
                     });

    presentWindow();

    // A fresh `meez show` maps silently onto `home`, so nothing would be visible.
    // Map first, then focus (ADR-010); a plain launch keeps the board out of the way.
    if (command == QLatin1String("show")) {
        QTimer::singleShot(200, &platform, [&platform] { platform.showBoard(); });
    }
    return app.exec();
}
