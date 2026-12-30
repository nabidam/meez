#include "app/Doctor.h"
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
#include "services/TodoFilterModel.h"
#include "services/WeatherService.h"
#include "services/TodoModel.h"
#include "widgets/WidgetCatalog.h"

#include <QCryptographicHash>
#include <QAccessible>
#include <QAccessibleInterface>
#include <QDir>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QRegularExpression>
#include <QQuickWindow>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QTranslator>
#include <QUrl>
#include <QVariantMap>
#include <QWheelEvent>
#include <QtTest>

#include <functional>
#include <memory>

// The offscreen kernel journey: the real Config, BoardModel and services drive
// the real qrc QML, so M4's KJ1–KJ7 are walked without a compositor. The live
// Hyprland walkthrough still checks placement, focus, Orca and gestures (PLAN §7).
//
// M4 slot map (PLAN §1, §8):
//   KJ1 kj1DoctorReportsTheInstalledSetup       nine checks, clean exit, rendered report
//   KJ2 kj2AddsWeatherFromTheWireFixture        local HTTP fixture -> card surface
//   KJ3 kj3CachedReadingSurvivesAndRecovers     stale + offline line, then a fresh read
//   KJ4 kj4CommandRunsAndStopsWhenHidden        printf "build ok"; hidden board runs nothing
//   KJ5 kj5LayoutCacheAndCommandSurviveRestart  relaunch keeps geometry, cache, one run
//       boardExposureGatesServices              hidden board stops command + weather
//       commandWaitsForStartupExposure          nothing scheduled until the board is shown
//   KJ6 kj6PersianDataStaysPersianAndBytes      condition/labels/digits; stdout bytes
//       kj6PersianDayCellNamesTheEventCountInPersianDigits  day-cell count in Persian digits
//   KJ7 kj7AccessibleTreeAndKeyboardJourney     names, one grid stop, visual roving, Tab trap
//       kj7WeatherAccessibleNameCarriesTheReading  the name is the reading summary
//
// The M2/M3 journey remains in the same binary under explicit m2/m3 names so the
// older milestone evidence stays reproducible without reusing M4's KJ numbers:
//   m2Kj1LaunchesEnglishLtr                    English launch, LTR, M2 layout
//   m3Kj2AddingNotesCreatesAFile               Add Notes -> one new .md
//   m3Kj3EditingRendersAndPersists             edit, preview, restart
//   m3Kj4AgendaShowsIcsEventsOnce              .ics agenda, once per occurrence
//       m3AgendaDaysSettingDrivesTheWindow     the card's day window
//       m3AgendaFollowsIcsChanges              watcher update
//   m3Kj5RemovedNoteSurvivesAndTheNextIdIsFresh remove keeps file, fresh id
//   m3Kj6PersianMirrorsAndRendersJalali          Persian, digits, Jalali, labels
//       persianMirrorsContentsOnce             one mirror owner
//   m3Kj7PersianDragResizeAndArrowsFollowTheVisualDirection
//   m3Kj8EnglishContentsSitAtTheInlineStart      English direction and strings,
//                                              restart leaves notes/.ics untouched
class TestKernel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void m2Kj1LaunchesEnglishLtr();
    void languageButtonWritesTheSetting();
    void m3Kj2AddingNotesCreatesAFile();
    void m3Kj3EditingRendersAndPersists();
    void m3Kj4AgendaShowsIcsEventsOnce();
    void m3AgendaDaysSettingDrivesTheWindow();
    void m3AgendaFollowsIcsChanges();
    void agendaRowsAreReadOnlyAndScrollWhileHovered();
    void m3Kj5RemovedNoteSurvivesAndTheNextIdIsFresh();
    void editorRecreatesADeletedNote();
    void agendaEmptyStatesAreDistinct();
    void calendarCardRendersTheMonth();
    void calendarNavigationMovesBothSystems();
    void calendarSelectedDayShowsThreeTitles();
    void calendarCardLeavesCalendarFilesUntouched();
    void m3Kj6PersianMirrorsAndRendersJalali();
    void persianMirrorsContentsOnce();
    void m3Kj7PersianDragResizeAndArrowsFollowTheVisualDirection();
    void m3Kj8EnglishContentsSitAtTheInlineStart();
    void weatherCardNeedsALocation();
    void commandCardShowsPromptWithoutACommand();
    void commandCardShowsARefusal();
    void weatherCardShowsAnHonestStaleReading();
    void weatherCardCacheSurvivesTheLocaleSwitch();
    void accessibleTreeNamesCardsAndControls();
    void calendarGridIsOneTabStopAndRovesWithArrows();
    void launcherCardAndItsSettingsLoad();
    void settingsFormTrapsTab();

    // M4 release journey, last so the persisted state it writes cannot decide an
    // older milestone's starting board.
    void kj1DoctorReportsTheInstalledSetup();
    void kj2AddsWeatherFromTheWireFixture();
    void kj3CachedReadingSurvivesAndRecovers();
    void kj4CommandRunsAndStopsWhenHidden();
    void boardExposureGatesServices();
    void commandWaitsForStartupExposure();
    void kj5LayoutCacheAndCommandSurviveRestart();
    void kj6PersianDayCellNamesTheEventCountInPersianDigits();
    void kj6PersianDataStaysPersianAndBytes();
    void kj7WeatherAccessibleNameCarriesTheReading();
    void kj7AccessibleTreeAndKeyboardJourney();
    void cleanup();

private:
    struct Harness
    {
        explicit Harness(const QString &localeCode);
        ~Harness();

        bool load();
        QObject *child(const char *name) const;
        QList<QObject *> children(const char *name) const;

        // Removes and destroys the translator, if any. Destruction alone is not
        // enough: QCoreApplication keeps the raw pointer it was given.
        void dropTranslator();

        // Installed for `fa` only, before any QML page or catalogue lookup. The
        // app does the same in main.cpp; the restart toast is the live switch.
        std::unique_ptr<QTranslator> translator;

        std::unique_ptr<Config> config;
        std::unique_ptr<Locale> locale;
        std::unique_ptr<NotesLibrary> notes;
        std::unique_ptr<MarkdownRenderer> markdown;
        std::unique_ptr<CalendarService> calendar;
        std::unique_ptr<ClockService> clock;
        std::unique_ptr<BoardModel> board;
        std::unique_ptr<ShortcutModel> shortcuts;
        std::unique_ptr<TodoModel> todo;
        std::unique_ptr<GridGeometry> grid;
        std::unique_ptr<Platform> platform;
        std::unique_ptr<WeatherService> weather;
        std::unique_ptr<CommandService> command;

        QQmlApplicationEngine engine;
        QQuickWindow *window = nullptr;
        // Every QML warning the engine reports. A unit that touches the QML fails
        // on a warning instead of only printing it.
        QStringList qmlWarnings;
    };

    QString m_notesId;
    QString m_notesMarkdown;
    QString m_timedTitle;
    QString m_fixturePath;
    // R12's baseline for the .ics fixture, taken before the month card exists.
    QString m_calendarDigest;
    // R12/KJ8: every pre-existing note and .ics, hashed before the language
    // switch so the English restart can prove the cycle changed none of them.
    QString m_notesDigest;
    QString m_calendarTreeDigest;
    std::unique_ptr<Harness> m_en;
};

// ---- Harness ---------------------------------------------------------------

TestKernel::Harness::Harness(const QString &localeCode)
    : config(std::make_unique<Config>())
{
    config->load();

    locale = std::make_unique<Locale>(localeCode);

    // R2/R3: the Persian catalogue is installed before the catalogue's schemes,
    // the services and the QML pages are built, so nothing caches English text.
    if (locale->code() == QLatin1String("fa")) {
        translator = std::make_unique<QTranslator>();
        if (translator->load(QStringLiteral(MEEZ_QM_FILE)))
            QCoreApplication::installTranslator(translator.get());
        else
            qWarning() << "could not load" << MEEZ_QM_FILE;
    }

    notes = std::make_unique<NotesLibrary>(config->notesDirectory());
    markdown = std::make_unique<MarkdownRenderer>();
    calendar = std::make_unique<CalendarService>(config->calendarPaths());
    clock = std::make_unique<ClockService>();
    clock->setLanguage(locale->code());
    board = std::make_unique<BoardModel>();
    board->setLayouts(config->layouts());
    shortcuts = std::make_unique<ShortcutModel>();
    todo = std::make_unique<TodoModel>(config->todoPath());
    grid = std::make_unique<GridGeometry>();
    platform = std::make_unique<Platform>(shortcuts.get());
    weather = std::make_unique<WeatherService>();
    command = std::make_unique<CommandService>();

    // Direction has one owner per layer: GridGeometry mirrors the logical columns
    // and each card, panel, toolbar and editor mirrors itself with
    // LayoutMirroring. The application direction therefore stays LTR in every
    // language, exactly as main.cpp sets it: an RTL application direction would
    // also flip the same rows and anchors, cancelling the per-card mirror (R5).
    QGuiApplication::setLayoutDirection(Qt::LeftToRight);
}

TestKernel::Harness::~Harness()
{
    dropTranslator();
}

void TestKernel::Harness::dropTranslator()
{
    if (!translator)
        return;
    // The translator is harness-scoped: a test that leaves it installed would
    // leak Persian into the next English assertion in this process.
    QCoreApplication::removeTranslator(translator.get());
    translator.reset();
}

bool TestKernel::Harness::load()
{
    static bool registered = false;
    if (!registered) {
        qmlRegisterType<TodoFilterModel>("Meez", 1, 0, "TodoFilterModel");
        registered = true;
    }

    engine.addImageProvider(QStringLiteral("theme"), new IconProvider);

    const QVariantMap theme{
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

    // The same startup rule as main.cpp: Main.qml is built hidden, so a card
    // created during engine.load() must not run or fetch before the show. The
    // window's own servicesActive binding activates them after map time.
    weather->setActive(false);
    command->setActive(false);

    QQmlContext *context = engine.rootContext();
    context->setContextProperty(QStringLiteral("boardModel"), board.get());
    context->setContextProperty(QStringLiteral("clock"), clock.get());
    context->setContextProperty(QStringLiteral("shortcutModel"), shortcuts.get());
    context->setContextProperty(QStringLiteral("todoModel"), todo.get());
    context->setContextProperty(QStringLiteral("grid"), grid.get());
    context->setContextProperty(QStringLiteral("platform"), platform.get());
    context->setContextProperty(QStringLiteral("config"), config.get());
    context->setContextProperty(QStringLiteral("locale"), locale.get());
    context->setContextProperty(QStringLiteral("notesLibrary"), notes.get());
    context->setContextProperty(QStringLiteral("markdown"), markdown.get());
    context->setContextProperty(QStringLiteral("calendar"), calendar.get());
    context->setContextProperty(QStringLiteral("weather"), weather.get());
    context->setContextProperty(QStringLiteral("command"), command.get());
    context->setContextProperty(QStringLiteral("theme"), theme);

    QObject::connect(&engine, &QQmlApplicationEngine::warnings, [this](const QList<QQmlError> &errors) {
        for (const QQmlError &error : errors) {
            qWarning().noquote() << "QML:" << error.toString();
            qmlWarnings.append(error.toString());
        }
    });
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return false;

    window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return false;

    // Large enough for twelve columns, so the default layout is not reloaded under
    // a narrow breakpoint.
    window->resize(1600, 900);
    window->show();
    // The window is offscreen, so exposure is the deterministic readiness signal;
    // a fixed wait could hand a test an unexposed scene on a slow machine.
    if (!QTest::qWaitFor([this] { return window->isExposed(); }, 5000))
        return false;
    return true;
}

QObject *TestKernel::Harness::child(const char *name) const
{
    // Repeater and Loader items are visual children, not QObject children of the
    // window, so walk childItems() rather than QObject::findChild().
    if (!window)
        return nullptr;
    const QString wanted = QString::fromLatin1(name);
    std::function<QQuickItem *(QQuickItem *)> walk = [&](QQuickItem *item) -> QQuickItem * {
        if (item->objectName() == wanted)
            return item;
        const QList<QQuickItem *> kids = item->childItems();
        for (QQuickItem *kid : kids) {
            if (QQuickItem *found = walk(kid))
                return found;
        }
        return nullptr;
    };
    return walk(window->contentItem());
}

QList<QObject *> TestKernel::Harness::children(const char *name) const
{
    QList<QObject *> found;
    if (!window)
        return found;
    const QString wanted = QString::fromLatin1(name);
    std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        if (item->objectName() == wanted)
            found.append(item);
        for (QQuickItem *kid : item->childItems())
            walk(kid);
    };
    walk(window->contentItem());
    return found;
}

// ---- Fixture ---------------------------------------------------------------

namespace {

QString icsDateTime(const QDate &date, const QTime &time)
{
    // Floating local time: the same wall-clock the user sees, no time-zone id.
    return date.toString(QStringLiteral("yyyyMMdd")) + QLatin1Char('T')
           + time.toString(QStringLiteral("hhmmss"));
}

QString fixtureCalendar(const QString &directory, const QDate &today, const QString &timedTitle)
{
    QDir().mkpath(directory);
    const QString path = directory + QStringLiteral("/kernel-fixture.ics");

    const QDate tomorrow = today.addDays(1);
    const QDate weekAgo = today.addDays(-7);

    QString ics;
    ics += QStringLiteral("BEGIN:VCALENDAR\r\n"
                          "VERSION:2.0\r\n"
                          "PRODID:-//Meez//Kernel//EN\r\n");

    // All-day, today. DTEND is exclusive in iCalendar.
    ics += QStringLiteral("BEGIN:VEVENT\r\n"
                          "UID:kernel-all-day\r\n"
                          "DTSTAMP:20260101T000000Z\r\n"
                          "DTSTART;VALUE=DATE:%1\r\n"
                          "DTEND;VALUE=DATE:%2\r\n"
                          "SUMMARY:Release day\r\n"
                          "END:VEVENT\r\n")
               .arg(today.toString(QStringLiteral("yyyyMMdd")),
                    tomorrow.toString(QStringLiteral("yyyyMMdd")));

    // Weekly recurrence: one occurrence in the past, one today. COUNT keeps the
    // series finite so the "once per occurrence" assertion is exact.
    ics += QStringLiteral("BEGIN:VEVENT\r\n"
                          "UID:kernel-weekly\r\n"
                          "DTSTAMP:20260101T000000Z\r\n"
                          "DTSTART:%1\r\n"
                          "DTEND:%2\r\n"
                          "RRULE:FREQ=WEEKLY;COUNT=2\r\n"
                          "SUMMARY:Standup\r\n"
                          "END:VEVENT\r\n")
               .arg(icsDateTime(weekAgo, QTime(18, 0)),
                    icsDateTime(weekAgo, QTime(18, 30)));

    // Timed, tomorrow.
    ics += QStringLiteral("BEGIN:VEVENT\r\n"
                          "UID:kernel-timed\r\n"
                          "DTSTAMP:20260101T000000Z\r\n"
                          "DTSTART:%1\r\n"
                          "DTEND:%2\r\n"
                          "SUMMARY:%3\r\n"
                          "END:VEVENT\r\n")
               .arg(icsDateTime(tomorrow, QTime(9, 30)),
                    icsDateTime(tomorrow, QTime(10, 30)), timedTitle);

    ics += QStringLiteral("END:VCALENDAR\r\n");

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    file.write(ics.toUtf8());
    file.close();
    return path;
}

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

QByteArray readBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

// A whole-file rewrite, the way the app writes: the watcher must see one finished
// file, never a half-written one that would register as a broken calendar.
bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

// The weather wire fixture: the same committed JSON the unit suite serves, so
// the kernel journey exercises the real parser without a live host.
QByteArray weatherFixture(const QString &name)
{
    return readBytes(QStringLiteral(MEEZ_WEATHER_FIXTURES_DIR) + QLatin1Char('/') + name);
}

// A one-request-at-a-time local HTTP server for the weather card. It answers the
// committed fixture (or a 500 when `failing` is set), so KJ2 and KJ3 walk the
// real WeatherService/parser and never reach Open-Meteo.
class WeatherFixtureServer : public QTcpServer
{
public:
    QByteArray body;
    bool failing = false;
    int requestCount = 0;

    bool start() { return listen(QHostAddress::LocalHost, 0); }

    QUrl baseUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/v1/forecast").arg(serverPort()));
    }

protected:
    void incomingConnection(qintptr descriptor) override
    {
        auto *socket = new QTcpSocket(this);
        socket->setSocketDescriptor(descriptor);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { consume(socket); });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }

private:
    void consume(QTcpSocket *socket)
    {
        if (socket->property("answered").toBool())
            return;
        QByteArray buffer = socket->property("buffer").toByteArray();
        buffer += socket->readAll();
        socket->setProperty("buffer", buffer);
        if (!buffer.contains("\r\n\r\n"))
            return;
        socket->setProperty("answered", true);
        ++requestCount;

        const QByteArray payload = failing ? QByteArrayLiteral("offline") : body;
        QByteArray response = failing ? QByteArrayLiteral("HTTP/1.1 500 Error\r\n")
                                      : QByteArrayLiteral("HTTP/1.1 200 OK\r\n");
        response += QByteArrayLiteral("Content-Type: application/json\r\nContent-Length: ")
                    + QByteArray::number(payload.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n") + payload;
        socket->write(response);
        socket->disconnectFromHost();
    }
};

// KJ1: the doctor's only spawner, answered from the committed scrubbed captures.
// No compositor and no display are involved.
class FixtureDoctorProbe : public DoctorProbe
{
public:
    DoctorCommand run(const QString &program, const QStringList &arguments,
                      int) const override
    {
        DoctorCommand command;
        command.ok = true;
        command.exitCode = 0;
        if (program != QLatin1String("hyprctl"))
            return command;
        if (arguments.contains(QStringLiteral("version"))) {
            command.standardOutput = QByteArrayLiteral("Hyprland 0.57.0\n");
        } else if (arguments.contains(QStringLiteral("monitors"))) {
            command.standardOutput =
                readBytes(QStringLiteral(MEEZ_DOCTOR_FIXTURES_DIR "/monitors-one.json"));
        } else if (arguments.contains(QStringLiteral("clients"))) {
            command.standardOutput = readBytes(
                QStringLiteral(MEEZ_DOCTOR_FIXTURES_DIR "/clients-board-maximized.json"));
        }
        return command;
    }
};

QStringList eventTitles(const QVariantList &events)
{
    QStringList titles;
    for (const QVariant &value : events)
        titles.append(value.toMap().value(QStringLiteral("title")).toString());
    return titles;
}

QStringList rowLabels(const QVariantList &rows)
{
    QStringList labels;
    for (const QVariant &value : rows) {
        const QVariantMap row = value.toMap();
        if (row.value(QStringLiteral("kind")).toString() == QLatin1String("event"))
            labels.append(row.value(QStringLiteral("label")).toString());
    }
    return labels;
}

bool containsPersian(const QString &text)
{
    for (const QChar character : text) {
        const ushort value = character.unicode();
        if (value >= 0x0600 && value <= 0x06FF)
            return true;
    }
    return false;
}

int indexOfWidgetType(const BoardModel *board, const QString &type)
{
    for (int index = 0; index < board->rowCount(); ++index) {
        if (board->widgetAt(index).value(QStringLiteral("type")).toString() == type)
            return index;
    }
    return -1;
}

// R12: a stable digest of a pre-existing .ics, compared around every card action.
QString fileDigest(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray digest = QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toHex());
}

// A weather cache entry a previous launch would have written: the same shape
// WeatherService reads, aged by `ageSeconds` so a refresh is due.
QString weatherCachePath(const QString &cardId, double latitude, double longitude)
{
    return WeatherService::cacheDirectory() + QLatin1Char('/') + cardId + QLatin1Char('-')
           + QString::number(latitude, 'f', 3) + QLatin1Char('-')
           + QString::number(longitude, 'f', 3) + QStringLiteral(".json");
}

bool seedWeatherCache(const QString &cardId, double latitude, double longitude, double temperature,
                      int code, int ageSeconds)
{
    QDir().mkpath(WeatherService::cacheDirectory());
    const QJsonObject object{
        {QStringLiteral("label"), QStringLiteral("Tehran")},
        {QStringLiteral("latitude"), latitude},
        {QStringLiteral("longitude"), longitude},
        {QStringLiteral("temperatureC"), temperature},
        {QStringLiteral("code"), code},
        {QStringLiteral("fetchedAtIso"),
         QDateTime::currentDateTime().addSecs(-ageSeconds).toString(Qt::ISODate)},
    };
    return writeBytes(weatherCachePath(cardId, latitude, longitude),
                      QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QByteArray weatherCacheBytes(const QString &cardId, double latitude, double longitude)
{
    QFile file(weatherCachePath(cardId, latitude, longitude));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

int inMonthCellCount(const QVariantList &cells)
{
    int count = 0;
    for (const QVariant &value : cells) {
        if (value.toMap().value(QStringLiteral("inMonth")).toBool())
            ++count;
    }
    return count;
}

// R12: one digest over every file in a directory, names included, so a note or an
// .ics that changed byte-for-byte cannot pass a mirror test unnoticed.
QString treeDigest(const QString &directory)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QDir dir(directory);
    const QStringList names = dir.entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &name : names) {
        hash.addData(name.toUtf8());
        QFile file(dir.filePath(name));
        if (file.open(QIODevice::ReadOnly))
            hash.addData(file.readAll());
    }
    return QString::fromLatin1(hash.result().toHex());
}

// The scene position of an item's centre, the point a user would grab.
QPointF centreOf(const QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0));
}

