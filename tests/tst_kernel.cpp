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
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVariantMap>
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
    void kj5RemovedNoteSurvivesAndTheNextIdIsFresh();
    void editorRecreatesADeletedNote();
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
    QVERIFY(!fixtureCalendar(directory, QDate::currentDate(), m_timedTitle).isEmpty());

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
