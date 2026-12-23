#include "board/BoardModel.h"
#include "board/GridGeometry.h"
#include "core/Config.h"
#include "platform/Platform.h"
#include "services/CalendarService.h"
#include "services/ClockService.h"
#include "services/IconProvider.h"
#include "services/Locale.h"
#include "services/MarkdownRenderer.h"
#include "services/NotesLibrary.h"
#include "services/ShortcutModel.h"
#include "services/TodoFilterModel.h"
#include "services/TodoModel.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QRegularExpression>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVariantMap>
#include <QWheelEvent>
#include <QtTest>

#include <functional>
#include <memory>

// The offscreen kernel journey: the real Config, BoardModel and services drive
// the real qrc QML, so KJ1–KJ5 are walked without a compositor. The live
// Hyprland walkthrough still checks placement, focus and gestures (PLAN §7).
class TestKernel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void kj1LaunchesEnglishLtr();
    void languageButtonWritesTheSetting();
    void kj2AddingNotesCreatesAFile();
    void kj3EditingRendersAndPersists();
    void kj4AgendaShowsIcsEventsOnce();
    void kj4AgendaDaysSettingDrivesTheWindow();
    void kj4AgendaFollowsIcsChanges();
    void agendaRowsAreReadOnlyAndScrollWhileHovered();
    void kj5RemovedNoteSurvivesAndTheNextIdIsFresh();
    void editorRecreatesADeletedNote();
    void agendaEmptyStatesAreDistinct();
    void persianMirrorsAndRendersJalali();
    void cleanup();

private:
    struct Harness
    {
        explicit Harness(const QString &localeCode);

        bool load();
        QObject *child(const char *name) const;
        QList<QObject *> children(const char *name) const;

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

        QQmlApplicationEngine engine;
        QQuickWindow *window = nullptr;
    };

    QString m_notesId;
    QString m_notesMarkdown;
    QString m_timedTitle;
    QString m_fixturePath;
    std::unique_ptr<Harness> m_en;
};

// ---- Harness ---------------------------------------------------------------

TestKernel::Harness::Harness(const QString &localeCode)
    : config(std::make_unique<Config>())
{
    config->load();

    locale = std::make_unique<Locale>(localeCode);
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

    // English stays LTR even on a Persian system; fa mirrors once in GridGeometry
    // and in LayoutMirroring, never on the board root (R5).
    QGuiApplication::setLayoutDirection(locale->rtl() ? Qt::RightToLeft : Qt::LeftToRight);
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
    context->setContextProperty(QStringLiteral("theme"), theme);

    QObject::connect(&engine, &QQmlApplicationEngine::warnings, [](const QList<QQmlError> &errors) {
        for (const QQmlError &error : errors)
            qWarning().noquote() << "QML:" << error.toString();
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
    QTest::qWait(50);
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

void TestKernel::kj1LaunchesEnglishLtr()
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

void TestKernel::kj2AddingNotesCreatesAFile()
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

void TestKernel::kj3EditingRendersAndPersists()
{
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

void TestKernel::kj4AgendaShowsIcsEventsOnce()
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

void TestKernel::kj4AgendaDaysSettingDrivesTheWindow()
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

void TestKernel::kj4AgendaFollowsIcsChanges()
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

void TestKernel::kj5RemovedNoteSurvivesAndTheNextIdIsFresh()
{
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

void TestKernel::persianMirrorsAndRendersJalali()
{
    // An unknown language is refused without changing the stored value.
    QVERIFY(!m_en->config->setLocale(QStringLiteral("de")));
    QCOMPARE(m_en->config->locale(), QStringLiteral("en"));

    // The switch is persisted and applies on restart: this is a fresh engine.
    QVERIFY(m_en->config->setLocale(QStringLiteral("fa")));
    Harness fa(QStringLiteral("fa"));
    QVERIFY(fa.load());

    QCOMPARE(fa.locale->code(), QStringLiteral("fa"));
    QVERIFY(fa.locale->rtl());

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

    QGuiApplication::setLayoutDirection(Qt::LeftToRight);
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