// A card's own delegate rectangle, from a loaded card component: card content ->
// Loader -> the delegate Rectangle that owns the board chrome.
QQuickItem *delegateOf(QQuickItem *cardContent)
{
    return cardContent && cardContent->parentItem() ? cardContent->parentItem()->parentItem()
                                                    : nullptr;
}

// The LayoutMirroring attached value an item actually carries. Reading the
// attached property, rather than inferring direction from a position, is what
// makes a second mirror owner fail a test instead of only moving a pixel.
bool layoutMirroringEnabled(QQuickItem *item)
{
    if (!item)
        return false;
    QQmlContext *context = QQmlEngine::contextForObject(item);
    if (!context)
        return false;
    QQmlExpression expression(context, item, QStringLiteral("LayoutMirroring.enabled"));
    return expression.evaluate().toBool();
}

// The alignment a Text really renders with, after Qt has applied the effective
// layout direction. It is the only value that can catch a double flip: the cards
// write Text.AlignLeft as their inline start and Qt mirrors it inside a mirrored
// item, so a second flip (an explicit AlignRight, or an RTL application
// direction on top of LayoutMirroring) reads back as AlignLeft in fa.
int effectiveTextAlignment(QQuickItem *item)
{
    if (!item)
        return -1;
    QQmlContext *context = QQmlEngine::contextForObject(item);
    if (!context)
        return -1;
    QQmlExpression expression(context, item, QStringLiteral("effectiveHorizontalAlignment"));
    return expression.evaluate().toInt();
}

QQuickItem *findByObjectName(QQuickItem *root, const char *name)
{
    if (!root)
        return nullptr;
    if (root->objectName() == QLatin1String(name))
        return root;
    for (QQuickItem *kid : root->childItems()) {
        if (QQuickItem *found = findByObjectName(kid, name))
            return found;
    }
    return nullptr;
}

// A pointer drag as Qt Quick's handlers see it: press, several moves (a drag
// handler only tracks once the platform drag distance is passed) and release.
void dragPointer(QQuickWindow *window, const QPointF &from, const QPointF &to)
{
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from.toPoint());
    for (int step = 1; step <= 4; ++step)
        QTest::mouseMove(window, (from + (to - from) * (step / 4.0)).toPoint());
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to.toPoint());
}

// R11: the name QAccessible reads for one QML object, exactly as a screen reader
// gets it. Empty when the object carries no interface or no name.
QString accessibleNameOf(QObject *object)
{
    if (!object)
        return {};
    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(object);
    return iface ? iface->text(QAccessible::Name) : QString();
}

// Every name in the accessible tree that starts at `iface`. QQuickWindow exposes
// its visible item tree this way; the walk is the same one an assistive client
// performs.
void collectAccessibleNames(QAccessibleInterface *iface, QStringList *names, int depth = 0)
{
    if (!iface || depth > 12)
        return;
    const QString name = iface->text(QAccessible::Name);
    if (!name.isEmpty())
        names->append(name);
    for (int index = 0; index < iface->childCount(); ++index)
        collectAccessibleNames(iface->child(index), names, depth + 1);
}

bool isInside(QQuickItem *item, const QQuickItem *ancestor)
{
    for (QQuickItem *current = item; current != nullptr; current = current->parentItem()) {
        if (current == ancestor)
            return true;
    }
    return false;
}

} // namespace

// ---- Journey ---------------------------------------------------------------

void TestKernel::initTestCase()
{
    // The fixture lives in the configured calendar directory, which is the XDG
    // data default on a first run. Reading Config here is the cheapest way to
    // find it without duplicating the path rule.
    Config config;
    config.load();
    const QString directory = config.calendarPaths().value(0);
    m_timedTitle = QStringLiteral("Kernel review");
    m_fixturePath = fixtureCalendar(directory, QDate::currentDate(), m_timedTitle);
    QVERIFY(!m_fixturePath.isEmpty());

    m_en = std::make_unique<Harness>(QStringLiteral("en"));
    QVERIFY(m_en->load());
}

void TestKernel::m2Kj1LaunchesEnglishLtr()
{
    // KJ1: English, LTR, the M2 layout is intact.
    QCOMPARE(m_en->locale->code(), QStringLiteral("en"));
    QVERIFY(!m_en->locale->rtl());
    QVERIFY(!m_en->grid->mirrored());

    // R1: a first run is a real v3 file, and every v3 key resolves in memory.
    QVERIFY(m_en->config->isLoaded());
    QCOMPARE(m_en->config->locale(), QStringLiteral("en"));
    QVERIFY(m_en->config->notesDirectory().endsWith(QStringLiteral("/meez/notes")));
    QCOMPARE(m_en->config->calendarPaths().size(), 1);
    QVERIFY(m_en->config->calendarPaths().first().endsWith(QStringLiteral("/meez/calendar")));

    QFile stored(m_en->config->configPath());
    QVERIFY(stored.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(stored.readAll()).object();
    stored.close();
    QCOMPARE(root.value(QStringLiteral("version")).toInt(), 3);
    QVERIFY(root.contains(QStringLiteral("locale")));
    QVERIFY(root.value(QStringLiteral("notes")).isObject());
    QVERIFY(root.value(QStringLiteral("calendar")).isObject());

    // The default v3 layout still describes the M2 board: clock, todo, shortcuts.
    QCOMPARE(m_en->board->rowCount(), 3);
    QCOMPARE(m_en->board->widgetAt(0).value(QStringLiteral("type")).toString(),
             QStringLiteral("clock"));

    // The real qrc QML loaded and the board owns the three M2 cards. The delegate
    // is built by the Repeater, so the card rectangles are visual children; the
    // model's own rows are the stable assertion here.
    QVERIFY(m_en->child("board") != nullptr);
    QCOMPARE(m_en->board->widgetAt(0).value(QStringLiteral("type")).toString(),
             QStringLiteral("clock"));
    QCOMPARE(m_en->board->widgetAt(1).value(QStringLiteral("type")).toString(),
             QStringLiteral("todo"));
    QCOMPARE(m_en->board->widgetAt(2).value(QStringLiteral("type")).toString(),
             QStringLiteral("shortcuts"));
}

void TestKernel::languageButtonWritesTheSetting()
{
    // R2: the toolbar button is the only switch a user has. It writes the key
    // immediately and the value survives; the running engine applies it at
    // startup, which the Persian harness below proves.
    QObject *button = m_en->child("languageButton");
    QVERIFY(button != nullptr);

    QVERIFY(QMetaObject::invokeMethod(button, "tapped"));
    QTRY_COMPARE(m_en->config->locale(), QStringLiteral("fa"));

    Config stored;
    QVERIFY(stored.load());
    QCOMPARE(stored.locale(), QStringLiteral("fa"));

    QVERIFY(QMetaObject::invokeMethod(button, "tapped"));
    QTRY_COMPARE(m_en->config->locale(), QStringLiteral("en"));
    QCOMPARE(m_en->locale->code(), QStringLiteral("en"));
    QVERIFY(!m_en->grid->mirrored());
}

void TestKernel::m3Kj2AddingNotesCreatesAFile()
{
    // KJ2: Add widget -> Notes. One new .md appears and the card is empty.
    QCOMPARE(m_en->notes->directory(), m_en->config->notesDirectory());
    const QString directory = m_en->notes->directory();
    QVERIFY(QDir(directory).exists());

    // The M2 default board fills the 12x8 grid. Freeing space is an edit-mode
    // action, so the journey does what a user would: shrink the tall card. The
    // default layout itself is still pinned by KJ1.
    int shortcutsIndex = -1;
    for (int i = 0; i < m_en->board->rowCount(); ++i) {
        if (m_en->board->widgetAt(i).value(QStringLiteral("type")).toString()
            == QLatin1String("shortcuts")) {
            shortcutsIndex = i;
            break;
        }
    }
    QVERIFY(shortcutsIndex >= 0);
    QVERIFY(m_en->board->resizeWidget(shortcutsIndex, 6, 2));

    const int index = m_en->board->addWidget(QStringLiteral("notes"));
    QVERIFY(index >= 0);
    m_notesId = m_en->board->widgetAt(index).value(QStringLiteral("id")).toString();

    QVERIFY2(QRegularExpression(QStringLiteral("^w_notes_[0-9a-f]+$")).match(m_notesId).hasMatch(),
             qPrintable(m_notesId));
    const QString path = m_en->notes->pathFor(m_notesId);
    QVERIFY(path.startsWith(directory + QLatin1Char('/')));
    QTRY_VERIFY(QFileInfo::exists(path));
    QVERIFY(path.endsWith(m_notesId + QStringLiteral(".md")));

    // Board.qml is the single consumer of widgetCreated: it created this file.
    QTRY_COMPARE(m_en->notes->read(m_notesId), QString());

    QObject *card = nullptr;
    QTRY_VERIFY((card = m_en->child("notesCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), m_notesId);

    QObject *writeButton = nullptr;
    QTRY_VERIFY((writeButton = m_en->child("notesWriteButton")) != nullptr);
    QTRY_VERIFY(writeButton->property("visible").toBool());
    QVERIFY(m_en->child("notesPreviewArea") != nullptr);
}

void TestKernel::m3Kj3EditingRendersAndPersists()
{
    // KJ3: write a heading and a checklist item, save, render, then read the file
    // back with a fresh library (the restart half).
    QVERIFY(!m_notesId.isEmpty());
    QObject *board = m_en->child("board");
    QVERIFY(board != nullptr);

    QVERIFY(QMetaObject::invokeMethod(board, "openNoteEditor",
                                      Q_ARG(QVariant, m_notesId)));
    QObject *editor = nullptr;
    QTRY_VERIFY((editor = m_en->child("noteEditor")) != nullptr);

    QObject *area = nullptr;
    QTRY_VERIFY((area = m_en->child("noteEditorText")) != nullptr);

    // DESIGN: Tab stays inside the modal. Save is disabled while clean, so the
    // chain is the text field and Cancel; Backtab returns to the field.
    const auto focusedInEditor = [this]() {
        QQuickItem *item = m_en->window->activeFocusItem();
        return item ? item->objectName() : QString();
    };
    qobject_cast<QQuickItem *>(area)->forceActiveFocus();
    QTRY_COMPARE(focusedInEditor(), QStringLiteral("noteEditorText"));
    QTest::keyClick(m_en->window, Qt::Key_Tab);
    QTRY_COMPARE(focusedInEditor(), QStringLiteral("noteEditorCancel"));
    QTest::keyClick(m_en->window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_COMPARE(focusedInEditor(), QStringLiteral("noteEditorText"));

    // No trailing newline: the editor must store exactly these bytes (R6).
    m_notesMarkdown = QStringLiteral("# Today\n\n- [ ] review M3\n\n`code` and *emphasis*");
    area->setProperty("text", m_notesMarkdown);
    QTRY_VERIFY(editor->property("dirty").toBool());

    QVERIFY(QMetaObject::invokeMethod(editor, "save"));
    QTRY_VERIFY(m_en->child("noteEditor") == nullptr);

    const QString path = m_en->notes->pathFor(m_notesId);
    QCOMPARE(readBytes(path), m_notesMarkdown.toUtf8());
    QCOMPARE(m_en->notes->read(m_notesId), m_notesMarkdown);

    // Rendered, not raw: the card holds HTML from C++ and QML has no parser.
    QObject *card = m_en->child("notesCard");
    QVERIFY(card != nullptr);
    QTRY_VERIFY(card->property("previewHtml").toString().contains(QStringLiteral("<h1")));
    const QString html = card->property("previewHtml").toString();
    QVERIFY(html.contains(QStringLiteral("Today")));
    QVERIFY(html.contains(QStringLiteral("review M3")));

    QObject *preview = nullptr;
    QTRY_VERIFY((preview = m_en->child("notesPreview")) != nullptr);
    QVERIFY(preview->property("text").toString().contains(QStringLiteral("review M3")));

    // Quit and relaunch: the file is the source of truth, byte for byte.
    NotesLibrary reopened(m_en->notes->directory());
    QCOMPARE(reopened.read(m_notesId), m_notesMarkdown);
    QCOMPARE(readBytes(path), m_notesMarkdown.toUtf8());
}

void TestKernel::m3Kj4AgendaShowsIcsEventsOnce()
{
    QVERIFY(m_en->calendar->eventCount() > 0);
    QCOMPARE(m_en->calendar->paths().size(), 1);
    QVERIFY(m_en->calendar->lastError().isEmpty());

    const QDate today = QDate::currentDate();
    const QString todayIso = today.toString(Qt::ISODate);
    const QString tomorrowIso = today.addDays(1).toString(Qt::ISODate);

    // All-day first, then timed by start. The all-day end is exclusive in the
    // fixture and KCalendarCore exposes the inclusive last day.
    const QVariantList todayEvents = m_en->calendar->eventsForDay(todayIso);
    const QStringList expectedToday{QStringLiteral("Release day"), QStringLiteral("Standup")};
    QCOMPARE(eventTitles(todayEvents), expectedToday);
    QVERIFY(todayEvents.at(0).toMap().value(QStringLiteral("allDay")).toBool());
    const QDateTime standup =
        QDateTime::fromString(todayEvents.at(1).toMap().value(QStringLiteral("startIso")).toString(),
                              Qt::ISODate);
    QVERIFY(standup.isValid());
    QCOMPARE(standup.time(), QTime(18, 0));

    const QVariantList tomorrowEvents = m_en->calendar->eventsForDay(tomorrowIso);
    QCOMPARE(eventTitles(tomorrowEvents), QStringList{m_timedTitle});
    const QDateTime review =
        QDateTime::fromString(tomorrowEvents.at(0).toMap().value(QStringLiteral("startIso")).toString(),
                              Qt::ISODate);
    QVERIFY(review.isValid());
    QCOMPARE(review.time(), QTime(9, 30));

    // Seven days from today: one weekly occurrence, not the whole series.
    const QVariantList groups = m_en->calendar->agenda(todayIso, 7);
    QCOMPARE(groups.size(), 2);
    QStringList agendaTitles;
    for (const QVariant &group : groups)
        agendaTitles.append(eventTitles(group.toMap().value(QStringLiteral("events")).toList()));
    agendaTitles.sort();
    QStringList expected{QStringLiteral("Release day"), QStringLiteral("Standup"), m_timedTitle};
    expected.sort();
    QCOMPARE(agendaTitles, expected);

    // The card reads the same groups and labels the days through Locale.
    const int index = m_en->board->addWidget(QStringLiteral("agenda"));
    QVERIFY(index >= 0);

    QObject *card = nullptr;
    QTRY_VERIFY((card = m_en->child("agendaCard")) != nullptr);

    QVariantList rows;
    QTRY_VERIFY(!(rows = card->property("rows").toList()).isEmpty());
    const QStringList labels = rowLabels(rows);
    QCOMPARE(labels.count(QStringLiteral("Standup")), 1);
    QCOMPARE(labels.count(m_timedTitle), 1);
    QCOMPARE(labels.count(QStringLiteral("Release day")), 1);

    bool sawAllDayWithoutTime = false;
    bool sawTimed = false;
    for (const QVariant &value : rows) {
        const QVariantMap row = value.toMap();
        if (row.value(QStringLiteral("kind")).toString() != QLatin1String("event"))
            continue;
        if (row.value(QStringLiteral("label")).toString() == QLatin1String("Release day")) {
            sawAllDayWithoutTime = row.value(QStringLiteral("allDay")).toBool()
                                   && row.value(QStringLiteral("time")).toString().isEmpty();
        }
        if (row.value(QStringLiteral("label")).toString() == m_timedTitle)
            sawTimed = row.value(QStringLiteral("time")).toString() == QLatin1String("09:30");
    }
    QVERIFY(sawAllDayWithoutTime);
    QVERIFY(sawTimed);
}

void TestKernel::m3AgendaDaysSettingDrivesTheWindow()
{
    // R9: the next `days` local days are the card's window, and the setting takes
    // effect on the live card through BoardModel: no reload, no new delegate.
    QObject *card = m_en->child("agendaCard");
    QVERIFY(card != nullptr);

    int index = -1;
    for (int i = 0; i < m_en->board->rowCount(); ++i) {
        if (m_en->board->widgetAt(i).value(QStringLiteral("type")).toString()
            == QLatin1String("agenda")) {
            index = i;
            break;
        }
    }
    QVERIFY(index >= 0);

    const auto labels = [&card]() {
        return rowLabels(card->property("rows").toList());
    };

    QCOMPARE(card->property("days").toInt(), 7);
    QTRY_VERIFY(labels().contains(m_timedTitle)); // tomorrow, day two of seven

    // One day: today only, so tomorrow's timed event leaves the card and today's
    // all-day and weekly occurrence stay.
    QVERIFY(m_en->board->setWidgetSettings(index, QVariantMap{{QStringLiteral("days"), 1}}));
    QTRY_COMPARE(card->property("days").toInt(), 1);
    QTRY_VERIFY(!labels().contains(m_timedTitle));
    QVERIFY(labels().contains(QStringLiteral("Release day")));
    QVERIFY(labels().contains(QStringLiteral("Standup")));

    // Fourteen days: the same card sees the event again. Nothing but the setting
    // changed, and no second card was created.
    QVERIFY(m_en->board->setWidgetSettings(index, QVariantMap{{QStringLiteral("days"), 14}}));
    QTRY_COMPARE(card->property("days").toInt(), 14);
    QTRY_VERIFY(labels().contains(m_timedTitle));
    QCOMPARE(m_en->children("agendaCard").size(), 1);

    // Back to the documented default, so the rest of the journey sees KJ4's board.
    QVERIFY(m_en->board->setWidgetSettings(index, QVariantMap{{QStringLiteral("days"), 7}}));
    QTRY_COMPARE(card->property("days").toInt(), 7);
    QCOMPARE(card->property("eventCount").toInt(), 3); // today's two, tomorrow's one
}

void TestKernel::m3AgendaFollowsIcsChanges()
{
    // R9/R8: a change to the configured .ics reaches the card through the watcher,
    // with the same harness, the same service and the same card.
    QObject *card = m_en->child("agendaCard");
    QVERIFY(card != nullptr);
    QVERIFY(!m_fixturePath.isEmpty());

    const auto labels = [&card]() {
        return rowLabels(card->property("rows").toList());
    };
    const QString title = QStringLiteral("Live agenda event");
    QVERIFY(!labels().contains(title));

    const QByteArray original = readBytes(m_fixturePath);
    QVERIFY(!original.isEmpty());
    const int baselineCount = m_en->calendar->eventCount();
    QVERIFY(m_en->calendar->lastError().isEmpty());

    // Append one timed event, tomorrow at 11:00, inside the seven-day window.
    const QDate tomorrow = QDate::currentDate().addDays(1);
    const QString block =
        QStringLiteral("BEGIN:VEVENT\r\n"
                       "UID:kernel-live\r\n"
                       "DTSTAMP:20260101T000000Z\r\n"
                       "DTSTART:%1\r\n"
                       "DTEND:%2\r\n"
                       "SUMMARY:%3\r\n"
                       "END:VEVENT\r\n")
            .arg(icsDateTime(tomorrow, QTime(11, 0)),
                 icsDateTime(tomorrow, QTime(12, 0)), title);
    QByteArray updated = original;
    QVERIFY(updated.contains("END:VCALENDAR"));
    updated.replace("END:VCALENDAR", block.toUtf8() + "END:VCALENDAR");

    const int before = m_en->calendar->revision();
    QVERIFY(writeBytes(m_fixturePath, updated));

    QTRY_VERIFY_WITH_TIMEOUT(m_en->calendar->revision() != before, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(m_en->calendar->eventCount(), baselineCount + 1, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(labels().contains(title), 5000);
    QCOMPARE(labels().count(title), 1); // one occurrence, not one per reload
    QVERIFY(m_en->calendar->lastError().isEmpty());

    // The card is not one of the empty states any more: a visible list, no
    // sentence competing with it.
    QObject *list = m_en->child("agendaList");
    QObject *empty = m_en->child("agendaEmpty");
    QObject *error = m_en->child("agendaError");
    QVERIFY(list != nullptr);
    QVERIFY(empty != nullptr);
    QVERIFY(error != nullptr);
    QVERIFY(list->property("visible").toBool());
    QVERIFY(!empty->property("visible").toBool());
    QVERIFY(!error->property("visible").toBool());

    // Remove the event: the row disappears and later slots see KJ4's fixture.
    QVERIFY(writeBytes(m_fixturePath, original));
    QTRY_VERIFY_WITH_TIMEOUT(!labels().contains(title), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(m_en->calendar->eventCount(), baselineCount, 5000);
    QVERIFY(labels().contains(m_timedTitle));
    QCOMPARE(labels().count(QStringLiteral("Release day")), 1);
    QVERIFY(m_en->calendar->lastError().isEmpty());
    QCOMPARE(readBytes(m_fixturePath), original);
}

void TestKernel::agendaRowsAreReadOnlyAndScrollWhileHovered()
{
    // PLAN §4, Agenda card: rows are read-only and not tab stops. The list is the
    // one scrollable part of the card; it enters focus on hover only, so Tab never
    // reaches it and nothing in the card is a control.
    QObject *card = m_en->child("agendaCard");
    QVERIFY(card != nullptr);
    QObject *list = m_en->child("agendaList");
    QVERIFY(list != nullptr);

    QVERIFY2(!list->property("activeFocusOnTab").toBool(),
             "the agenda list is a tab stop");
    QVERIFY2(!list->property("keyNavigationEnabled").toBool(),
             "the agenda list selects rows with the keyboard");

    // No descendant of the card is a tab stop either: no buttons, no a11y entries.
    bool anyTabStop = false;
    std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        for (QQuickItem *kid : item->childItems()) {
            if (kid->property("activeFocusOnTab").toBool())
                anyTabStop = true;
            walk(kid);
        }
    };
    walk(qobject_cast<QQuickItem *>(card));
    QVERIFY2(!anyTabStop, "the agenda card contains a tab stop");

    QQuickItem *listItem = qobject_cast<QQuickItem *>(list);
    QVERIFY(listItem);
    QVERIFY(!listItem->hasActiveFocus());

    // A temporary second calendar file makes the list taller than the card, so the
    // arrow keys have somewhere to scroll. It is removed before the slot ends, so
    // the later steps still see KJ4's fixture.
    const QString burstPath =
        QFileInfo(m_fixturePath).absolutePath() + QStringLiteral("/kernel-burst.ics");
    const QDate tomorrow = QDate::currentDate().addDays(1);
    QByteArray burst("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                     "PRODID:-//Meez//Kernel burst//EN\r\n");
    for (int index = 0; index < 40; ++index) {
        burst += "BEGIN:VEVENT\r\nUID:kernel-burst-" + QByteArray::number(index) + "\r\n"
                 "DTSTAMP:20260101T000000Z\r\n";
        burst += "DTSTART:" + icsDateTime(tomorrow, QTime(12, 0).addSecs(index * 60)).toUtf8()
                 + "\r\n";
        burst += "DTEND:" + icsDateTime(tomorrow, QTime(12, 15).addSecs(index * 60)).toUtf8()
                 + "\r\n";
        burst += "SUMMARY:Burst " + QByteArray::number(index) + "\r\nEND:VEVENT\r\n";
    }
    burst += "END:VCALENDAR\r\n";
    QVERIFY(writeBytes(burstPath, burst));
    QTRY_VERIFY_WITH_TIMEOUT(card->property("rows").toList().size() > 20, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(listItem->property("contentHeight").toReal()
                                 > listItem->height(), 5000);

    // Hover is the only way in: the pointer over the list focuses it and the
    // arrows scroll it. Nothing becomes selected or tab-reachable.
    const QPointF centre =
        listItem->mapToScene(QPointF(listItem->width() / 2.0, listItem->height() / 2.0));
    QTest::mouseMove(m_en->window, centre.toPoint());
    QTRY_VERIFY_WITH_TIMEOUT(listItem->hasActiveFocus(), 2000);
    QCOMPARE(listItem->property("contentY").toReal(), qreal(0));
    QTest::keyClick(m_en->window, Qt::Key_Down);
    QTRY_VERIFY(listItem->property("contentY").toReal() > 0.0);
    QTest::keyClick(m_en->window, Qt::Key_Up);
    QTRY_COMPARE(listItem->property("contentY").toReal(), qreal(0));

    // Leaving the list gives the keyboard back: the arrows do nothing again.
    QTest::mouseMove(m_en->window, QPoint(1, 1));
    QTRY_VERIFY_WITH_TIMEOUT(!listItem->hasActiveFocus(), 2000);
    QTest::keyClick(m_en->window, Qt::Key_Down);
    QCOMPARE(listItem->property("contentY").toReal(), qreal(0));

    // Back over the list: the wheel scrolls the same list, still with no tab stop
    // and nothing selected. The flick is animated, so only its direction is
    // asserted here.
    QTest::mouseMove(m_en->window, centre.toPoint());
    QTRY_VERIFY_WITH_TIMEOUT(listItem->hasActiveFocus(), 2000);
    QWheelEvent wheel(centre, m_en->window->mapToGlobal(centre.toPoint()), QPoint(),
                      QPoint(0, -120), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(m_en->window, &wheel);
    QTRY_VERIFY(listItem->property("contentY").toReal() > 0.0);

    QVERIFY(QFile::remove(burstPath));
    QTRY_VERIFY_WITH_TIMEOUT(card->property("rows").toList().size() < 20, 5000);
    QVERIFY(m_en->calendar->lastError().isEmpty());
    QVERIFY(rowLabels(card->property("rows").toList()).contains(m_timedTitle));
}

void TestKernel::m3Kj5RemovedNoteSurvivesAndTheNextIdIsFresh()
{
    // KJ5: removing the card deletes nothing; adding Notes again makes a second,
    // empty file and never reopens the first note.
    const QString oldId = m_notesId;
    QVERIFY(!oldId.isEmpty());
    const QString oldPath = m_en->notes->pathFor(oldId);
    const QByteArray before = readBytes(oldPath);
    QCOMPARE(before, m_notesMarkdown.toUtf8());

    int notesIndex = -1;
    for (int i = 0; i < m_en->board->rowCount(); ++i) {
        if (m_en->board->widgetAt(i).value(QStringLiteral("type")).toString()
            == QLatin1String("notes")) {
            notesIndex = i;
            break;
        }
    }
    QVERIFY(notesIndex >= 0);
    QVERIFY(m_en->board->removeWidget(notesIndex));

    // Removing a card deletes nothing (R12).
    QVERIFY(QFileInfo::exists(oldPath));
    QCOMPARE(readBytes(oldPath), before);
    QCOMPARE(m_en->notes->read(oldId), m_notesMarkdown);

    // The persisted layout must not regenerate the removed id on a reload.
    m_en->config->setLayouts(m_en->board->layouts());
    QVERIFY(m_en->config->save());
    BoardModel reloaded;
    reloaded.setLayouts(m_en->config->layouts());
    for (int i = 0; i < reloaded.rowCount(); ++i)
        QVERIFY(reloaded.widgetAt(i).value(QStringLiteral("id")).toString() != oldId);

    // Add Notes again: a second, empty file, and the first note stays readable.
    const int index = m_en->board->addWidget(QStringLiteral("notes"));
    QVERIFY(index >= 0);
    const QString newId = m_en->board->widgetAt(index).value(QStringLiteral("id")).toString();
    QVERIFY(newId != oldId);
    const QString newPath = m_en->notes->pathFor(newId);
    QTRY_VERIFY(QFileInfo::exists(newPath));
    QCOMPARE(m_en->notes->read(newId), QString());
    QVERIFY(newPath != oldPath);
    QCOMPARE(readBytes(oldPath), before);
    QCOMPARE(m_en->notes->read(oldId), m_notesMarkdown);

    QObject *card = nullptr;
    QTRY_VERIFY((card = m_en->child("notesCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), newId);
    QCOMPARE(m_en->children("notesCard").size(), 1);
}

void TestKernel::editorRecreatesADeletedNote()
{
    // PLAN section 4, Note editor: "Save recreates a file that disappeared." A
    // clean draft is not dirty, so Save must be enabled by the missing file
    // itself, and saving must restore the original bytes.
    QObject *card = m_en->child("notesCard");
    QVERIFY(card != nullptr);
    const QString id = card->property("widgetId").toString();
    QVERIFY(!id.isEmpty());

    const QString markdown = QStringLiteral("# Kept\n\n- [ ] still here");
    QVERIFY(m_en->notes->write(id, markdown));
    const QString path = m_en->notes->pathFor(id);
    QCOMPARE(readBytes(path), markdown.toUtf8());
    QTest::qWait(200); // the library's own write is never an external change

    QObject *board = m_en->child("board");
    QVERIFY(board != nullptr);
    QVERIFY(QMetaObject::invokeMethod(board, "openNoteEditor", Q_ARG(QVariant, id)));

    QObject *editor = nullptr;
    QTRY_VERIFY((editor = m_en->child("noteEditor")) != nullptr);
    QTRY_COMPARE(editor->property("original").toString(), markdown);
    QVERIFY(!editor->property("dirty").toBool());
    QVERIFY(!editor->property("fileMissing").toBool());

    QObject *save = nullptr;
    QTRY_VERIFY((save = m_en->child("noteEditorSave")) != nullptr);
    QVERIFY2(!save->property("enabled").toBool(), "Save is enabled on a clean, present note");

    // The file vanishes while the editor is open. The draft is untouched and
    // still clean, but Save now has one job: put the file back.
    QVERIFY(QFile::remove(path));
    QTRY_VERIFY(editor->property("fileMissing").toBool());
    QTRY_VERIFY(editor->property("externalChange").toBool());
    QVERIFY2(!editor->property("dirty").toBool(), "deleting the file changed the draft");
    QVERIFY2(save->property("enabled").toBool(), "Save stayed disabled for a missing file");

    QObject *notice = nullptr;
    QTRY_VERIFY((notice = m_en->child("noteEditorExternalChange")) != nullptr);
    QVERIFY(notice->property("visible").toBool());

    QVERIFY(QMetaObject::invokeMethod(editor, "save"));
    QTRY_VERIFY(m_en->child("noteEditor") == nullptr);

    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(readBytes(path), markdown.toUtf8());
    QCOMPARE(m_en->notes->read(id), markdown);
}

void TestKernel::agendaEmptyStatesAreDistinct()
{
    // R9: "nothing in the calendar" and "nothing in this window" are different
    // sentences, and an unreadable path is an error, not an empty agenda. This
    // needs an empty calendar, so it builds its own harness while KJ4's fixture is
    // out of the way and puts the fixture back before the slot ends.
    const QString directory = QFileInfo(m_fixturePath).absolutePath();
    const QByteArray fixture = readBytes(m_fixturePath);
    QVERIFY(!fixture.isEmpty());
    QVERIFY(QFile::remove(m_fixturePath));

    {
        Harness empty(QStringLiteral("en"));
        QVERIFY(empty.load());

        QObject *card = nullptr;
        QTRY_VERIFY((card = empty.child("agendaCard")) != nullptr);
        QObject *emptyText = empty.child("agendaEmpty");
        QObject *errorText = empty.child("agendaError");
        QObject *list = empty.child("agendaList");
        QVERIFY(emptyText != nullptr);
        QVERIFY(errorText != nullptr);
        QVERIFY(list != nullptr);

        // 1. No calendar events at all.
        QCOMPARE(empty.calendar->eventCount(), 0);
        QTRY_VERIFY(emptyText->property("visible").toBool());
        QCOMPARE(emptyText->property("text").toString(),
                 QStringLiteral("No calendar events yet."));
        QVERIFY(!errorText->property("visible").toBool());
        QVERIFY(!list->property("visible").toBool());
        QVERIFY(card->property("rows").toList().isEmpty());
        QCOMPARE(card->property("eventCount").toInt(), 0);

        // 2. An unreadable file is an error and never the empty sentence at the
        // same time; the count and the labels agree with the zero rows.
        const QString brokenPath = directory + QStringLiteral("/kernel-broken.ics");
        QVERIFY(writeBytes(brokenPath,
                           QByteArray("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VEVENT\r\n"
                                      "UID:broken-uid\r\nSUMMARY:Unterminated\r\n")));
        QTRY_VERIFY_WITH_TIMEOUT(!empty.calendar->lastError().isEmpty(), 5000);
        QTRY_VERIFY(errorText->property("visible").toBool());
        QVERIFY(errorText->property("text").toString().contains(
            QStringLiteral("kernel-broken.ics")));
        QVERIFY2(!emptyText->property("visible").toBool(),
                 "an error and an empty sentence are shown at once");
        QVERIFY(!list->property("visible").toBool());
        QCOMPARE(card->property("eventCount").toInt(), 0);
        QCOMPARE(empty.calendar->eventCount(), 0);

        QVERIFY(QFile::remove(brokenPath));
        QTRY_VERIFY_WITH_TIMEOUT(empty.calendar->lastError().isEmpty(), 5000);
        QTRY_VERIFY(!errorText->property("visible").toBool());
        QTRY_VERIFY(emptyText->property("visible").toBool());

        // 3. A calendar with events, none inside the seven-day window: the other
        // sentence, still not an error.
        const QDate far = QDate::currentDate().addDays(20);
        const QString late =
            QStringLiteral("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                           "PRODID:-//Meez//Kernel late//EN\r\n"
                           "BEGIN:VEVENT\r\nUID:kernel-late\r\n"
                           "DTSTAMP:20260101T000000Z\r\n"
                           "DTSTART:%1\r\nDTEND:%2\r\nSUMMARY:Later on\r\n"
                           "END:VEVENT\r\nEND:VCALENDAR\r\n")
                .arg(icsDateTime(far, QTime(9, 0)), icsDateTime(far, QTime(10, 0)));
        const QString latePath = directory + QStringLiteral("/kernel-late.ics");
        QVERIFY(writeBytes(latePath, late.toUtf8()));
        QTRY_COMPARE_WITH_TIMEOUT(empty.calendar->eventCount(), 1, 5000);
        QTRY_COMPARE(emptyText->property("text").toString(),
                     QStringLiteral("Nothing coming up in the next days."));
        QVERIFY(emptyText->property("visible").toBool());
        QVERIFY(!errorText->property("visible").toBool());
        QVERIFY(card->property("rows").toList().isEmpty());
        QCOMPARE(card->property("eventCount").toInt(), 0);
        QVERIFY(QFile::remove(latePath));
    }

    // KJ4's fixture returns before the journey continues.
    QVERIFY(writeBytes(m_fixturePath, fixture));
    QTRY_COMPARE_WITH_TIMEOUT(m_en->calendar->eventCount(), 4, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_en->calendar->lastError().isEmpty(), 5000);
}

void TestKernel::calendarCardRendersTheMonth()
{
    // R10: a 42-cell month with the locale's label, one today marker and event
    // dots. The board is full, so the Notes card steps aside; its file stays on
    // disk (KJ5 already proved that, and this slot only needs the space).
    const int notesIndex = indexOfWidgetType(m_en->board.get(), QStringLiteral("notes"));
    QVERIFY(notesIndex >= 0);
    QVERIFY(m_en->board->removeWidget(notesIndex));

    // R12's baseline: the fixture digest is taken before the card exists.
    m_calendarDigest = fileDigest(m_fixturePath);
    QVERIFY(!m_calendarDigest.isEmpty());

    const int index = m_en->board->addWidget(QStringLiteral("calendar"));
    QVERIFY(index >= 0);

    QObject *card = nullptr;
    QTRY_VERIFY((card = m_en->child("calendarCard")) != nullptr);

    // Exactly the service's cells are instantiated: 42, always six weeks.
    QTRY_COMPARE(m_en->children("calendarDayCell").size(), 42);
    const QVariantList cells = card->property("cells").toList();
    QCOMPARE(cells.size(), 42);
    const int inMonth = inMonthCellCount(cells);
    QVERIFY2(inMonth >= 28 && inMonth <= 31, qPrintable(QString::number(inMonth)));

    // Only in-month days show a number; the out-of-month cells stay blank but
    // still exist, so the grid never reflows.
    const QList<QObject *> numbers = m_en->children("calendarDayNumber");
    QCOMPARE(numbers.size(), 42);
    int visibleNumbers = 0;
    for (QObject *number : numbers) {
        if (number->property("visible").toBool())
            ++visibleNumbers;
    }
    QCOMPARE(visibleNumbers, inMonth);

    // The label is Locale's month label for the card's own anchor.
    QObject *label = m_en->child("calendarMonthLabel");
    QVERIFY(label);
    const QString anchor = card->property("anchorIso").toString();
    QCOMPARE(anchor, m_en->locale->todayIso());
    QCOMPARE(label->property("text").toString(),
             m_en->locale->monthLabel(anchor, QStringLiteral("gregorian")));
    QVERIFY(!label->property("text").toString().isEmpty());

    // Today is marked once, and only by Locale's date.
    int todayCells = 0;
    for (const QVariant &value : cells) {
        if (value.toMap().value(QStringLiteral("isToday")).toBool())
            ++todayCells;
    }
    QCOMPARE(todayCells, 1);

    // The navigation buttons are live tab stops with names. tst_a11y owns the
    // Accessible.role source check; this is the real widget.
    for (const char *name : {"calendarPrevButton", "calendarTodayButton",
                             "calendarNextButton"}) {
        QObject *button = m_en->child(name);
        QVERIFY2(button != nullptr, name);
        QVERIFY2(button->property("activeFocusOnTab").toBool(), name);
        QVERIFY2(!button->property("accessibleName").toString().isEmpty(), name);
    }

    // The card has no write path: the only states are read-only rows.
    QObject *errorText = m_en->child("calendarError");
    QObject *emptyText = m_en->child("calendarEmpty");
    QVERIFY(errorText != nullptr);
    QVERIFY(emptyText != nullptr);
    QVERIFY(!errorText->property("visible").toBool());
}

void TestKernel::calendarNavigationMovesBothSystems()
{
    QObject *card = m_en->child("calendarCard");
    QObject *label = m_en->child("calendarMonthLabel");
    QObject *prev = m_en->child("calendarPrevButton");
    QObject *next = m_en->child("calendarNextButton");
    QObject *todayButton = m_en->child("calendarTodayButton");
    QVERIFY(card != nullptr);
    QVERIFY(label != nullptr);
    QVERIFY(prev != nullptr);
    QVERIFY(next != nullptr);
    QVERIFY(todayButton != nullptr);

    const auto inMonthCount = [card]() {
        return inMonthCellCount(card->property("cells").toList());
    };

    // Pin the month so the assertions hold on whatever day the suite runs.
    card->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    card->setProperty("selectedIso", QStringLiteral("2026-12-22"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));
    QCOMPARE(inMonthCount(), 31);

    // Next: January 2027, across the Gregorian year boundary. The label and the
    // day numbers change, and the selection keeps its day number.
    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("January 2027"));
    QCOMPARE(card->property("anchorIso").toString(), QStringLiteral("2027-01-01"));
    QCOMPARE(inMonthCount(), 31);
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2027-01-22"));

    // Back to December, and back again to November: no day is skipped.
    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-22"));
    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("November 2026"));
    QCOMPARE(inMonthCount(), 30);

    // A 31st clamps to the last day of a shorter month: the card never mints a
    // date the service would refuse.
    card->setProperty("anchorIso", QStringLiteral("2027-01-15"));
    card->setProperty("selectedIso", QStringLiteral("2027-01-31"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("January 2027"));
    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("February 2027"));
    QCOMPARE(inMonthCount(), 28);
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2027-02-28"));

    // Jalali through the card's own setting. `auto` resolved to Gregorian for en;
    // this is the explicit choice from the generated form.
    const int index = indexOfWidgetType(m_en->board.get(), QStringLiteral("calendar"));
    QVERIFY(index >= 0);
    QVERIFY(m_en->board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("system"), QStringLiteral("jalali")}}));
    QTRY_COMPARE(card->property("system").toString(), QStringLiteral("jalali"));

    card->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    card->setProperty("selectedIso", QStringLiteral("2026-12-22"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Dey 1405"));
    QCOMPARE(inMonthCount(), 30);

    // Bahman 1405 starts on 2027-01-21; the 1st of Dey selects the 1st of Bahman.
    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Bahman 1405"));
    QCOMPARE(card->property("anchorIso").toString(), QStringLiteral("2027-01-21"));
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2027-01-21"));

    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Dey 1405"));
    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Azar 1405"));
    QCOMPARE(inMonthCount(), 30);

    // A Jalali year boundary: Esfand 1404 has 29 days, Farvardin 1405 has 31.
    card->setProperty("anchorIso", QStringLiteral("2026-02-20"));
    card->setProperty("selectedIso", QStringLiteral("2026-02-20"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Esfand 1404"));
    QCOMPARE(inMonthCount(), 29);
    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Farvardin 1405"));
    QCOMPARE(card->property("anchorIso").toString(), QStringLiteral("2026-03-21"));
    QCOMPARE(inMonthCount(), 31);
    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("Esfand 1404"));
    QCOMPARE(inMonthCount(), 29);

    // Today brings the month and the selection back to Locale's date.
    QVERIFY(QMetaObject::invokeMethod(todayButton, "tapped"));
    const QString todayIso = m_en->locale->todayIso();
    QTRY_COMPARE(card->property("anchorIso").toString(), todayIso);
    QCOMPARE(card->property("selectedIso").toString(), todayIso);
    QTRY_COMPARE(label->property("text").toString(),
                 m_en->locale->monthLabel(todayIso, QStringLiteral("jalali")));
}

void TestKernel::calendarSelectedDayShowsThreeTitles()
{
    QObject *card = m_en->child("calendarCard");
    QVERIFY(card != nullptr);

    const int index = indexOfWidgetType(m_en->board.get(), QStringLiteral("calendar"));
    QVERIFY(index >= 0);
    QVERIFY(m_en->board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("system"), QStringLiteral("auto")}}));
    QTRY_COMPARE(card->property("system").toString(), QStringLiteral("gregorian"));

    // KJ4's fixture: today is one all-day event and one 18:00 timed event. The
    // footer shows both, all-day first, and the timed row carries the 24-hour time.
    const QString todayIso = m_en->locale->todayIso();
    card->setProperty("anchorIso", todayIso);
    card->setProperty("selectedIso", todayIso);
    QTRY_COMPARE(card->property("footerRows").toList().size(), 2);
    const QVariantList rows = card->property("footerRows").toList();
    QCOMPARE(rows.at(0).toMap().value(QStringLiteral("label")).toString(),
             QStringLiteral("Release day"));
    QCOMPARE(rows.at(0).toMap().value(QStringLiteral("time")).toString(), QString());
    QCOMPARE(rows.at(1).toMap().value(QStringLiteral("label")).toString(),
             QStringLiteral("Standup"));
    QCOMPARE(rows.at(1).toMap().value(QStringLiteral("time")).toString(),
             QStringLiteral("18:00"));
    QCOMPARE(card->property("moreCount").toInt(), 0);
    QCOMPARE(m_en->children("calendarFooterRow").size(), 2);
    QObject *more = m_en->child("calendarMore");
    QVERIFY(more != nullptr);
    QVERIFY(!more->property("visible").toBool());

    // Selecting a day with no events empties the footer: no stale titles.
    const QString quietIso = QDate::currentDate().addDays(2).toString(Qt::ISODate);
    QVERIFY(QMetaObject::invokeMethod(card, "selectDay", Q_ARG(QVariant, quietIso)));
    QTRY_VERIFY(card->property("footerRows").toList().isEmpty());
    QCOMPARE(m_en->children("calendarFooterRow").size(), 0);
    QVERIFY(!more->property("visible").toBool());

    // Four events on one day: three titles, then a muted "+N more" line. The
    // fixture is untouched; a scratch .ics next to it is added and removed.
    const QString extraPath = QFileInfo(m_fixturePath).absolutePath()
                              + QStringLiteral("/kernel-month-extra.ics");
    const QDate today = QDate::currentDate();
    QByteArray extra("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                     "PRODID:-//Meez//Kernel month//EN\r\n");
    for (const QTime &time : {QTime(19, 0), QTime(20, 0)}) {
        extra += "BEGIN:VEVENT\r\nUID:kernel-month-" + QByteArray::number(time.hour())
                 + "\r\nDTSTAMP:20260101T000000Z\r\n";
        extra += "DTSTART:" + icsDateTime(today, time).toUtf8() + "\r\n";
        extra += "DTEND:" + icsDateTime(today, time.addSecs(3600)).toUtf8() + "\r\n";
        extra += "SUMMARY:Extra " + QByteArray::number(time.hour())
                 + "\r\nEND:VEVENT\r\n";
    }
    extra += "END:VCALENDAR\r\n";
    QVERIFY(writeBytes(extraPath, extra));

    // Back on today: the two scratch events join the all-day and the 18:00 one, so
    // four titles become three rows and a "+1 more" line.
    card->setProperty("selectedIso", todayIso);
    QTRY_COMPARE_WITH_TIMEOUT(card->property("footerRows").toList().size(), 3, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(card->property("moreCount").toInt(), 1, 5000);
    QCOMPARE(m_en->children("calendarFooterRow").size(), 3);
    QTRY_VERIFY(more->property("visible").toBool());
    QCOMPARE(more->property("text").toString(), QStringLiteral("+1 more"));

    // Remove the scratch file: the card returns to KJ4's two titles.
    QVERIFY(QFile::remove(extraPath));
    QTRY_COMPARE_WITH_TIMEOUT(card->property("footerRows").toList().size(), 2, 5000);
    QTRY_VERIFY(!more->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(m_en->calendar->eventCount(), 4, 5000);
    QVERIFY(m_en->calendar->lastError().isEmpty());
}

void TestKernel::calendarCardLeavesCalendarFilesUntouched()
{
    // R12: the card has no write path. Adding it, navigating it and removing it
    // leaves every .ics byte-identical, and no hedge file appears next to it.
    QVERIFY(!m_calendarDigest.isEmpty());
    QCOMPARE(fileDigest(m_fixturePath), m_calendarDigest);

    QObject *card = m_en->child("calendarCard");
    QObject *prev = m_en->child("calendarPrevButton");
    QObject *next = m_en->child("calendarNextButton");
    QObject *todayButton = m_en->child("calendarTodayButton");
    QVERIFY(card != nullptr);
    QVERIFY(prev != nullptr);
    QVERIFY(next != nullptr);
    QVERIFY(todayButton != nullptr);

    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QVERIFY(QMetaObject::invokeMethod(next, "tapped"));
    QVERIFY(QMetaObject::invokeMethod(prev, "tapped"));
    QVERIFY(QMetaObject::invokeMethod(todayButton, "tapped"));
    QTest::qWait(200); // give the watcher every chance to act on a write
    QCOMPARE(fileDigest(m_fixturePath), m_calendarDigest);
    QVERIFY(m_en->calendar->lastError().isEmpty());

    const int index = indexOfWidgetType(m_en->board.get(), QStringLiteral("calendar"));
    QVERIFY(index >= 0);
    QVERIFY(m_en->board->removeWidget(index));
    QTRY_VERIFY(m_en->child("calendarCard") == nullptr);
    QCOMPARE(fileDigest(m_fixturePath), m_calendarDigest);
    QCOMPARE(m_en->calendar->eventCount(), 4);

    // The only .ics the card ever saw is the fixture; nothing was created.
    const QStringList entries = QDir(QFileInfo(m_fixturePath).absolutePath())
                                    .entryList({QStringLiteral("*.ics")}, QDir::Files,
                                               QDir::Name);
    QCOMPARE(entries, QStringList{QStringLiteral("kernel-fixture.ics")});
}

void TestKernel::m3Kj6PersianMirrorsAndRendersJalali()
{
    // KJ6: choose Persian, restart. Mirroring, Persian digits, the Jalali clock
    // with a Persian weekday, and Persian agenda labels.
    //
    // R12's KJ8 baseline is taken before the switch: every note and .ics that
    // exists now must be byte-identical after the English restart.
    m_notesDigest = treeDigest(m_en->notes->directory());
    m_calendarTreeDigest = treeDigest(QFileInfo(m_fixturePath).absolutePath());
    QVERIFY(!m_notesDigest.isEmpty());
    QVERIFY(!m_calendarTreeDigest.isEmpty());

    // An unknown language is refused without changing the stored value.
    QVERIFY(!m_en->config->setLocale(QStringLiteral("de")));
    QCOMPARE(m_en->config->locale(), QStringLiteral("en"));

    // The switch is persisted and applies on restart: this is a fresh engine.
    QVERIFY(m_en->config->setLocale(QStringLiteral("fa")));
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());

    QCOMPARE(fa.locale->code(), QStringLiteral("fa"));
    QVERIFY(fa.locale->rtl());

    // R3: the picker the user opens reads the same catalogue, in Persian, and the
    // generated settings form shows Persian labels. Nothing was re-created by hand.
    const QStringList expectedPicker{
        QStringLiteral("\u0633\u0627\u0639\u062A"),          // ساعت
        QStringLiteral("\u06A9\u0627\u0631\u0647\u0627"),     // کارها
        QStringLiteral("\u0645\u06CC\u0627\u0646\u0628\u0631\u0647\u0627"), // میانبرها
        // راه‌انداز برنامه
        QStringLiteral("\u0631\u0627\u0647\u200C\u0627\u0646\u062F\u0627\u0632 "
                       "\u0628\u0631\u0646\u0627\u0645\u0647"),
        QStringLiteral("\u06CC\u0627\u062F\u062F\u0627\u0634\u062A"), // یادداشت
        QStringLiteral("\u062A\u0642\u0648\u06CC\u0645"),     // تقویم
        QStringLiteral("\u0628\u0631\u0646\u0627\u0645\u0647"), // برنامه
        QStringLiteral("\u0622\u0628\u0648\u0647\u0648\u0627"), // آب‌وهوا
        QStringLiteral("\u0641\u0631\u0645\u0627\u0646"),     // فرمان
    };
    QStringList pickerNames;
    for (const QVariant &entry : fa.board->catalog())
        pickerNames.append(entry.toMap().value(QStringLiteral("name")).toString());
    QCOMPARE(pickerNames, expectedPicker);

    const int clockIndex = indexOfWidgetType(fa.board.get(), QStringLiteral("clock"));
    QVERIFY(clockIndex >= 0);
    const QVariantList fields = fa.board->settingsFields(clockIndex);
    QVERIFY(!fields.isEmpty());
    QString formatLabel;
    for (const QVariant &field : fields) {
        if (field.toMap().value(QStringLiteral("key")).toString() == QLatin1String("format"))
            formatLabel = field.toMap().value(QStringLiteral("title")).toString();
    }
    // «قالب زمان»
    QCOMPARE(formatLabel, QStringLiteral("\u0642\u0627\u0644\u0628 \u0632\u0645\u0627\u0646"));

    // R2: the language button names the other language in its own script.
    QObject *languageButton = nullptr;
    QTRY_VERIFY((languageButton = fa.child("languageButton")) != nullptr);
    QCOMPARE(languageButton->property("label").toString(),
             QStringLiteral("\u0627\u0646\u06AF\u0644\u06CC\u0633\u06CC")); // انگلیسی

    // R5's basic mirror: the logical grid flips once, and the board root itself
    // is not mirrored (that is why `mirrored` lives on GridGeometry).
    QVERIFY(fa.grid->mirrored());

    // R4: 2026-12-22 is 1405-10-01; the weekday, the day and the month are
    // pinned, so a wrong 1405 date cannot pass on the year alone. Saturday starts
    // the week (Qt day number 6).
    QCOMPARE(fa.locale->firstDayOfWeek(), 6);
    const QString jalali = fa.locale->dateLabel(QStringLiteral("2026-12-22"),
                                                QStringLiteral("jalali"));
    // سه‌شنبه
    QVERIFY2(jalali.contains(QStringLiteral("\u0633\u0647\u200C\u0634\u0646\u0628\u0647")),
             qPrintable(jalali));
    // ۱ دی ۱۴۰۵
    QVERIFY2(jalali.contains(QStringLiteral("\u06F1 \u062F\u06CC \u06F1\u06F4\u06F0\u06F5")),
             qPrintable(jalali));
    QVERIFY2(containsPersian(fa.locale->weekdayLabel(QStringLiteral("2026-12-22"),
                                                     QStringLiteral("jalali"))),
             qPrintable(fa.locale->weekdayLabel(QStringLiteral("2026-12-22"),
                                                QStringLiteral("jalali"))));
    QCOMPARE(fa.locale->calendarSystem(), QStringLiteral("jalali"));

    // A date-only value has no time to show: the agenda's all-day rows must not
    // read 00:00 (R9). A real midnight still formats as one.
    QCOMPARE(fa.locale->timeLabel(QStringLiteral("2026-12-22")), QString());
    QCOMPARE(fa.locale->timeLabel(QStringLiteral("2026-12-22T00:00:00")),
             QStringLiteral("\u06F0\u06F0:\u06F0\u06F0"));

    // The clock card formats through this service, so the Jalali line carries a
    // Persian weekday and Persian digits in fa (the M1 gap docs/10 records).
    const QString clockLine = fa.clock->dateText(QStringLiteral("jalali"));
    QVERIFY2(containsPersian(clockLine), qPrintable(clockLine));
    QVERIFY2(clockLine.contains(QStringLiteral("\u06F1\u06F4\u06F0\u06F5")),
             qPrintable(clockLine));

    // The persisted layout already holds the Agenda card, so a restart shows the
    // same board. Labels and digits follow the locale; times stay 24-hour.
    QCOMPARE(fa.config->locale(), QStringLiteral("fa"));

    QObject *card = nullptr;
    QTRY_VERIFY((card = fa.child("agendaCard")) != nullptr);

    QVariantList rows;
    QTRY_VERIFY(!(rows = card->property("rows").toList()).isEmpty());
    bool sawPersianDay = false;
    bool sawPersianTime = false;
    for (const QVariant &value : rows) {
        const QVariantMap row = value.toMap();
        if (row.value(QStringLiteral("kind")).toString() == QLatin1String("day"))
            sawPersianDay = sawPersianDay || containsPersian(row.value(QStringLiteral("label")).toString());
        if (row.value(QStringLiteral("kind")).toString() == QLatin1String("event"))
            sawPersianTime = sawPersianTime
                             || row.value(QStringLiteral("time")).toString().contains(
                                 QStringLiteral("\u06F0\u06F9"));
    }
    QVERIFY(sawPersianDay);
    QVERIFY(sawPersianTime);

    // R10's Persian half: the month card, whose stored `system` is `auto`, follows
    // Locale to Jalali and speaks Persian. The agenda card above is done, so its
    // space is reused; nothing on disk is touched.
    const int agendaIndex = indexOfWidgetType(fa.board.get(), QStringLiteral("agenda"));
    QVERIFY(agendaIndex >= 0);
    QVERIFY(fa.board->removeWidget(agendaIndex));

    const int calendarIndex = fa.board->addWidget(QStringLiteral("calendar"));
    QVERIFY(calendarIndex >= 0);

    QObject *monthCard = nullptr;
    QTRY_VERIFY((monthCard = fa.child("calendarCard")) != nullptr);
    QCOMPARE(monthCard->property("system").toString(), QStringLiteral("jalali"));

    QObject *monthLabel = fa.child("calendarMonthLabel");
    QObject *monthNext = fa.child("calendarNextButton");
    QObject *monthPrev = fa.child("calendarPrevButton");
    QVERIFY(monthLabel != nullptr);
    QVERIFY(monthNext != nullptr);
    QVERIFY(monthPrev != nullptr);

    // 2026-12-22 is دی ۱۴۰۵ (R4): the label is Locale's, in Persian, and December's
    // Gregorian name must never appear on this card.
    monthCard->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    monthCard->setProperty("selectedIso", QStringLiteral("2026-12-22"));
    QTRY_COMPARE(monthLabel->property("text").toString(),
                 fa.locale->monthLabel(QStringLiteral("2026-12-22"),
                                       QStringLiteral("jalali")));
    QVERIFY2(containsPersian(monthLabel->property("text").toString()),
             qPrintable(monthLabel->property("text").toString()));
    QVERIFY2(!monthLabel->property("text").toString().contains(QStringLiteral("December")),
             qPrintable(monthLabel->property("text").toString()));
    QCOMPARE(inMonthCellCount(monthCard->property("cells").toList()), 30);

    // The day numbers use Persian digits, so 1 reads ۱ and not 1.
    const QList<QObject *> numbers = fa.children("calendarDayNumber");
    QCOMPARE(numbers.size(), 42);
    bool sawPersianNumber = false;
    for (QObject *number : numbers) {
        if (!number->property("visible").toBool())
            continue;
        const QString text = number->property("text").toString();
        QVERIFY2(!text.isEmpty(), "an in-month cell rendered no number");
        // Persian digits live in U+06F0..U+06F9; a Latin digit here is a regression.
        for (const QChar character : text) {
            const ushort value = character.unicode();
            if (character.isDigit())
                QVERIFY2(value >= 0x06F0 && value <= 0x06F9, qPrintable(text));
        }
        if (text.contains(QStringLiteral("\u06F1")))
            sawPersianNumber = true;
    }
    QVERIFY(sawPersianNumber);

    // دی ۱۴۰۵ -> بهمن ۱۴۰۵: the month advances in Jalali, and the selection keeps
    // its day number (the 1st), landing on 2027-01-21.
    QVERIFY(QMetaObject::invokeMethod(monthNext, "tapped"));
    QTRY_COMPARE(monthLabel->property("text").toString(),
                 fa.locale->monthLabel(QStringLiteral("2027-01-21"),
                                       QStringLiteral("jalali")));
    QVERIFY2(containsPersian(monthLabel->property("text").toString()),
             qPrintable(monthLabel->property("text").toString()));
    QCOMPARE(monthCard->property("selectedIso").toString(), QStringLiteral("2027-01-21"));
    QCOMPARE(inMonthCellCount(monthCard->property("cells").toList()), 30);

    QVERIFY(QMetaObject::invokeMethod(monthPrev, "tapped"));
    QTRY_COMPARE(monthLabel->property("text").toString(),
                 fa.locale->monthLabel(QStringLiteral("2026-12-22"),
                                       QStringLiteral("jalali")));
    QCOMPARE(monthCard->property("selectedIso").toString(), QStringLiteral("2026-12-22"));

    // R9/R3: the empty sentence on an empty calendar is Persian too. The fixture
    // steps aside for one harness and comes back byte-identical (R12).
    const QByteArray fixture = readBytes(m_fixturePath);
    QVERIFY(!fixture.isEmpty());
    QVERIFY(QFile::remove(m_fixturePath));
    {
        Harness emptyFa(QStringLiteral("fa"));
        QVERIFY(emptyFa.load());

        QObject *emptyText = nullptr;
        QTRY_VERIFY((emptyText = emptyFa.child("agendaEmpty")) != nullptr);
        QTRY_VERIFY(emptyText->property("visible").toBool());
        // «هنوز رویدادی در تقویم نیست.»
        const QString expectedEmpty =
            QStringLiteral("\u0647\u0646\u0648\u0632 \u0631\u0648\u06CC\u062F\u0627\u062F\u06CC "
                           "\u062F\u0631 \u062A\u0642\u0648\u06CC\u0645 \u0646\u06CC\u0633\u062A.");
        QCOMPARE(emptyText->property("text").toString(), expectedEmpty);
    }
    QVERIFY(writeBytes(m_fixturePath, fixture));
    QCOMPARE(readBytes(m_fixturePath), fixture);

    // R2/KJ8: dropping the translator returns the exact English strings, so the
    // Persian pass changed no source text. The catalogue rebuilds, not just the
    // already-rendered labels.
    fa.dropTranslator();
    QCOMPARE(QCoreApplication::translate("Board", "Add widget"), QStringLiteral("Add widget"));
    QCOMPARE(QCoreApplication::translate("AgendaCard", "No calendar events yet."),
             QStringLiteral("No calendar events yet."));
    QCOMPARE(WidgetCatalog::find(QStringLiteral("notes"))->name, QStringLiteral("Notes"));
    const SettingsSchema *agendaSchema = WidgetCatalog::schemaFor(QStringLiteral("agenda"));
    QVERIFY(agendaSchema != nullptr);
    const SettingsField *daysField = agendaSchema->field(QStringLiteral("days"));
    QVERIFY(daysField != nullptr);
    QCOMPARE(daysField->title, QStringLiteral("Days"));

    QGuiApplication::setLayoutDirection(Qt::LeftToRight);
}

void TestKernel::persianMirrorsContentsOnce()
{
    QVERIFY(m_en->config->setLocale(QStringLiteral("fa")));
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());

    // R5: one mirroring owner. The process direction stays LTR, GridGeometry
    // mirrors the columns and each surface mirrors itself.
    QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
    QVERIFY(fa.grid->mirrored());

    QQuickItem *board = qobject_cast<QQuickItem *>(fa.child("board"));
    QVERIFY(board != nullptr);
    // The board root is never mirrored, so a card's contents cannot flip twice
    // through its parent.
    QVERIFY(!layoutMirroringEnabled(board));

    // A deterministic board: the four cards whose inline-start controls are
    // asserted below. Adding Notes creates its file through Board.qml and the
    // card is removed with that file before the slot ends, so the R12 note tree
    // KJ8 compares is left exactly as it was. The agenda is read-only.
    while (fa.board->rowCount() > 0)
        QVERIFY(fa.board->removeWidget(0));
    fa.todo->add(QStringLiteral("mirror check"));
    QVERIFY(fa.board->addWidget(QStringLiteral("todo")) >= 0);
    QVERIFY(fa.board->addWidget(QStringLiteral("calendar")) >= 0);
    const int mirrorNotesIndex = fa.board->addWidget(QStringLiteral("notes"));
    QVERIFY(mirrorNotesIndex >= 0);
    const QString mirrorNoteId =
        fa.board->widgetAt(mirrorNotesIndex).value(QStringLiteral("id")).toString();
    QVERIFY(!mirrorNoteId.isEmpty());
    const QString mirrorNotePath = fa.notes->pathFor(mirrorNoteId);
    QTRY_VERIFY(QFileInfo::exists(mirrorNotePath));
    QVERIFY(fa.board->addWidget(QStringLiteral("agenda")) >= 0);

    QObject *todoCard = nullptr;
    QTRY_VERIFY((todoCard = fa.child("todoCard")) != nullptr);
    QVERIFY(layoutMirroringEnabled(qobject_cast<QQuickItem *>(todoCard)));

    // The resize handle is inline-end: the bottom-left corner in fa.
    QQuickItem *todoDelegate = delegateOf(qobject_cast<QQuickItem *>(todoCard));
    QVERIFY(todoDelegate != nullptr);
    QQuickItem *todoHandle = findByObjectName(todoDelegate, "resizeHandle");
    QVERIFY(todoHandle != nullptr);
    QTRY_VERIFY(qAbs(todoHandle->x() - 8.0) < 1.0);
    QVERIFY(todoHandle->x() + todoHandle->width() < todoDelegate->width() / 2.0);

    // The todo checkbox is inline-start: the right in fa, moved once and not
    // flipped back by a second mirror.
    QObject *check = nullptr;
    QTRY_VERIFY((check = fa.child("todoCheck")) != nullptr);
    QQuickItem *checkItem = qobject_cast<QQuickItem *>(check);
    QVERIFY(checkItem->parentItem() != nullptr);
    QTRY_VERIFY(qAbs(checkItem->x() + checkItem->width()
                     - checkItem->parentItem()->width()) < 1.0);

    // The month navigation is inline-end: the left in fa.
    QObject *navRow = nullptr;
    QTRY_VERIFY((navRow = fa.child("calendarNavRow")) != nullptr);
    QQuickItem *navItem = qobject_cast<QQuickItem *>(navRow);
    QVERIFY(navItem->parentItem() != nullptr);
    QVERIFY(navItem->width() > 0);
    QTRY_VERIFY(qAbs(navItem->x()) < 1.0);

    QObject *monthCard = nullptr;
    QTRY_VERIFY((monthCard = fa.child("calendarCard")) != nullptr);
    QVERIFY(layoutMirroringEnabled(qobject_cast<QQuickItem *>(monthCard)));

    // A width-bound line of prose renders right-aligned through exactly one flip.
    // The card sets Text.AlignLeft, Qt mirrors it because the item is mirrored, and
    // a future second flip would read back as AlignLeft here.
    QObject *selectedDay = nullptr;
    QTRY_VERIFY((selectedDay = fa.child("calendarSelectedDay")) != nullptr);
    QQuickItem *selectedItem = qobject_cast<QQuickItem *>(selectedDay);
    QTRY_VERIFY(selectedItem->isVisible());
    QTRY_VERIFY(selectedItem->width() > 0);
    QTRY_COMPARE(effectiveTextAlignment(selectedItem), int(Qt::AlignRight));

    // The Notes card mirrors too: Edit is inline-end beside the title, so in fa
    // it moves to the card's left edge (inside the card's own padding), moved
    // once and not flipped back by a second mirror. The title keeps the inline
    // start, so its alignment reads back as AlignRight.
    QObject *notesCard = nullptr;
    QTRY_VERIFY((notesCard = fa.child("notesCard")) != nullptr);
    QVERIFY(layoutMirroringEnabled(qobject_cast<QQuickItem *>(notesCard)));
    QObject *editButton = nullptr;
    QTRY_VERIFY((editButton = fa.child("notesEditButton")) != nullptr);
    QQuickItem *editItem = qobject_cast<QQuickItem *>(editButton);
    QVERIFY(editItem->parentItem() != nullptr);
    QTRY_VERIFY(editItem->width() > 0);
    QTRY_VERIFY(qAbs(editItem->x()) < 1.0);
    QVERIFY(editItem->x() + editItem->width() < editItem->parentItem()->width() / 2.0);

    // And the title is the inline-start text: exactly one flip puts an explicit
    // AlignLeft at the right edge in fa, which a second mirror would cancel.
    QObject *notesTitle = nullptr;
    QTRY_VERIFY((notesTitle = fa.child("notesTitle")) != nullptr);
    QQuickItem *notesTitleItem = qobject_cast<QQuickItem *>(notesTitle);
    QTRY_VERIFY(notesTitleItem->width() > 0);
    QTRY_COMPARE(effectiveTextAlignment(notesTitleItem), int(Qt::AlignRight));

    // The Agenda card's header is anchored at the inline start: in fa the title
    // begins at the right edge of its header, with the count on the left.
    QObject *agendaCard = nullptr;
    QTRY_VERIFY((agendaCard = fa.child("agendaCard")) != nullptr);
    QVERIFY(layoutMirroringEnabled(qobject_cast<QQuickItem *>(agendaCard)));
    QObject *agendaTitle = nullptr;
    QTRY_VERIFY((agendaTitle = fa.child("agendaTitle")) != nullptr);
    QQuickItem *agendaTitleItem = qobject_cast<QQuickItem *>(agendaTitle);
    QVERIFY(agendaTitleItem->parentItem() != nullptr);
    QTRY_VERIFY(agendaTitleItem->width() > 0);
    QTRY_VERIFY(qAbs(agendaTitleItem->x() + agendaTitleItem->width()
                     - agendaTitleItem->parentItem()->width()) < 1.0);

    // The toolbar row mirrors its order: "Edit layout" sits at the right end, and
    // every button is still a tab stop with a name (a11y covers the latter).
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());
    QObject *toolbarRow = nullptr;
    QTRY_VERIFY((toolbarRow = fa.child("toolbarRow")) != nullptr);
    QQuickItem *rowItem = qobject_cast<QQuickItem *>(toolbarRow);
    QTRY_VERIFY(rowItem->childItems().size() >= 2);
    QTRY_VERIFY(rowItem->childItems().first()->x() > rowItem->childItems().last()->x());
    board->setProperty("editing", false);

    // R12: the scratch Notes card created one file. Remove the card and that file
    // so the note tree KJ8 digests is exactly the one this slot started with.
    const int scratchNotesIndex = indexOfWidgetType(fa.board.get(), QStringLiteral("notes"));
    QVERIFY(scratchNotesIndex >= 0);
    QVERIFY(fa.board->removeWidget(scratchNotesIndex));
    QVERIFY(QFile::remove(mirrorNotePath));

    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
    QTest::qWait(50);
}

void TestKernel::m3Kj8EnglishContentsSitAtTheInlineStart()
{
    // KJ8: switch back to English, restart. The board is LTR and English again,
    // KJ3's note and KJ4's events are unchanged, and nothing the Persian pass
    // touched is left behind.
    //
    // The switch the toolbar writes, then a fresh engine: the restart half.
    QVERIFY(m_en->config->setLocale(QStringLiteral("en")));
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    QCOMPARE(en.locale->code(), QStringLiteral("en"));
    QVERIFY(!en.locale->rtl());
    QCOMPARE(en.config->locale(), QStringLiteral("en"));

    // English strings come back through the same catalogue lookups the Persian
    // harness used.
    QCOMPARE(QCoreApplication::translate("Board", "Add widget"), QStringLiteral("Add widget"));
    QCOMPARE(QCoreApplication::translate("AgendaCard", "No calendar events yet."),
             QStringLiteral("No calendar events yet."));
    QCOMPARE(WidgetCatalog::find(QStringLiteral("notes"))->name, QStringLiteral("Notes"));
    QStringList catalogNames;
    for (const QVariant &entry : en.board->catalog())
        catalogNames.append(entry.toMap().value(QStringLiteral("name")).toString());
    QCOMPARE(catalogNames,
             (QStringList{QStringLiteral("Clock"), QStringLiteral("Todo"),
                          QStringLiteral("Shortcuts"),
                          QStringLiteral("Application Launcher"),
                          QStringLiteral("Notes"),
                          QStringLiteral("Calendar"), QStringLiteral("Agenda"),
                          QStringLiteral("Weather"), QStringLiteral("Command")}));

    // The restarted board still holds KJ4's agenda: the same events under English
    // day labels, with no Persian text left in a row.
    QObject *agenda = nullptr;
    QTRY_VERIFY((agenda = en.child("agendaCard")) != nullptr);
    QVariantList rows;
    QTRY_VERIFY(!(rows = agenda->property("rows").toList()).isEmpty());
    const QStringList labels = rowLabels(rows);
    QVERIFY(labels.contains(QStringLiteral("Release day")));
    QVERIFY(labels.contains(QStringLiteral("Standup")));
    QVERIFY(labels.contains(m_timedTitle));
    for (const QVariant &value : rows) {
        const QVariantMap row = value.toMap();
        const QString text = row.value(QStringLiteral("label")).toString();
        QVERIFY2(!containsPersian(text), qPrintable(text));
        if (row.value(QStringLiteral("kind")).toString() == QLatin1String("day"))
            QVERIFY2(!text.isEmpty(), "an agenda day group rendered no label");
    }
    QCOMPARE(en.calendar->eventCount(), 4);
    QVERIFY(en.calendar->lastError().isEmpty());

    // KJ8's direction half: English stays LTR, and the same controls are back on
    // the left without any per-language branch in the cards.
    QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
    QVERIFY(!en.grid->mirrored());

    QQuickItem *board = qobject_cast<QQuickItem *>(en.child("board"));
    QVERIFY(board != nullptr);
    QVERIFY(!layoutMirroringEnabled(board));

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    en.todo->add(QStringLiteral("mirror check"));
    QVERIFY(en.board->addWidget(QStringLiteral("todo")) >= 0);
    QVERIFY(en.board->addWidget(QStringLiteral("calendar")) >= 0);

    QObject *todoCard = nullptr;
    QTRY_VERIFY((todoCard = en.child("todoCard")) != nullptr);
    QVERIFY(!layoutMirroringEnabled(qobject_cast<QQuickItem *>(todoCard)));

    // The resize handle is inline-end: the bottom-right corner in en.
    QQuickItem *todoDelegate = delegateOf(qobject_cast<QQuickItem *>(todoCard));
    QVERIFY(todoDelegate != nullptr);
    QQuickItem *todoHandle = findByObjectName(todoDelegate, "resizeHandle");
    QVERIFY(todoHandle != nullptr);
    QTRY_VERIFY(qAbs(todoHandle->x() + todoHandle->width()
                     - (todoDelegate->width() - 8.0)) < 1.0);
    QVERIFY(todoHandle->x() > todoDelegate->width() / 2.0);

    QObject *check = nullptr;
    QTRY_VERIFY((check = en.child("todoCheck")) != nullptr);
    QQuickItem *checkItem = qobject_cast<QQuickItem *>(check);
    QVERIFY(checkItem->parentItem() != nullptr);
    QTRY_VERIFY(qAbs(checkItem->x()) < 1.0);

    QObject *navRow = nullptr;
    QTRY_VERIFY((navRow = en.child("calendarNavRow")) != nullptr);
    QQuickItem *navItem = qobject_cast<QQuickItem *>(navRow);
    QVERIFY(navItem->parentItem() != nullptr);
    QVERIFY(navItem->width() > 0);
    QTRY_VERIFY(qAbs(navItem->x() + navItem->width()
                     - navItem->parentItem()->width()) < 1.0);

    QObject *monthCard = nullptr;
    QTRY_VERIFY((monthCard = en.child("calendarCard")) != nullptr);
    QVERIFY(!layoutMirroringEnabled(qobject_cast<QQuickItem *>(monthCard)));

    // The same line of prose stays left-aligned in en: one owner, one flip, and no
    // per-language branch in the card.
    QObject *selectedDay = nullptr;
    QTRY_VERIFY((selectedDay = en.child("calendarSelectedDay")) != nullptr);
    QQuickItem *selectedItem = qobject_cast<QQuickItem *>(selectedDay);
    QTRY_VERIFY(selectedItem->isVisible());
    QTRY_VERIFY(selectedItem->width() > 0);
    QTRY_COMPARE(effectiveTextAlignment(selectedItem), int(Qt::AlignLeft));

    // The same row in LTR: "Edit layout" is at the left end.
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());
    QObject *toolbarRow = nullptr;
    QTRY_VERIFY((toolbarRow = en.child("toolbarRow")) != nullptr);
    QQuickItem *rowItem = qobject_cast<QQuickItem *>(toolbarRow);
    QTRY_VERIFY(rowItem->childItems().size() >= 2);
    QTRY_VERIFY(rowItem->childItems().first()->x() < rowItem->childItems().last()->x());
    board->setProperty("editing", false);

    // R12: the Persian pass and this restart changed no pre-existing note and no
    // .ics. The KJ6 digest of both trees is compared with this English harness's
    // view of the same directories, plus KJ4's pinned fixture digest.
    QVERIFY(!m_notesDigest.isEmpty());
    QVERIFY(!m_calendarTreeDigest.isEmpty());
    QCOMPARE(treeDigest(en.notes->directory()), m_notesDigest);
    QCOMPARE(treeDigest(QFileInfo(m_fixturePath).absolutePath()), m_calendarTreeDigest);
    QCOMPARE(fileDigest(m_fixturePath), m_calendarDigest);

    // KJ3's note is still on disk, byte for byte, after its card was removed; the
    // second note KJ5 created is untouched too.
    QCOMPARE(en.notes->read(m_notesId), m_notesMarkdown);
    QCOMPARE(readBytes(en.notes->pathFor(m_notesId)), m_notesMarkdown.toUtf8());

    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
    QTest::qWait(50);
}

void TestKernel::m3Kj7PersianDragResizeAndArrowsFollowTheVisualDirection()
{
    // KJ7: in Persian, drag, resize and arrows follow the pointer and the visual
    // direction, never one column the other way.
    QVERIFY(m_en->config->setLocale(QStringLiteral("fa")));
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());

    // R12: the baseline this slot must not change. Only pre-existing notes and
    // .ics files are hashed; the slot creates no note of its own.
    const QString notesBefore = treeDigest(fa.notes->directory());
    const QString calendarBefore = treeDigest(QFileInfo(m_fixturePath).absolutePath());

    // A scratch card on an otherwise empty board, so the only thing that can move
    // is the card under the pointer. It is removed before the slot ends.
    while (fa.board->rowCount() > 0)
        QVERIFY(fa.board->removeWidget(0));
    QCOMPARE(fa.board->addWidget(QStringLiteral("clock")), 0);

    const int columns = fa.board->columns();
    QCOMPARE(columns, 12);
    const int span = fa.board->widgetAt(0).value(QStringLiteral("colSpan")).toInt();
    QVERIFY(span >= 2);

    // The mirror lives in GridGeometry: logical column 0 is drawn at the visual
    // right edge, and the two calls are an involution.
    QCOMPARE(fa.grid->visualColumn(0, span), columns - span);
    QCOMPARE(fa.grid->logicalColumn(columns - span, span), 0);
    QCOMPARE(fa.grid->logicalStep(1), -1);

    const qreal cellWidth = (fa.grid->width() - 2 * fa.grid->margin()
                             - (columns - 1) * fa.grid->gap()) / columns;
    const qreal stepX = cellWidth + fa.grid->gap();

    QObject *board = fa.child("board");
    QVERIFY(board != nullptr);
    QQuickItem *boardItem = qobject_cast<QQuickItem *>(board);
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());

    QObject *handle = nullptr;
    QTRY_VERIFY((handle = fa.child("resizeHandle")) != nullptr);
    QQuickItem *handleItem = qobject_cast<QQuickItem *>(handle);
    QQuickItem *cardItem = handleItem->parentItem() != nullptr
                           ? handleItem->parentItem()->parentItem() : nullptr;
    QVERIFY(cardItem != nullptr);
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->rect(0, 0, span, 1).x()) < 1.0);

    // The resize handle sits at the inline end: the left in fa, and still inside
    // the card's bottom-left corner.
    QTRY_VERIFY(qAbs(handleItem->x() - 8.0) < 1.0);
    QVERIFY(handleItem->x() + handleItem->width() < cardItem->width() / 2.0);

    // Drag from the card's centre two cells to the visual left. The pointer lands
    // on visual column 7; BoardModel must store the logical column that draws
    // there (2), not its mirror.
    const QPointF from = centreOf(cardItem);
    dragPointer(fa.window, from, from + QPointF(-2 * stepX, 0));

    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);
    QCOMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(),
             fa.grid->logicalColumn(columns - span - 2, span));
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->rect(2, 0, span, 1).x()) < 1.0);

    // Arrows are visual steps: Right moves the card right on screen, which is a
    // logical step left on a mirrored board.
    QVERIFY(boardItem->hasActiveFocus());
    const qreal xAfterDrag = cardItem->x();
    QTest::keyClick(fa.window, Qt::Key_Right);
    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 1);
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->rect(1, 0, span, 1).x()) < 1.0);
    QVERIFY(cardItem->x() > xAfterDrag);

    QTest::keyClick(fa.window, Qt::Key_Left);
    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);

    // Alt+arrow resizes in the same visual direction: Alt+Left widens the card
    // towards the left, which is a logical column span + 1 at the same column.
    QTest::keyClick(fa.window, Qt::Key_Left, Qt::AltModifier);
    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("colSpan")).toInt(), span + 1);
    QCOMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);

    QTest::keyClick(fa.window, Qt::Key_Right, Qt::AltModifier);
    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("colSpan")).toInt(), span);
    QCOMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);

    // The resize handle drags the card's left edge left: the ghost (and then the
    // card) grows towards the pointer, and the far edge does not move.
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->rect(2, 0, span, 1).x()) < 1.0);
    const qreal rightEdge = cardItem->x() + cardItem->width();
    const QPointF grab = centreOf(handleItem);
    dragPointer(fa.window, grab, grab + QPointF(-stepX, 0));

    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("colSpan")).toInt(), span + 1);
    QCOMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);
    QTRY_VERIFY(qAbs(cardItem->x() + cardItem->width() - rightEdge) < 1.0);
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->rect(2, 0, span + 1, 1).x()) < 1.0);

    // Clamped to the grid edge: the ghost cannot leave the board, so the widest
    // span the mirrored side allows is all that is stored.
    QObject *wideHandle = nullptr;
    QTRY_VERIFY((wideHandle = fa.child("resizeHandle")) != nullptr);
    QQuickItem *wideHandleItem = qobject_cast<QQuickItem *>(wideHandle);
    const QPointF wideGrab = centreOf(wideHandleItem);
    dragPointer(fa.window, wideGrab, wideGrab + QPointF(-20 * stepX, 0));

    QTRY_COMPARE(fa.board->widgetAt(0).value(QStringLiteral("colSpan")).toInt(),
                 columns - 2);
    QCOMPARE(fa.board->widgetAt(0).value(QStringLiteral("col")).toInt(), 2);
    QTRY_VERIFY(qAbs(cardItem->x() - fa.grid->margin()) < 1.0);

    // R12: a drag, a resize and a mirror left every note and .ics untouched.
    QCOMPARE(treeDigest(fa.notes->directory()), notesBefore);
    QCOMPARE(treeDigest(QFileInfo(m_fixturePath).absolutePath()), calendarBefore);

    QVERIFY(fa.board->removeWidget(0));
    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::weatherCardNeedsALocation()
{
    // U1/R3: a fresh Weather card has no coordinates, shows the settings
    // sentence and issues no request. This is the QML load check for the card:
    // the engine's warning list must stay empty.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    // A scratch board, so the saved layout of the journey cannot decide whether
    // this card has room.
    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50); // let the Loader delete the three default cards first

    const int index = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);
    QCOMPARE(card->property("hasLocation").toBool(), false);

    QObject *hint = nullptr;
    QTRY_VERIFY((hint = en.child("weatherNeedsLocation")) != nullptr);
    QVERIFY(hint->property("visible").toBool());

    // No location means no reading; R3 promises no request at all.
    QCOMPARE(en.weather->readingFor(id).value(QStringLiteral("hasData")).toBool(), false);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::commandCardShowsPromptWithoutACommand()
{
    // U2/R5: a fresh Command card has no command, so it shows the settings
    // sentence and starts no process. This is the QML load check for the card:
    // the engine's warning list must stay empty.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50); // let the Loader delete the three default cards first

    const int index = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("commandCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);

    QObject *hint = nullptr;
    QTRY_VERIFY((hint = en.child("commandNeedsCommand")) != nullptr);
    QVERIFY(hint->property("visible").toBool());

    // No command means nothing runnable, and the service never invents state.
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("status")).toString(),
             QStringLiteral("empty"));
    QCOMPARE(en.command->stateFor(QStringLiteral("missing")).value(QStringLiteral("status"))
                 .toString(),
             QStringLiteral("empty"));
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::commandCardShowsARefusal()
{
    // R5/U2: a command over 1024 UTF-8 bytes is refused, and the card says so
    // instead of staying empty with no message. The service is driven directly,
    // because the settings schema refuses the value before a save can store it.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("commandCard")) != nullptr);

    // 600 Persian digits: 600 characters, 1200 UTF-8 bytes.
    en.command->configure(id, QString(600, QChar(0x06F1)), 300, QStringLiteral("text"));
    const QVariantMap state = en.command->stateFor(id);
    QCOMPARE(state.value(QStringLiteral("status")).toString(), QStringLiteral("empty"));
    QVERIFY(!state.value(QStringLiteral("message")).toString().isEmpty());

    QObject *refusal = nullptr;
    QTRY_VERIFY((refusal = en.child("commandRefusal")) != nullptr);
    QTRY_VERIFY(refusal->property("visible").toBool());
    QCOMPARE(refusal->property("text").toString(),
             state.value(QStringLiteral("message")).toString());

    // The plain "set a command" sentence gives way to the reason.
    QObject *hint = en.child("commandNeedsCommand");
    QVERIFY(hint);
    QVERIFY(!hint->property("visible").toBool());

    // A command that validates clears the refusal and runs.
    en.command->configure(id, QStringLiteral("printf ok"), 300, QStringLiteral("text"));
    QTRY_VERIFY(!refusal->property("visible").toBool());
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("message")).toString(), QString());
    QTRY_COMPARE_WITH_TIMEOUT(
        en.command->stateFor(id).value(QStringLiteral("status")).toString(),
        QStringLiteral("ok"), 8000);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

// U3/R2/R12: the real card's honest states offscreen. Services are gated by
// window visibility, never keyboard focus; a failed refresh keeps the reading and
// says it is offline; hiding the board stops the aging timer; and removing the
// card deletes only that card's cache entry.
void TestKernel::weatherCardShowsAnHonestStaleReading()
{
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    // A refused loopback port: no external network, and no request can succeed.
    en.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));

    // R1/R12: the window is visible for the whole run and weather is active with
    // its one aging timer, whether or not anything holds keyboard focus. The
    // hide/show assertion below proves the gate is visibility alone.
    QVERIFY(en.window->isVisible());
    QVERIFY(en.window->property("servicesActive").toBool());
    QVERIFY(en.weather->isActive());
    QVERIFY(en.weather->agingTimerActive());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int firstIndex = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(firstIndex >= 0);
    const QString firstId = en.board->widgetAt(firstIndex).value(QStringLiteral("id")).toString();
    QVERIFY(seedWeatherCache(firstId, 35.70, 51.42, 4.3, 3, 7200)); // 2 h old, cloudy

    const int secondIndex = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(secondIndex >= 0);
    const QString secondId =
        en.board->widgetAt(secondIndex).value(QStringLiteral("id")).toString();
    QVERIFY(secondId != firstId);
    QVERIFY(seedWeatherCache(secondId, 35.70, 51.42, 9.9, 0, 7200)); // clear, own file

    QVERIFY(en.board->setWidgetSettings(
        firstIndex, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                                {QStringLiteral("latitude"), 35.70},
                                {QStringLiteral("longitude"), 51.42}}));
    QVERIFY(en.board->setWidgetSettings(
        secondIndex, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                                 {QStringLiteral("latitude"), 35.70},
                                 {QStringLiteral("longitude"), 51.42}}));

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), firstId);
    QCOMPARE(card->property("hasLocation").toBool(), true);

    // The cached reading wins first, then the failed refresh marks it stale: the
    // value and its fetch time stay, and the offline line explains the state.
    QTRY_VERIFY_WITH_TIMEOUT(card->property("hasData").toBool(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("stale").toBool(), 5000);
    QVERIFY(!card->property("problem").toString().isEmpty());

    QObject *temperature = nullptr;
    QObject *condition = nullptr;
    QObject *fetched = nullptr;
    QObject *age = nullptr;
    QObject *offline = nullptr;
    QObject *hint = nullptr;
    QObject *errorText = nullptr;
    QObject *retry = nullptr;
    QTRY_VERIFY((temperature = en.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((condition = en.child("weatherCondition")) != nullptr);
    QTRY_VERIFY((fetched = en.child("weatherFetched")) != nullptr);
    QTRY_VERIFY((age = en.child("weatherAge")) != nullptr);
    QTRY_VERIFY((offline = en.child("weatherOffline")) != nullptr);
    QTRY_VERIFY((hint = en.child("weatherNeedsLocation")) != nullptr);
    QTRY_VERIFY((errorText = en.child("weatherError")) != nullptr);
    QTRY_VERIFY((retry = en.child("weatherRetryButton")) != nullptr);

    QVERIFY(temperature->property("visible").toBool());
    QCOMPARE(temperature->property("text").toString(), QStringLiteral("4.3\u00B0"));
    QCOMPARE(condition->property("text").toString(), QStringLiteral("Cloudy"));
    QVERIFY(fetched->property("visible").toBool());
    QVERIFY(fetched->property("text").toString().startsWith(QStringLiteral("Fetched ")));
    QVERIFY(age->property("visible").toBool());
    QVERIFY2(age->property("text").toString().endsWith(QStringLiteral("h ago")),
             qPrintable(age->property("text").toString()));
    QVERIFY2(offline->property("visible").toBool(),
             "a stale reading did not show the offline line");
    QVERIFY2(!hint->property("visible").toBool(), "the no-location sentence appeared");
    QVERIFY2(!errorText->property("visible").toBool(),
             "a reading with data was replaced by an error state");
    QVERIFY2(!retry->property("visible").toBool(),
             "Retry appeared while a reading was still shown");

    // R12: removing one card deletes only its entry; the second card's file is
    // byte-identical and still serves its reading.
    const QByteArray secondBefore = weatherCacheBytes(secondId, 35.70, 51.42);
    QVERIFY(!secondBefore.isEmpty());
    const int removeIndex = indexOfWidgetType(en.board.get(), QStringLiteral("weather"));
    QVERIFY(removeIndex >= 0);
    QVERIFY(en.board->removeWidget(removeIndex));
    QTRY_COMPARE(en.children("weatherCard").size(), 1);
    QVERIFY2(!QFileInfo::exists(weatherCachePath(firstId, 35.70, 51.42)),
             "the removed card's cache entry survived");
    QCOMPARE(weatherCacheBytes(secondId, 35.70, 51.42), secondBefore);
    QCOMPARE(en.weather->readingFor(secondId).value(QStringLiteral("hasData")).toBool(), true);

    // Hiding the board stops the aging timer and aborts in-flight work; the
    // reading it already had is untouched. Showing it again restarts the timer.
    en.window->hide();
    QTRY_VERIFY(!en.weather->isActive());
    QVERIFY2(!en.weather->agingTimerActive(), "a hidden board kept the weather timer");
    QCOMPARE(en.weather->readingFor(secondId).value(QStringLiteral("hasData")).toBool(), true);
    en.window->show();
    QTRY_VERIFY_WITH_TIMEOUT(en.weather->isActive(), 5000);
    QVERIFY(en.weather->agingTimerActive());

    // R2: with no cache and no network the card shows the error and a working
    // Retry. The button calls the same refresh() the service test pins; here the
    // second failed attempt is what proves the click reached the network layer.
    const int emptyIndex = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(emptyIndex >= 0);
    const QString emptyId =
        en.board->widgetAt(emptyIndex).value(QStringLiteral("id")).toString();
    QVERIFY(en.board->setWidgetSettings(
        emptyIndex, QVariantMap{{QStringLiteral("label"), QStringLiteral("Nowhere")},
                                {QStringLiteral("latitude"), 34.00},
                                {QStringLiteral("longitude"), 50.00}}));

    QObject *emptyCard = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(([&] {
                                 for (QObject *candidate : en.children("weatherCard")) {
                                     if (candidate->property("widgetId").toString() == emptyId) {
                                         emptyCard = candidate;
                                         return true;
                                     }
                                 }
                                 return false;
                             })(),
                             5000);
    QTRY_VERIFY_WITH_TIMEOUT(emptyCard->property("problem").toString().size() > 0, 5000);
    QCOMPARE(emptyCard->property("hasData").toBool(), false);

    QQuickItem *emptyItem = qobject_cast<QQuickItem *>(emptyCard);
    QVERIFY(emptyItem != nullptr);
    QObject *emptyError = findByObjectName(emptyItem, "weatherError");
    QObject *emptyRetry = findByObjectName(emptyItem, "weatherRetryButton");
    QTRY_VERIFY(emptyError != nullptr);
    QTRY_VERIFY(emptyRetry != nullptr);
    QTRY_VERIFY(emptyError->property("visible").toBool());
    QVERIFY(emptyRetry->property("visible").toBool());
    QVERIFY(emptyRetry->property("activeFocusOnTab").toBool());
    QVERIFY(!emptyRetry->property("accessibleName").toString().isEmpty());

    QSignalSpy retried(en.weather.get(), &WeatherService::readingsChanged);
    QVERIFY(QMetaObject::invokeMethod(emptyRetry, "tapped"));
    QTRY_VERIFY_WITH_TIMEOUT(retried.count() > 0, 5000);
    QCOMPARE(emptyCard->property("hasData").toBool(), false);

    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

// U3/R4/KJ6: the cache is data. A Persian restart renders the same entry with
// Persian digits and condition, and leaves every cache byte identical.
void TestKernel::weatherCardCacheSurvivesTheLocaleSwitch()
{
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());
    en.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();
    QVERIFY(seedWeatherCache(id, 35.70, 51.42, 4.3, 3, 7200));
    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                           {QStringLiteral("latitude"), 35.70},
                           {QStringLiteral("longitude"), 51.42}}));

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("stale").toBool(), 5000);

    const QString before = fileDigest(weatherCachePath(id, 35.70, 51.42));
    QVERIFY(!before.isEmpty());

    // Persist the card, then switch language and restart the engine (R2).
    en.config->setLayouts(en.board->layouts());
    QVERIFY(en.config->save());
    QVERIFY(en.config->setLocale(QStringLiteral("fa")));

    Harness fa(QStringLiteral("fa"));
    // The persisted card exists before load; point the service at the refused port
    // first so no live host is ever asked during the offscreen run.
    fa.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));
    QVERIFY(fa.load());

    QObject *faCard = nullptr;
    QTRY_VERIFY((faCard = fa.child("weatherCard")) != nullptr);
    QCOMPARE(faCard->property("widgetId").toString(), id);
    QTRY_VERIFY_WITH_TIMEOUT(faCard->property("hasData").toBool(), 5000);

    QObject *temperature = nullptr;
    QObject *condition = nullptr;
    QObject *age = nullptr;
    QObject *fetched = nullptr;
    QTRY_VERIFY((temperature = fa.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((condition = fa.child("weatherCondition")) != nullptr);
    QTRY_VERIFY((age = fa.child("weatherAge")) != nullptr);
    QTRY_VERIFY((fetched = fa.child("weatherFetched")) != nullptr);

    // KJ6's weather half: Persian digits in the temperature and the age, a
    // translated condition, and Persian digits in the fetch time.
    const QString temperatureText = temperature->property("text").toString();
    QVERIFY2(containsPersian(temperatureText), qPrintable(temperatureText));
    for (const QChar character : temperatureText) {
        if (character.isDigit())
            QVERIFY2(character.unicode() >= 0x06F0 && character.unicode() <= 0x06F9,
                     qPrintable(temperatureText));
    }
    QCOMPARE(condition->property("text").toString(),
             QStringLiteral("\u0627\u0628\u0631\u06CC")); // ابری
    const QString ageText = age->property("text").toString();
    QVERIFY2(containsPersian(ageText), qPrintable(ageText));
    QVERIFY2(ageText.count(QChar(0x06F2)) > 0, qPrintable(ageText)); // ۲ hours
    QVERIFY2(containsPersian(fetched->property("text").toString()),
             qPrintable(fetched->property("text").toString()));

    // The cache file is data: same bytes, no Persian digit, after the switch.
    QCOMPARE(fileDigest(weatherCachePath(id, 35.70, 51.42)), before);
    const QByteArray stored = weatherCacheBytes(id, 35.70, 51.42);
    for (const char byte : stored) {
        const ushort value = static_cast<unsigned char>(byte);
        QVERIFY2(!(value >= 0x06F0 && value <= 0x06F9), "the cache stored Persian digits");
    }

    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::accessibleTreeNamesCardsAndControls()
{
    // R11/KJ7: the real offscreen board, walked through QAccessible exactly as an
    // assistive client sees it. tst_a11y owns the source check; this is the tree.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50); // let the Loader delete the previous cards

    QVERIFY(en.board->addWidget(QStringLiteral("clock")) >= 0);
    QVERIFY(en.board->addWidget(QStringLiteral("todo")) >= 0);
    en.todo->add(QStringLiteral("read the board"));
    const int notesIndex = en.board->addWidget(QStringLiteral("notes"));
    QVERIFY(notesIndex >= 0);
    const QString notesId =
        en.board->widgetAt(notesIndex).value(QStringLiteral("id")).toString();
    QTRY_VERIFY(QFileInfo::exists(en.notes->pathFor(notesId)));

    QVERIFY(en.child("clockCard") != nullptr);
    QVERIFY(en.child("todoCard") != nullptr);
    QVERIFY(en.child("notesCard") != nullptr);
    QVERIFY(en.child("notesEditButton") != nullptr);

    // Every visible, enabled item that is a tab stop carries a name. An unnamed
    // control is the one thing a screen reader cannot announce.
    QStringList unnamed;
    std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        if (item->activeFocusOnTab() && item->isVisible() && item->isEnabled()) {
            const QString name = accessibleNameOf(item);
            if (name.isEmpty()) {
                unnamed.append(QString::fromLatin1(item->metaObject()->className())
                               + QLatin1Char('/') + item->objectName());
            }
        }
        for (QQuickItem *kid : item->childItems())
            walk(kid);
    };
    walk(en.window->contentItem());
    QVERIFY2(unnamed.isEmpty(), qPrintable(unnamed.join(QLatin1Char('\n'))));

    // The window's accessible tree names every card and the controls on them.
    QAccessibleInterface *rootIface = QAccessible::queryAccessibleInterface(en.window);
    QVERIFY(rootIface != nullptr);
    QStringList names;
    collectAccessibleNames(rootIface, &names);
    for (const char *expected : {"Board", "Clock", "Todo", "Notes", "Edit note", "New task"}) {
        QVERIFY2(names.contains(QString::fromLatin1(expected)),
                 qPrintable(QStringLiteral("the accessible tree has no \"%1\": %2")
                                .arg(QString::fromLatin1(expected), names.join(QLatin1String(", ")))));
    }

    // Edit mode exposes the board chrome by name too; both badges are real
    // buttons in the tree, not unnamed hit areas.
    QObject *board = en.child("board");
    QVERIFY(board != nullptr);
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());

    QObject *removeBadge = nullptr;
    QObject *settingsBadge = nullptr;
    QTRY_VERIFY((removeBadge = en.child("removeBadge")) != nullptr);
    QCOMPARE(accessibleNameOf(removeBadge), QStringLiteral("Remove widget"));
    settingsBadge = findByObjectName(en.window->contentItem(), "settingsBadge");
    QVERIFY(settingsBadge != nullptr);
    QCOMPARE(accessibleNameOf(settingsBadge), QStringLiteral("Widget settings"));

    board->setProperty("editing", false);
    QTRY_VERIFY(!board->property("editing").toBool());
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::calendarGridIsOneTabStopAndRovesWithArrows()
{
    // R11/P.4 "Calendar roving focus": one tab stop on the selected day, arrows in
    // the visual direction, PageUp/PageDown a month, Home today, Enter selects.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);
    QVERIFY(en.board->addWidget(QStringLiteral("calendar")) >= 0);

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("calendarCard")) != nullptr);
    QTRY_COMPARE(en.children("calendarDayCell").size(), 42);

    const auto tabStops = [&]() {
        QList<QObject *> stops;
        for (QObject *cell : en.children("calendarDayCell")) {
            if (cell->property("activeFocusOnTab").toBool())
                stops.append(cell);
        }
        return stops;
    };
    const auto focusSelectedCell = [&]() -> QQuickItem * {
        for (QObject *cell : en.children("calendarDayCell")) {
            if (cell->property("isSelected").toBool())
                return qobject_cast<QQuickItem *>(cell);
        }
        return nullptr;
    };

    // The 42-tab-stop deferral is closed: exactly one, and it is the selection.
    QCOMPARE(tabStops().size(), 1);
    QVERIFY(tabStops().first()->property("isSelected").toBool());

    card->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    card->setProperty("selectedIso", QStringLiteral("2026-12-22"));
    QObject *label = en.child("calendarMonthLabel");
    QVERIFY(label != nullptr);
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));

    QQuickItem *cellItem = focusSelectedCell();
    QVERIFY(cellItem != nullptr);
    cellItem->forceActiveFocus();
    QTRY_VERIFY(cellItem->hasActiveFocus());

    // One day: the arrow is a visual step converted by GridGeometry.
    QTest::keyClick(en.window, Qt::Key_Right);
    QTRY_COMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-23"));
    QCOMPARE(tabStops().size(), 1);
    QTRY_VERIFY(en.window->activeFocusItem() != nullptr
                && en.window->activeFocusItem()->property("isSelected").toBool());

    // One week down, back up, one day back to where the slot started.
    QTest::keyClick(en.window, Qt::Key_Down);
    QTRY_COMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-30"));
    QTest::keyClick(en.window, Qt::Key_Up);
    QTRY_COMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-23"));
    QTest::keyClick(en.window, Qt::Key_Left);
    QTRY_COMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-22"));

    // PageDown/PageUp move a month and keep the day number; the footer follows the
    // selection through the card's existing binding.
    QTest::keyClick(en.window, Qt::Key_PageDown);
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("January 2027"));
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2027-01-22"));
    QTest::keyClick(en.window, Qt::Key_PageUp);
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-22"));

    // Enter selects the focused day and keeps the one tab stop.
    QTest::keyClick(en.window, Qt::Key_Return);
    QCOMPARE(tabStops().size(), 1);
    QCOMPARE(card->property("selectedIso").toString(), QStringLiteral("2026-12-22"));

    // Home is today, through Locale's one clock.
    QTest::keyClick(en.window, Qt::Key_Home);
    const QString todayIso = en.locale->todayIso();
    QTRY_COMPARE(card->property("selectedIso").toString(), todayIso);
    QTRY_COMPARE(card->property("anchorIso").toString(), todayIso);

    // Stepping off the visible six weeks re-anchors the month, so the selection
    // never becomes an invisible cell. December's grid ends on 2027-01-09.
    qobject_cast<QQuickItem *>(card)->forceActiveFocus();
    card->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    card->setProperty("selectedIso", QStringLiteral("2027-01-09"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));
    cellItem = focusSelectedCell();
    QVERIFY(cellItem != nullptr);
    cellItem->forceActiveFocus();
    QTest::keyClick(en.window, Qt::Key_Right);
    QTRY_COMPARE(card->property("selectedIso").toString(), QStringLiteral("2027-01-10"));
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("January 2027"));

    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));

    // fa: the grid mirrors, so the right arrow steps to the earlier day. The
    // conversion is GridGeometry::logicalStep(1), the same call the board uses.
    QVERIFY(en.config->setLocale(QStringLiteral("fa")));
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());
    QCOMPARE(fa.grid->logicalStep(1), -1);

    while (fa.board->rowCount() > 0)
        QVERIFY(fa.board->removeWidget(0));
    QTest::qWait(50);
    QVERIFY(fa.board->addWidget(QStringLiteral("calendar")) >= 0);
    QObject *faCard = nullptr;
    QTRY_VERIFY((faCard = fa.child("calendarCard")) != nullptr);
    QTRY_COMPARE(fa.children("calendarDayCell").size(), 42);
    faCard->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    faCard->setProperty("selectedIso", QStringLiteral("2026-12-22"));

    QQuickItem *faCell = nullptr;
    for (QObject *cell : fa.children("calendarDayCell")) {
        if (cell->property("isSelected").toBool())
            faCell = qobject_cast<QQuickItem *>(cell);
    }
    QVERIFY(faCell != nullptr);
    faCell->forceActiveFocus();
    QTRY_VERIFY(faCell->hasActiveFocus());

    QTest::keyClick(fa.window, Qt::Key_Right);
    QTRY_COMPARE(faCard->property("selectedIso").toString(), QStringLiteral("2026-12-21"));
    QTest::keyClick(fa.window, Qt::Key_Left);
    QTRY_COMPARE(faCard->property("selectedIso").toString(), QStringLiteral("2026-12-22"));
    // Rows are not mirrored: Down is still the next week.
    QTest::keyClick(fa.window, Qt::Key_Down);
    QTRY_COMPARE(faCard->property("selectedIso").toString(), QStringLiteral("2026-12-29"));

    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::launcherCardAndItsSettingsLoad()
{
    // The plain-language card is one tile: an empty launcher explains what it
    // needs, and its generated form offers the installed-app picker as its first
    // field. The kernel loads the real qrc QML, so a syntax error or a missing
    // AppEditor fails here rather than in a live session.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);
    const int index = en.board->addWidget(QStringLiteral("launcher"));
    QVERIFY(index >= 0);

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("launcherCard")) != nullptr);
    QCOMPARE(card->property("runnable").toBool(), false);
    QCOMPARE(card->property("label").toString(), QStringLiteral("Launcher"));

    QObject *board = en.child("board");
    QVERIFY(board != nullptr);
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());
    QVERIFY(QMetaObject::invokeMethod(board, "openSettings", Q_ARG(QVariant, index)));

    QObject *panel = nullptr;
    QTRY_VERIFY((panel = en.child("settingsPanel")) != nullptr);
    QObject *appField = nullptr;
    QTRY_VERIFY((appField = en.child("settingsAppField")) != nullptr);
    QVERIFY(appField->property("count").toInt() >= 1);
    QCOMPARE(appField->property("displayText").toString(), QStringLiteral("None"));

    // The picker is searchable: opening it shows a search field and a list, and a
    // query with no match empties the list instead of leaving every app visible.
    QVERIFY(QMetaObject::invokeMethod(appField, "open"));
    QObject *appSearch = nullptr;
    QObject *appList = nullptr;
    QTRY_VERIFY((appSearch = en.child("settingsAppSearch")) != nullptr);
    QTRY_VERIFY((appList = en.child("settingsAppList")) != nullptr);
    QVERIFY(appList->property("count").toInt() >= 1);
    appSearch->setProperty("text", QStringLiteral("zzzz-no-such-app"));
    QTRY_COMPARE(appList->property("count").toInt(), 0);
    appSearch->setProperty("text", QString());
    QTRY_VERIFY(appList->property("count").toInt() >= 1);
    QVERIFY(QMetaObject::invokeMethod(appField, "close"));

    QTest::keyClick(en.window, Qt::Key_Escape);
    QTRY_VERIFY(en.child("settingsPanel") == nullptr);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::settingsFormTrapsTab()
{
    // R11/section 4 "Settings form focus trap": while open the form owns the
    // keyboard — Tab/Shift+Tab wrap, Esc cancels, Enter submits, and no board
    // control behind the dim is reachable or activatable.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);
    const int index = en.board->addWidget(QStringLiteral("todo"));
    QVERIFY(index >= 0);
    QTRY_VERIFY(en.child("todoCard") != nullptr);

    QObject *board = en.child("board");
    QVERIFY(board != nullptr);
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());
    QVERIFY(QMetaObject::invokeMethod(board, "openSettings", Q_ARG(QVariant, index)));

    QObject *panel = nullptr;
    QTRY_VERIFY((panel = en.child("settingsPanel")) != nullptr);
    QQuickItem *panelItem = qobject_cast<QQuickItem *>(panel);
    QVERIFY(panelItem != nullptr);

    const auto focusInside = [&]() {
        QQuickItem *item = en.window->activeFocusItem();
        return item != nullptr && isInside(item, panelItem);
    };
    QTRY_VERIFY(focusInside());

    // Ten tabs and five backtabs never leave the form: the M3 "Tab reaches behind
    // the dim" deferral is closed.
    for (int step = 0; step < 10; ++step) {
        QTest::keyClick(en.window, Qt::Key_Tab);
        QQuickItem *item = en.window->activeFocusItem();
        QVERIFY2(focusInside(),
                 qPrintable(item ? item->objectName() : QStringLiteral("<null focus>")));
    }
    for (int step = 0; step < 5; ++step) {
        QTest::keyClick(en.window, Qt::Key_Backtab);
        QVERIFY2(focusInside(), "Shift+Tab left the settings form");
    }
    QTest::keyClick(en.window, Qt::Key_Tab, Qt::ShiftModifier);
    QVERIFY(focusInside());

    // The global F2 shortcut is off while the form is open: the form cannot be
    // closed out from under the keyboard (R11).
    QTest::keyClick(en.window, Qt::Key_F2);
    QTest::qWait(50);
    QVERIFY(en.child("settingsPanel") != nullptr);
    QVERIFY(board->property("editing").toBool());

    // The board is still in edit mode with the form open: nothing behind it was
    // activated by the tab walk.
    QCOMPARE(board->property("settingsIndex").toInt(), index);
    QVERIFY(board->property("editing").toBool());
    QCOMPARE(en.board->rowCount(), 1);

    // Enter submits, from a field that has the keyboard.
    QObject *field = nullptr;
    QTRY_VERIFY((field = en.child("settingsField")) != nullptr);
    QQuickItem *fieldItem = qobject_cast<QQuickItem *>(field);
    QVERIFY(fieldItem != nullptr);
    fieldItem->forceActiveFocus();
    QTRY_VERIFY(fieldItem->hasActiveFocus());
    field->setProperty("text", QStringLiteral("Screen reader"));
    QTest::keyClick(en.window, Qt::Key_Return);
    QTRY_VERIFY(en.child("settingsPanel") == nullptr);
    QCOMPARE(en.board->settingsValues(index).value(QStringLiteral("title")).toString(),
             QStringLiteral("Screen reader"));

    // Esc cancels: a reopened form throws its edits away.
    QVERIFY(QMetaObject::invokeMethod(board, "openSettings", Q_ARG(QVariant, index)));
    QTRY_VERIFY((panel = en.child("settingsPanel")) != nullptr);
    QTRY_VERIFY((field = en.child("settingsField")) != nullptr);
    field->setProperty("text", QStringLiteral("Discarded"));
    QTRY_COMPARE(field->property("text").toString(), QStringLiteral("Discarded"));
    QTest::keyClick(en.window, Qt::Key_Escape);
    QTRY_VERIFY(en.child("settingsPanel") == nullptr);
    QCOMPARE(en.board->settingsValues(index).value(QStringLiteral("title")).toString(),
             QStringLiteral("Screen reader"));

    board->setProperty("editing", false);
    QTRY_VERIFY(!board->property("editing").toBool());
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

// ---- M4 release journey ----------------------------------------------------

void TestKernel::kj1DoctorReportsTheInstalledSetup()
{
    // KJ1: the full nine-check report and its exit code, driven from the committed
    // scrubbed captures. tst_packaging owns the real tarball install; this slot
    // proves the report model and CLI shape the installed binary prints.
    Config config;
    if (!config.loadReadOnly())
        QVERIFY(config.load()); // a first run seeds the documented v3 defaults
    QVERIFY(config.loadReadOnly());

    QTemporaryDir licenceRoot;
    QVERIFY(licenceRoot.isValid());
    const QString licence = licenceRoot.filePath(QStringLiteral("Vazirmatn-OFL-1.1"));
    QFile licenceFile(licence);
    QVERIFY(licenceFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    licenceFile.write("SIL Open Font License 1.1\n");
    licenceFile.close();

    DoctorPaths paths;
    paths.configPath = config.configPath();
    paths.dataDirectory = QFileInfo(config.todoPath()).absolutePath();
    // The embedded catalogue belongs to the app target; point the check at the
    // built .qm so a config left in `fa` still reports the installed truth.
    paths.translationsPath = QStringLiteral(MEEZ_QM_FILE);
    paths.fontLicensePath = licence;
    QVERIFY(QDir().mkpath(paths.dataDirectory));
    QVERIFY(QDir().mkpath(config.notesDirectory()));

    FixtureDoctorProbe probe;
    const QVector<DoctorResult> results = runChecks(probe, config, paths);
    QCOMPARE(results.size(), 9);
    const QStringList expectedIds{
        QStringLiteral("hyprland"),   QStringLiteral("monitors"),
        QStringLiteral("placement"),  QStringLiteral("window-mode"),
        QStringLiteral("config"),     QStringLiteral("data-dirs"),
        QStringLiteral("fonts"),      QStringLiteral("bar-space"),
        QStringLiteral("locale"),
    };
    QStringList ids;
    for (const DoctorResult &result : results) {
        ids.append(result.id);
        QVERIFY2(result.status != Status::Fail, qPrintable(result.id + QLatin1Char(' ')
                                                          + result.message));
    }
    QCOMPARE(ids, expectedIds);
    QCOMPARE(exitCode(results), 0);

    // The rendered report is the CLI's whole contract: a header, one line per
    // check in the fixed order, and a summary with no failure.
    const QString report = renderText(results);
    QVERIFY2(report.startsWith(QStringLiteral("meez kernel-test\nQt ")), qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("config: ")), qPrintable(report));
    for (const QString &id : expectedIds)
        QVERIFY2(report.contains(QStringLiteral(" %1 ").arg(id)), qPrintable(report));
    QVERIFY2(report.contains(QStringLiteral("summary: 9 ok, 0 warn, 0 fail, 0 skip")),
             qPrintable(report));
}

void TestKernel::kj2AddsWeatherFromTheWireFixture()
{
    // KJ2: add a Weather card with «Tehran» / 35.70 / 51.42. The real parser reads
    // the committed wire fixture from a loopback server, and the card shows the
    // temperature, condition and fetch time.
    WeatherFixtureServer server;
    server.body = weatherFixture(QStringLiteral("current-tehran.json"));
    QVERIFY(!server.body.isEmpty());
    QVERIFY(server.start());

    Harness en(QStringLiteral("en"));
    en.weather->setApiBase(server.baseUrl());
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);

    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                           {QStringLiteral("latitude"), 35.70},
                           {QStringLiteral("longitude"), 51.42}}));

    QTRY_VERIFY_WITH_TIMEOUT(card->property("hasData").toBool(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT(card->property("stale").toBool(), false, 8000);
    QVERIFY(server.requestCount > 0);

    QObject *temperature = nullptr;
    QObject *condition = nullptr;
    QObject *fetched = nullptr;
    QObject *location = nullptr;
    QObject *attribution = nullptr;
    QTRY_VERIFY((temperature = en.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((condition = en.child("weatherCondition")) != nullptr);
    QTRY_VERIFY((fetched = en.child("weatherFetched")) != nullptr);
    QTRY_VERIFY((location = en.child("weatherLocation")) != nullptr);
    QTRY_VERIFY((attribution = en.child("weatherAttribution")) != nullptr);

    QCOMPARE(temperature->property("text").toString(), QStringLiteral("4.3\u00B0"));
    QCOMPARE(condition->property("text").toString(), QStringLiteral("Cloudy"));
    QVERIFY2(fetched->property("text").toString().startsWith(QStringLiteral("Fetched ")),
             qPrintable(fetched->property("text").toString()));
    QVERIFY(!fetched->property("text").toString().isEmpty());
    QCOMPARE(location->property("text").toString(), QStringLiteral("Tehran"));
    QCOMPARE(attribution->property("text").toString(),
             QStringLiteral("Weather data by Open-Meteo"));
    // The reading is keyed by those exact coordinates, not a shared/global cache.
    QVERIFY(!weatherCacheBytes(id, 35.70, 51.42).isEmpty());
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::kj3CachedReadingSurvivesAndRecovers()
{
    // KJ3: a cached reading plus a failing request keeps the value, its fetch time
    // and an offline line. A successful refresh replaces it. No live network.
    WeatherFixtureServer server;
    server.body = weatherFixture(QStringLiteral("current-tehran.json"));
    QVERIFY(!server.body.isEmpty());
    server.failing = true;
    QVERIFY(server.start());

    Harness en(QStringLiteral("en"));
    en.weather->setApiBase(server.baseUrl());
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();

    // What a previous launch wrote: the same shape WeatherService hydrates, aged
    // past the reuse window so the next request is attempted and fails.
    QVERIFY(seedWeatherCache(id, 35.70, 51.42, 4.3, 3, 7200));
    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                           {QStringLiteral("latitude"), 35.70},
                           {QStringLiteral("longitude"), 51.42}}));

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("hasData").toBool(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("stale").toBool(), 5000);

    QObject *temperature = nullptr;
    QObject *fetched = nullptr;
    QObject *offline = nullptr;
    QObject *errorText = nullptr;
    QTRY_VERIFY((temperature = en.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((fetched = en.child("weatherFetched")) != nullptr);
    QTRY_VERIFY((offline = en.child("weatherOffline")) != nullptr);
    QTRY_VERIFY((errorText = en.child("weatherError")) != nullptr);

    QCOMPARE(temperature->property("text").toString(), QStringLiteral("4.3\u00B0"));
    QVERIFY(fetched->property("visible").toBool());
    QVERIFY2(fetched->property("text").toString().startsWith(QStringLiteral("Fetched ")),
             qPrintable(fetched->property("text").toString()));
    QVERIFY2(offline->property("visible").toBool(), "the stale card lost its offline line");
    QVERIFY2(!errorText->property("visible").toBool(), "a cached reading was replaced by an error");

    const QByteArray staleCache = weatherCacheBytes(id, 35.70, 51.42);
    QVERIFY(!staleCache.isEmpty());

    // Recovery: the same card's refresh button now reaches a healthy local server.
    const QJsonObject replacement{
        {QStringLiteral("latitude"), 35.7},
        {QStringLiteral("longitude"), 51.42},
        {QStringLiteral("timezone"), QStringLiteral("Asia/Tehran")},
        {QStringLiteral("current"),
         QJsonObject{{QStringLiteral("time"), QStringLiteral("2026-12-25T09:00")},
                     {QStringLiteral("temperature_2m"), 6.6},
                     {QStringLiteral("weather_code"), 0}}},
    };
    server.body = QJsonDocument(replacement).toJson(QJsonDocument::Compact);
    server.failing = false;

    QObject *refresh = nullptr;
    QTRY_VERIFY((refresh = en.child("weatherRefreshButton")) != nullptr);
    QVERIFY(QMetaObject::invokeMethod(refresh, "tapped"));

    QTRY_VERIFY_WITH_TIMEOUT(!card->property("stale").toBool(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT(temperature->property("text").toString(),
                              QStringLiteral("6.6\u00B0"), 8000);
    QObject *condition = nullptr;
    QTRY_VERIFY((condition = en.child("weatherCondition")) != nullptr);
    QCOMPARE(condition->property("text").toString(), QStringLiteral("Clear"));
    QTRY_VERIFY(!offline->property("visible").toBool());
    QVERIFY(weatherCacheBytes(id, 35.70, 51.42) != staleCache);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::kj4CommandRunsAndStopsWhenHidden()
{
    // KJ4: one Command card, `printf "build ok"` at the 30 s floor. It shows
    // `build ok`; hiding the board stops the interval and refuses a refresh, so
    // the last run is never repeated behind a dimmed window.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    int starts = 0;

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();
    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("commandCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);

    QObject::connect(en.command.get(), &CommandService::statesChanged, [&en, &starts, id] {
        const QString status =
            en.command->stateFor(id).value(QStringLiteral("status")).toString();
        if (status == QLatin1String("running"))
            ++starts;
    });

    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("command"), QStringLiteral("printf \"build ok\"")},
                           {QStringLiteral("interval"), 30},
                           {QStringLiteral("format"), QStringLiteral("text")}}));
    QCOMPARE(CommandService::clampInterval(30), 30);

    QTRY_COMPARE_WITH_TIMEOUT(
        en.command->stateFor(id).value(QStringLiteral("status")).toString(),
        QStringLiteral("ok"), 8000);
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("output")).toString(),
             QStringLiteral("build ok"));
    QObject *output = nullptr;
    QTRY_VERIFY((output = en.child("commandOutput")) != nullptr);
    QCOMPARE(output->property("text").toString(), QStringLiteral("build ok"));
    QCOMPARE(starts, 1);

    const QString lastRun = en.command->stateFor(id).value(QStringLiteral("lastRunIso")).toString();
    QVERIFY(!lastRun.isEmpty());

    en.window->hide();
    QTRY_VERIFY(!en.window->isVisible());
    QTest::qWait(100);
    const int startsWhenHidden = starts;

    // The card's refresh path does nothing while inactive, and a hidden interval
    // produces no run in this window.
    en.command->refresh(id);
    QTest::qWait(500);
    QCOMPARE(starts, startsWhenHidden);
    const QVariantMap hiddenState = en.command->stateFor(id);
    QCOMPARE(hiddenState.value(QStringLiteral("lastRunIso")).toString(), lastRun);
    QCOMPARE(hiddenState.value(QStringLiteral("status")).toString(), QStringLiteral("ok"));
    QCOMPARE(hiddenState.value(QStringLiteral("output")).toString(), QStringLiteral("build ok"));

    en.window->show();
    QTRY_VERIFY_WITH_TIMEOUT(en.window->isVisible(), 5000);
    QTest::qWait(100);
    QCOMPARE(starts, startsWhenHidden);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::boardExposureGatesServices()
{
    // Hyprland has no minimize, so the live hide is a workspace switch: the window
    // stays visible and un-minimized while the board leaves the monitor. Platform
    // reports that as boardExposed=false and the QML binding must stop the command
    // interval, kill a run in flight and stop the weather aging timer; flipping it
    // back restarts the interval. Offscreen there is no compositor, so the harness
    // drives the same property the event socket writes in production.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int weatherIndex = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(weatherIndex >= 0);
    const int commandIndex = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(commandIndex >= 0);
    const QString id = en.board->widgetAt(commandIndex).value(QStringLiteral("id")).toString();
    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("commandCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);

    int starts = 0;
    QObject::connect(en.command.get(), &CommandService::statesChanged, [&en, &starts, id] {
        if (en.command->stateFor(id).value(QStringLiteral("status")).toString()
            == QLatin1String("running")) {
            ++starts;
        }
    });

    QVERIFY(en.board->setWidgetSettings(
        commandIndex,
        QVariantMap{{QStringLiteral("command"), QStringLiteral("sleep 5")},
                    {QStringLiteral("interval"), 30},
                    {QStringLiteral("format"), QStringLiteral("text")}}));

    QTRY_COMPARE_WITH_TIMEOUT(
        en.command->stateFor(id).value(QStringLiteral("status")).toString(),
        QStringLiteral("running"), 5000);
    QCOMPARE(starts, 1);
    QVERIFY(en.weather->isActive());
    QVERIFY(en.window->property("servicesActive").toBool());

    QTimer *intervalTimer = nullptr;
    const QList<QTimer *> timers = en.command->findChildren<QTimer *>();
    for (QTimer *timer : timers) {
        if (timer->interval() == 30 * 1000) {
            intervalTimer = timer;
            break;
        }
    }
    QVERIFY(intervalTimer);
    QVERIFY(intervalTimer->isActive());

    en.platform->setBoardExposed(false);
    QTRY_COMPARE(en.window->property("servicesActive").toBool(), false);
    QTRY_VERIFY(!en.weather->isActive());
    QTRY_VERIFY(!intervalTimer->isActive());

    // The in-flight run is killed as a group and reported as stopped, not as a
    // success; nothing new starts while the board is off the monitor.
    QTRY_COMPARE_WITH_TIMEOUT(
        en.command->stateFor(id).value(QStringLiteral("status")).toString(),
        QStringLiteral("error"), 5000);
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("message")).toString(),
             QStringLiteral("The command was stopped because the board is hidden."));
    QTest::qWait(500);
    QCOMPARE(starts, 1);

    en.platform->setBoardExposed(true);
    QTRY_COMPARE(en.window->property("servicesActive").toBool(), true);
    QTRY_VERIFY(en.weather->isActive());
    QTRY_VERIFY(intervalTimer->isActive());
    QCOMPARE(intervalTimer->interval(), 30 * 1000);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::commandWaitsForStartupExposure()
{
    // Launch while `home` is hidden: the first capture has no board client, so
    // Platform reports not exposed and the card configures without scheduling
    // anything. Once the map event exposes the board, one activation starts the
    // interval and runs the card exactly once, never a catch-up burst.
    Harness en(QStringLiteral("en"));
    en.platform->setBoardExposed(false);
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();
    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("commandCard")) != nullptr);
    QCOMPARE(card->property("widgetId").toString(), id);

    int starts = 0;
    QObject::connect(en.command.get(), &CommandService::statesChanged, [&en, &starts, id] {
        if (en.command->stateFor(id).value(QStringLiteral("status")).toString()
            == QLatin1String("running")) {
            ++starts;
        }
    });

    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("command"), QStringLiteral("printf \"ready\"")},
                           {QStringLiteral("interval"), 30},
                           {QStringLiteral("format"), QStringLiteral("text")}}));

    QTRY_COMPARE(en.window->property("servicesActive").toBool(), false);
    QTest::qWait(300);
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("status")).toString(),
             QStringLiteral("idle"));
    QCOMPARE(starts, 0);

    // The card has one interval timer and it has not been started. Its interval is
    // applied on activation, so the pinned value is checked after the flip.
    const QList<QTimer *> timers = en.command->findChildren<QTimer *>();
    QCOMPARE(timers.size(), 1);
    QTimer *intervalTimer = timers.constFirst();
    QVERIFY(!intervalTimer->isActive());

    en.platform->setBoardExposed(true);
    QTRY_COMPARE(en.window->property("servicesActive").toBool(), true);
    QTRY_VERIFY(intervalTimer->isActive());
    QCOMPARE(intervalTimer->interval(), 30 * 1000);
    QTRY_COMPARE_WITH_TIMEOUT(starts, 1, 8000);
    QTRY_COMPARE_WITH_TIMEOUT(
        en.command->stateFor(id).value(QStringLiteral("status")).toString(),
        QStringLiteral("ok"), 8000);
    QCOMPARE(en.command->stateFor(id).value(QStringLiteral("output")).toString(),
             QStringLiteral("ready"));

    // One run for the activation; the periodic timer does not replay intervals
    // that elapsed while the board was hidden.
    QTest::qWait(500);
    QCOMPARE(starts, 1);
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::kj5LayoutCacheAndCommandSurviveRestart()
{
    // KJ5: F2-style move and resize, quit, relaunch. Geometry and settings survive,
    // the weather card hydrates its cache before any request, and the command runs
    // exactly once on the new launch.
    QString weatherId;
    QString commandId;
    QString fetchedAt;
    int weatherIndex = -1;
    int commandIndex = -1;
    QVariantMap weatherBefore;
    QVariantMap commandBefore;
    {
        Harness en(QStringLiteral("en"));
        en.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));
        QVERIFY(en.load());

        while (en.board->rowCount() > 0)
            QVERIFY(en.board->removeWidget(0));
        QTest::qWait(50);

        weatherIndex = en.board->addWidget(QStringLiteral("weather"));
        QVERIFY(weatherIndex >= 0);
        weatherId = en.board->widgetAt(weatherIndex).value(QStringLiteral("id")).toString();
        QVERIFY(seedWeatherCache(weatherId, 35.70, 51.42, 4.3, 3, 60)); // fresh, no request

        commandIndex = en.board->addWidget(QStringLiteral("command"));
        QVERIFY(commandIndex >= 0);
        commandId = en.board->widgetAt(commandIndex).value(QStringLiteral("id")).toString();

        QVERIFY(en.board->setWidgetSettings(
            weatherIndex, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                                      {QStringLiteral("latitude"), 35.70},
                                      {QStringLiteral("longitude"), 51.42}}));
        QVERIFY(en.board->setWidgetSettings(
            commandIndex,
            QVariantMap{{QStringLiteral("command"), QStringLiteral("printf \"build ok\"")},
                        {QStringLiteral("interval"), 30},
                        {QStringLiteral("format"), QStringLiteral("text")}}));

        QObject *weatherCard = nullptr;
        QObject *commandCard = nullptr;
        QTRY_VERIFY((weatherCard = en.child("weatherCard")) != nullptr);
        QTRY_VERIFY((commandCard = en.child("commandCard")) != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(weatherCard->property("hasData").toBool(), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(
            en.command->stateFor(commandId).value(QStringLiteral("status")).toString(),
            QStringLiteral("ok"), 8000);
        fetchedAt =
            en.weather->readingFor(weatherId).value(QStringLiteral("fetchedAtIso")).toString();
        QVERIFY(!fetchedAt.isEmpty());

        // What a user does in F2: move both cards and resize them, then quit (the
        // app flushes the debounced layout on close; the test writes the same
        // thing).
        QVERIFY(en.board->moveWidget(weatherIndex, 0, 5));
        QVERIFY(en.board->resizeWidget(weatherIndex, 5, 3));
        QVERIFY(en.board->moveWidget(commandIndex, 6, 5));
        QVERIFY(en.board->resizeWidget(commandIndex, 5, 3));
        weatherBefore = en.board->widgetAt(weatherIndex);
        commandBefore = en.board->widgetAt(commandIndex);
        en.config->setLayouts(en.board->layouts());
        QVERIFY(en.config->save());
    } // the first process is gone before the relaunch, as a quit would leave it

    // Relaunch: a fresh engine, Config, models and QML.
    int starts = 0;
    Harness relaunched(QStringLiteral("en"));
    relaunched.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));
    QObject::connect(relaunched.command.get(), &CommandService::statesChanged,
                     [&relaunched, &starts, &commandId] {
                         if (relaunched.command->stateFor(commandId)
                                 .value(QStringLiteral("status")).toString()
                             == QLatin1String("running"))
                             ++starts;
                     });
    QVERIFY(relaunched.load());

    QVariantMap relaunchedState;
    QElapsedTimer relaunchWait;
    relaunchWait.start();
    do {
        relaunchedState = relaunched.command->stateFor(commandId);
        if (relaunchedState.value(QStringLiteral("status")).toString() == QLatin1String("ok"))
            break;
        QTest::qWait(50);
    } while (relaunchWait.elapsed() < 8000);
    QVERIFY2(relaunchedState.value(QStringLiteral("status")).toString()
                 == QLatin1String("ok"),
             qPrintable(relaunchedState.value(QStringLiteral("message")).toString()));
    QTest::qWait(300);
    QCOMPARE(starts, 1);
    QCOMPARE(relaunched.command->stateFor(commandId).value(QStringLiteral("output")).toString(),
             QStringLiteral("build ok"));

    const QVariantMap weatherAfter = relaunched.board->widgetAt(weatherIndex);
    const QVariantMap commandAfter = relaunched.board->widgetAt(commandIndex);
    for (const char *key : {"id", "type", "col", "row", "colSpan", "rowSpan"})
        QCOMPARE(weatherAfter.value(QString::fromLatin1(key)),
                 weatherBefore.value(QString::fromLatin1(key)));
    for (const char *key : {"id", "type", "col", "row", "colSpan", "rowSpan"})
        QCOMPARE(commandAfter.value(QString::fromLatin1(key)),
                 commandBefore.value(QString::fromLatin1(key)));
    QCOMPARE(weatherAfter.value(QStringLiteral("settings")).toMap(),
             weatherBefore.value(QStringLiteral("settings")).toMap());
    QCOMPARE(commandAfter.value(QStringLiteral("settings")).toMap(),
             commandBefore.value(QStringLiteral("settings")).toMap());

    // R1: setLocation() hydrated the cache before the refused port was asked, so
    // the same reading and fetch time are on screen again.
    QObject *card = nullptr;
    QTRY_VERIFY((card = relaunched.child("weatherCard")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("hasData").toBool(), 5000);
    QCOMPARE(relaunched.weather->readingFor(weatherId)
                 .value(QStringLiteral("fetchedAtIso")).toString(),
             fetchedAt);
    QVERIFY2(relaunched.qmlWarnings.isEmpty(),
             qPrintable(relaunched.qmlWarnings.join(QLatin1Char('\n'))));
}

// KJ6: a Persian day cell's accessible name localizes the event count through the
// board's locale digits, not through Qt's own %n substitution (which follows the
// process locale, not the board's). A screen reader must hear ۱ رویداد, never 1.
void TestKernel::kj6PersianDayCellNamesTheEventCountInPersianDigits()
{
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());
    fa.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));

    while (fa.board->rowCount() > 0)
        QVERIFY(fa.board->removeWidget(0));
    QTest::qWait(50);

    // Generated scratch data, never a committed date-pinned fixture: one all-day
    // event three days out, so that day's cell counts exactly one. The guard
    // removes it even when an assertion fails mid-test.
    const QDate eventDate = QDate::currentDate().addDays(3);
    const QString directory = fa.config->calendarPaths().value(0);
    QVERIFY(!directory.isEmpty());
    QDir().mkpath(directory);
    const QString scratchPath = directory + QStringLiteral("/kernel-fa-count.ics");
    const auto scratchGuard = qScopeGuard([&scratchPath]() { QFile::remove(scratchPath); });

    QByteArray ics("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                   "PRODID:-//Meez//Kernel fa count//EN\r\n"
                   "BEGIN:VEVENT\r\nUID:kernel-fa-count\r\n"
                   "DTSTAMP:20260101T000000Z\r\n"
                   "DTSTART;VALUE=DATE:");
    ics += eventDate.toString(QStringLiteral("yyyyMMdd")).toUtf8();
    ics += "\r\nDTEND;VALUE=DATE:";
    ics += eventDate.addDays(1).toString(QStringLiteral("yyyyMMdd")).toUtf8();
    ics += "\r\nSUMMARY:Scratch count\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
    QVERIFY(writeBytes(scratchPath, ics));

    QVERIFY(fa.board->addWidget(QStringLiteral("calendar")) >= 0);
    QObject *card = nullptr;
    QTRY_VERIFY((card = fa.child("calendarCard")) != nullptr);
    QTRY_COMPARE(fa.children("calendarDayCell").size(), 42);
    QCOMPARE(card->property("system").toString(), QStringLiteral("jalali"));

    const QString iso = eventDate.toString(Qt::ISODate);
    card->setProperty("anchorIso", iso);
    card->setProperty("selectedIso", iso);

    QObject *cell = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(([&]() {
                                 for (QObject *candidate : fa.children("calendarDayCell")) {
                                     const QVariantMap model =
                                         candidate->property("modelData").toMap();
                                     if (model.value(QStringLiteral("iso")).toString() == iso
                                         && model.value(QStringLiteral("eventCount")).toInt()
                                                == 1) {
                                         cell = candidate;
                                         return true;
                                     }
                                 }
                                 return false;
                             })(),
                             8000);
    QCOMPARE(cell->property("modelData").toMap().value(QStringLiteral("eventCount")).toInt(), 1);

    const QString name = accessibleNameOf(cell);
    QVERIFY2(!name.isEmpty(), "the day cell has no accessible name");
    QVERIFY2(name.contains(fa.locale->dayLabel(iso, QStringLiteral("jalali"))),
             qPrintable(name));
    // «۱ رویداد»: Persian digit, Persian noun.
    QVERIFY2(name.contains(QStringLiteral("\u06F1 \u0631\u0648\u06CC\u062F\u0627\u062F")),
             qPrintable(name));
    // The ASCII count is what Qt's own %n substitution produced; it must be gone.
    QVERIFY2(!name.contains(QStringLiteral("1 \u0631\u0648\u06CC\u062F\u0627\u062F")),
             qPrintable(name));
    QVERIFY2(!name.contains(QStringLiteral("1 event")), qPrintable(name));

    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::kj6PersianDataStaysPersianAndBytes()
{
    // KJ6: the Persian board renders translated condition and labels with Persian
    // digits, while the command's stdout bytes and the weather cache stay data.
    Harness fa(QStringLiteral("fa"));
    fa.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));
    QVERIFY(fa.load());

    while (fa.board->rowCount() > 0)
        QVERIFY(fa.board->removeWidget(0));
    QTest::qWait(50);

    const int weatherIndex = fa.board->addWidget(QStringLiteral("weather"));
    QVERIFY(weatherIndex >= 0);
    const QString weatherId =
        fa.board->widgetAt(weatherIndex).value(QStringLiteral("id")).toString();
    QVERIFY(seedWeatherCache(weatherId, 35.70, 51.42, 4.3, 3, 7200));
    QVERIFY(fa.board->setWidgetSettings(
        weatherIndex, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                                  {QStringLiteral("latitude"), 35.70},
                                  {QStringLiteral("longitude"), 51.42}}));

    const QString persianOutput = QStringLiteral("\u06F1\u06F2"); // ۱۲
    const int commandIndex = fa.board->addWidget(QStringLiteral("command"));
    QVERIFY(commandIndex >= 0);
    const QString commandId =
        fa.board->widgetAt(commandIndex).value(QStringLiteral("id")).toString();
    QVERIFY(fa.board->setWidgetSettings(
        commandIndex,
        QVariantMap{{QStringLiteral("command"),
                     QStringLiteral("printf \"%1\"").arg(persianOutput)},
                    {QStringLiteral("interval"), 30},
                    {QStringLiteral("format"), QStringLiteral("text")}}));

    QObject *weatherCard = nullptr;
    QObject *commandCard = nullptr;
    QTRY_VERIFY((weatherCard = fa.child("weatherCard")) != nullptr);
    QTRY_VERIFY((commandCard = fa.child("commandCard")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(weatherCard->property("hasData").toBool(), 5000);
    // The seeded reading is older than the reuse window, so the refused request
    // must mark it stale before the offline line can be asserted.
    QTRY_VERIFY_WITH_TIMEOUT(weatherCard->property("stale").toBool(), 8000);

    QObject *weatherTitle = nullptr;
    QObject *temperature = nullptr;
    QObject *condition = nullptr;
    QObject *fetched = nullptr;
    QObject *age = nullptr;
    QObject *offline = nullptr;
    QObject *commandTitle = nullptr;
    QTRY_VERIFY((weatherTitle = fa.child("weatherTitle")) != nullptr);
    QTRY_VERIFY((temperature = fa.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((condition = fa.child("weatherCondition")) != nullptr);
    QTRY_VERIFY((fetched = fa.child("weatherFetched")) != nullptr);
    QTRY_VERIFY((age = fa.child("weatherAge")) != nullptr);
    QTRY_VERIFY((offline = fa.child("weatherOffline")) != nullptr);
    QTRY_VERIFY((commandTitle = fa.child("commandTitle")) != nullptr);

    QCOMPARE(weatherTitle->property("text").toString(),
             QStringLiteral("\u0622\u0628\u200C\u0648\u0647\u0648\u0627")); // آب‌وهوا
    QCOMPARE(condition->property("text").toString(),
             QStringLiteral("\u0627\u0628\u0631\u06CC")); // ابری
    QCOMPARE(commandTitle->property("text").toString(),
             QStringLiteral("\u0641\u0631\u0645\u0627\u0646")); // فرمان

    const QString temperatureText = temperature->property("text").toString();
    QVERIFY2(containsPersian(temperatureText), qPrintable(temperatureText));
    for (const QChar character : temperatureText) {
        if (character.isDigit())
            QVERIFY2(character.unicode() >= 0x06F0 && character.unicode() <= 0x06F9,
                     qPrintable(temperatureText));
    }
    QVERIFY2(containsPersian(fetched->property("text").toString()),
             qPrintable(fetched->property("text").toString()));
    QVERIFY2(containsPersian(age->property("text").toString()),
             qPrintable(age->property("text").toString()));
    QVERIFY2(offline->property("visible").toBool(), "the Persian stale card lost its offline line");
    QVERIFY2(containsPersian(offline->property("text").toString()),
             qPrintable(offline->property("text").toString()));

    QTRY_COMPARE_WITH_TIMEOUT(
        fa.command->stateFor(commandId).value(QStringLiteral("status")).toString(),
        QStringLiteral("ok"), 8000);
    QCOMPARE(commandCard->property("output").toString(), persianOutput);
    QCOMPARE(commandCard->property("output").toString().toUtf8(), persianOutput.toUtf8());
    for (const QChar character : commandCard->property("output").toString()) {
        if (character.isDigit())
            QVERIFY2(character.unicode() >= 0x06F0 && character.unicode() <= 0x06F9,
                     qPrintable(commandCard->property("output").toString()));
    }
    QVERIFY2(fa.qmlWarnings.isEmpty(), qPrintable(fa.qmlWarnings.join(QLatin1Char('\n'))));
}

// KJ7: once a reading exists, the card is one named group whose name is the
// reading itself. Orca announces the temperature, condition and age with the
// place, not just the label a sighted user already reads in the header.
void TestKernel::kj7WeatherAccessibleNameCarriesTheReading()
{
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());
    en.weather->setApiBase(QUrl(QStringLiteral("http://127.0.0.1:1/v1/forecast")));

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    const int index = en.board->addWidget(QStringLiteral("weather"));
    QVERIFY(index >= 0);
    const QString id = en.board->widgetAt(index).value(QStringLiteral("id")).toString();
    QVERIFY(seedWeatherCache(id, 35.70, 51.42, 4.3, 3, 7200)); // cloudy, 2 h old
    QVERIFY(en.board->setWidgetSettings(
        index, QVariantMap{{QStringLiteral("label"), QStringLiteral("Tehran")},
                           {QStringLiteral("latitude"), 35.70},
                           {QStringLiteral("longitude"), 51.42}}));

    QObject *card = nullptr;
    QTRY_VERIFY((card = en.child("weatherCard")) != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(card->property("hasData").toBool(), 5000);

    QObject *temperature = nullptr;
    QObject *condition = nullptr;
    QTRY_VERIFY((temperature = en.child("weatherTemperature")) != nullptr);
    QTRY_VERIFY((condition = en.child("weatherCondition")) != nullptr);
    const QString temperatureText = temperature->property("text").toString();
    const QString conditionText = condition->property("text").toString();
    QCOMPARE(temperatureText, QStringLiteral("4.3\u00B0"));
    QCOMPARE(conditionText, QStringLiteral("Cloudy"));

    const QString name = accessibleNameOf(card);
    QVERIFY2(name.contains(QStringLiteral("Tehran")), qPrintable(name));
    QVERIFY2(name.contains(temperatureText), qPrintable(name));
    QVERIFY2(name.contains(conditionText), qPrintable(name));
    QVERIFY2(name != QStringLiteral("Tehran"),
             "the card's accessible name is still merely its label");

    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::kj7AccessibleTreeAndKeyboardJourney()
{
    // KJ7: the screen-reader tree names the cards, the day grid is one tab stop
    // and roves in the visual direction, and the settings form holds Tab.
    Harness en(QStringLiteral("en"));
    QVERIFY(en.load());

    while (en.board->rowCount() > 0)
        QVERIFY(en.board->removeWidget(0));
    QTest::qWait(50);

    QVERIFY(en.board->addWidget(QStringLiteral("calendar")) >= 0);
    QVERIFY(en.board->addWidget(QStringLiteral("weather")) >= 0);
    const int weatherIndex = en.board->addWidget(QStringLiteral("command"));
    QVERIFY(weatherIndex >= 0);

    QTRY_VERIFY(en.child("calendarCard") != nullptr);
    QTRY_VERIFY(en.child("weatherCard") != nullptr);
    QTRY_VERIFY(en.child("commandCard") != nullptr);

    QAccessibleInterface *rootIface = QAccessible::queryAccessibleInterface(en.window);
    QVERIFY(rootIface != nullptr);
    QStringList names;
    collectAccessibleNames(rootIface, &names);
    for (const char *expected : {"Board", "Weather", "Command"}) {
        QVERIFY2(names.contains(QString::fromLatin1(expected)),
                 qPrintable(QStringLiteral("the accessible tree has no \"%1\": %2")
                                .arg(QString::fromLatin1(expected), names.join(QLatin1String(", ")))));
    }
    QObject *calendarCard = en.child("calendarCard");
    QVERIFY(calendarCard != nullptr);
    QVERIFY(!accessibleNameOf(calendarCard).isEmpty());
    QVERIFY(!accessibleNameOf(en.child("weatherCard")).isEmpty());
    QVERIFY(!accessibleNameOf(en.child("commandCard")).isEmpty());

    // No visible tab stop may be unnamed.
    QStringList unnamed;
    std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        if (item->activeFocusOnTab() && item->isVisible() && item->isEnabled()
            && accessibleNameOf(item).isEmpty()) {
            unnamed.append(QString::fromLatin1(item->metaObject()->className())
                           + QLatin1Char('/') + item->objectName());
        }
        for (QQuickItem *kid : item->childItems())
            walk(kid);
    };
    walk(en.window->contentItem());
    QVERIFY2(unnamed.isEmpty(), qPrintable(unnamed.join(QLatin1Char('\n'))));

    // One tab stop in the 42-cell grid, on the selected day, and the arrows are a
    // visual step (right is the next day in LTR).
    QTRY_COMPARE(en.children("calendarDayCell").size(), 42);
    const auto tabStops = [&]() {
        QList<QObject *> stops;
        for (QObject *cell : en.children("calendarDayCell")) {
            if (cell->property("activeFocusOnTab").toBool())
                stops.append(cell);
        }
        return stops;
    };
    QCOMPARE(tabStops().size(), 1);
    QVERIFY(tabStops().first()->property("isSelected").toBool());

    calendarCard->setProperty("anchorIso", QStringLiteral("2026-12-22"));
    calendarCard->setProperty("selectedIso", QStringLiteral("2026-12-22"));
    QObject *label = en.child("calendarMonthLabel");
    QVERIFY(label != nullptr);
    QTRY_COMPARE(label->property("text").toString(), QStringLiteral("December 2026"));

    QQuickItem *cell = nullptr;
    for (QObject *candidate : en.children("calendarDayCell")) {
        if (candidate->property("isSelected").toBool())
            cell = qobject_cast<QQuickItem *>(candidate);
    }
    QVERIFY(cell != nullptr);
    cell->forceActiveFocus();
    QTRY_VERIFY(cell->hasActiveFocus());
    QTest::keyClick(en.window, Qt::Key_Right);
    QTRY_COMPARE(calendarCard->property("selectedIso").toString(), QStringLiteral("2026-12-23"));
    QTest::keyClick(en.window, Qt::Key_Left);
    QTRY_COMPARE(calendarCard->property("selectedIso").toString(), QStringLiteral("2026-12-22"));
    QCOMPARE(tabStops().size(), 1);

    // The open settings form is a real trap: ten Tabs and five Backtabs stay in
    // the panel, and no card behind the dim is reachable.
    QObject *board = en.child("board");
    QVERIFY(board != nullptr);
    board->setProperty("editing", true);
    QTRY_VERIFY(board->property("editing").toBool());
    const int settingsIndex = indexOfWidgetType(en.board.get(), QStringLiteral("command"));
    QVERIFY(settingsIndex >= 0);
    QVERIFY(QMetaObject::invokeMethod(board, "openSettings", Q_ARG(QVariant, settingsIndex)));

    QObject *panel = nullptr;
    QTRY_VERIFY((panel = en.child("settingsPanel")) != nullptr);
    QQuickItem *panelItem = qobject_cast<QQuickItem *>(panel);
    QVERIFY(panelItem != nullptr);
    const auto focusInside = [&]() {
        QQuickItem *item = en.window->activeFocusItem();
        return item != nullptr && isInside(item, panelItem);
    };
    QTRY_VERIFY(focusInside());
    for (int step = 0; step < 10; ++step) {
        QTest::keyClick(en.window, Qt::Key_Tab);
        QVERIFY2(focusInside(), "Tab left the open settings form");
    }
    for (int step = 0; step < 5; ++step) {
        QTest::keyClick(en.window, Qt::Key_Backtab);
        QVERIFY2(focusInside(), "Shift+Tab left the open settings form");
    }

    QTest::keyClick(en.window, Qt::Key_Escape);
    QTRY_VERIFY(en.child("settingsPanel") == nullptr);
    board->setProperty("editing", false);
    QTRY_VERIFY(!board->property("editing").toBool());
    QVERIFY2(en.qmlWarnings.isEmpty(), qPrintable(en.qmlWarnings.join(QLatin1Char('\n'))));
}

void TestKernel::cleanup()
{
    if (m_en && m_en->config)
        m_en->config->setLocale(QStringLiteral("en"));
    QGuiApplication::setLayoutDirection(Qt::LeftToRight);
}

// ---- main -------------------------------------------------------------------

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());
    qputenv("XDG_RUNTIME_DIR", sandbox.filePath(QStringLiteral("runtime")).toUtf8());
    QDir().mkpath(sandbox.filePath(QStringLiteral("runtime")));

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setOrganizationName(QString());
    QGuiApplication::setApplicationVersion(QStringLiteral("kernel-test"));

    // meez_core is static: reference the resource initializer so qrc:/qml/Main.qml
    // is linked into this binary exactly as it is into meez.
    Q_INIT_RESOURCE(qml);

    TestKernel test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_kernel.moc"
