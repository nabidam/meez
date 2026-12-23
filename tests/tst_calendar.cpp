#include "services/CalendarService.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QVariantMap>
#include <QtTest>

#include <ctime>

// The read-only calendar behind the Agenda and Calendar cards: dedupe across
// sources (R8), local-day grouping and local ISO values (R8, R9), the 42-cell
// month (R10), and the recurrence/exception/broken-file behaviour (R8). Every
// fixture is written into a QTemporaryDir; no real calendar path is touched.
class TestCalendar : public QObject
{
    Q_OBJECT

private slots:
    void duplicateFilesMergeOnce();
    void directoryAndFileConfiguredTwiceMergeOnce();
    void timedEventUsesLocalDay();
    void timedEventCrossesLocalMidnight();
    void allDayMultiDayIsInclusiveAndDateOnly();
    void agendaRejectsInvalidFromAndOrders();
    void monthViewHas42CellsAndMarksLocalDay();
    void exdateIsExcluded();
    void recurrenceIdReplacesOneOccurrence();
    void malformedFileIsIsolated();
    void setActiveRefreshesOnlyOnATransition();
};

namespace {

QString stampUtc(const QDate &date, const QTime &time)
{
    return date.toString(QStringLiteral("yyyyMMdd")) + QLatin1Char('T')
           + time.toString(QStringLiteral("hhmmss")) + QLatin1Char('Z');
}

QString stampDate(const QDate &date)
{
    return date.toString(QStringLiteral("yyyyMMdd"));
}

QString eventBlock(const QString &uid, const QString &start, const QString &end,
                   const QString &summary, const QString &extra = QString())
{
    return QStringLiteral("BEGIN:VEVENT\r\nUID:%1\r\nDTSTAMP:20260101T000000Z\r\n"
                          "%2%3SUMMARY:%4\r\n%5END:VEVENT\r\n")
        .arg(uid, start, end, summary, extra);
}

QString writeCalendar(const QString &directory, const QString &name, const QString &events)
{
    QDir().mkpath(directory);
    QFile file(directory + QLatin1Char('/') + name);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    file.write(QStringLiteral("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                              "PRODID:-//Meez//Calendar test//EN\r\n")
                   .toUtf8());
    file.write(events.toUtf8());
    file.write(QStringLiteral("END:VCALENDAR\r\n").toUtf8());
    file.close();
    return file.fileName();
}

// The 10th of the current month: inside the cache window, and its next local day
// is still in the same Gregorian month, so monthView() sees both cells.
QDate baseDay()
{
    const QDate today = QDate::currentDate();
    return QDate(today.year(), today.month(), 10);
}

QStringList titles(const QVariantList &events)
{
    QStringList result;
    for (const QVariant &value : events)
        result.append(value.toMap().value(QStringLiteral("title")).toString());
    return result;
}

QString isoValue(const QVariantList &events, int index, const char *key)
{
    return events.value(index).toMap().value(QString::fromLatin1(key)).toString();
}

QDateTime parsedLocal(const QString &iso)
{
    const QDateTime parsed = QDateTime::fromString(iso, Qt::ISODate);
    return parsed.toLocalTime();
}

} // namespace

void TestCalendar::duplicateFilesMergeOnce()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QString events = eventBlock(
        QStringLiteral("same-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(10, 0))),
        QStringLiteral("Shared"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("a.ics"), events).isEmpty());
    // Byte-identical: the same event reachable through two files.
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("b.ics"), events).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);
    QVERIFY(service.lastError().isEmpty());

    const QVariantList day = service.eventsForDay(base.toString(Qt::ISODate));
    QCOMPARE(titles(day), QStringList{QStringLiteral("Shared")});

    const QVariantList groups = service.agenda(base.toString(Qt::ISODate), 1);
    QCOMPARE(groups.size(), 1);
    QCOMPARE(titles(groups.at(0).toMap().value(QStringLiteral("events")).toList()),
             QStringList{QStringLiteral("Shared")});
}

void TestCalendar::directoryAndFileConfiguredTwiceMergeOnce()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QString path = writeCalendar(
        temp.path(), QStringLiteral("work.ics"),
        eventBlock(QStringLiteral("work-uid"),
                   QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(11, 0))),
                   QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(12, 0))),
                   QStringLiteral("Work")));
    QVERIFY(!path.isEmpty());

    // A normal config: the directory, then one file inside it.
    CalendarService service({temp.path(), path});
    QCOMPARE(service.eventCount(), 1);
    QCOMPARE(titles(service.eventsForDay(base.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Work")});
}

void TestCalendar::timedEventUsesLocalDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QDateTime zoneStart(base, QTime(21, 0), QTimeZone("America/New_York"));
    const QDateTime expected = zoneStart.toLocalTime();
    // 21:00 in New York is the next day in UTC, which is this test's local zone.
    QVERIFY(expected.date() != base);
    QVERIFY(expected.date() == base.addDays(1));

    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("zone.ics"),
                 eventBlock(QStringLiteral("zone-uid"),
                            QStringLiteral("DTSTART;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T210000")),
                            QStringLiteral("DTEND;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T220000")),
                            QStringLiteral("Zone"))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);

    // Grouped by the local day, not by the event zone's day or the UTC date.
    QVERIFY(service.eventsForDay(base.toString(Qt::ISODate)).isEmpty());

    const QVariantList localDay = service.eventsForDay(expected.date().toString(Qt::ISODate));
    QCOMPARE(titles(localDay), QStringList{QStringLiteral("Zone")});
    QCOMPARE(isoValue(localDay, 0, "dayIso"), expected.date().toString(Qt::ISODate));

    const QString startIso = isoValue(localDay, 0, "startIso");
    const QDateTime parsed = QDateTime::fromString(startIso, Qt::ISODate);
    QVERIFY(parsed.isValid());
    QVERIFY(parsed.timeSpec() != Qt::LocalTime); // the ISO value carries its offset
    QCOMPARE(parsed.offsetFromUtc(), expected.offsetFromUtc());
    QCOMPARE(parsed.toSecsSinceEpoch(), expected.toSecsSinceEpoch());
    QCOMPARE(parsedLocal(startIso).time(), expected.time());

    const QString endIso = isoValue(localDay, 0, "endIso");
    QCOMPARE(parsedLocal(endIso).time(), expected.addSecs(3600).time());
}

void TestCalendar::timedEventCrossesLocalMidnight()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("late.ics"),
                 eventBlock(QStringLiteral("late-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(23, 30))),
                            QStringLiteral("DTEND:%1\r\n")
                                .arg(stampUtc(base.addDays(1), QTime(0, 30))),
                            QStringLiteral("Late shift"))).isEmpty());

    CalendarService service({temp.path()});

    const QVariantList first = service.eventsForDay(base.toString(Qt::ISODate));
    const QVariantList second = service.eventsForDay(base.addDays(1).toString(Qt::ISODate));
    QCOMPARE(titles(first), QStringList{QStringLiteral("Late shift")});
    QCOMPARE(titles(second), QStringList{QStringLiteral("Late shift")});

    // It covers both local days but stays owned by the day it starts on.
    QCOMPARE(isoValue(first, 0, "dayIso"), base.toString(Qt::ISODate));
    QCOMPARE(isoValue(second, 0, "dayIso"), base.toString(Qt::ISODate));
    QCOMPARE(parsedLocal(isoValue(first, 0, "startIso")).time(), QTime(23, 30));
    QCOMPARE(parsedLocal(isoValue(first, 0, "endIso")).time(), QTime(0, 30));
}

void TestCalendar::allDayMultiDayIsInclusiveAndDateOnly()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    // DTEND is exclusive in iCalendar: three days are covered.
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("all-day.ics"),
                 eventBlock(QStringLiteral("all-day-uid"),
                            QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                            QStringLiteral("DTEND;VALUE=DATE:%1\r\n")
                                .arg(stampDate(base.addDays(3))),
                            QStringLiteral("Offsite"))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);

    const QRegularExpression dateOnly(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));
    for (int offset = 0; offset < 3; ++offset) {
        const QVariantList day = service.eventsForDay(base.addDays(offset).toString(Qt::ISODate));
        QCOMPARE(titles(day), QStringList{QStringLiteral("Offsite")});
        QVERIFY(day.at(0).toMap().value(QStringLiteral("allDay")).toBool());

        // Date-only: no 'T' and no offset suffix, so no zone can shift it.
        const QString startIso = isoValue(day, 0, "startIso");
        const QString endIso = isoValue(day, 0, "endIso");
        QVERIFY2(dateOnly.match(startIso).hasMatch(), qPrintable(startIso));
        QVERIFY2(dateOnly.match(endIso).hasMatch(), qPrintable(endIso));
        QCOMPARE(startIso, base.toString(Qt::ISODate));
        QCOMPARE(endIso, base.addDays(2).toString(Qt::ISODate));
    }

    QVERIFY(service.eventsForDay(base.addDays(3).toString(Qt::ISODate)).isEmpty());
}

void TestCalendar::agendaRejectsInvalidFromAndOrders()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QString events;
    events += eventBlock(QStringLiteral("agenda-all-day"),
                         QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                         QStringLiteral("DTEND;VALUE=DATE:%1\r\n").arg(stampDate(base.addDays(1))),
                         QStringLiteral("All day"));
    events += eventBlock(QStringLiteral("agenda-late"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(15, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(16, 0))),
                         QStringLiteral("Late"));
    events += eventBlock(QStringLiteral("agenda-early"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(10, 0))),
                         QStringLiteral("Early"));
    events += eventBlock(QStringLiteral("agenda-later-day"),
                         QStringLiteral("DTSTART:%1\r\n")
                             .arg(stampUtc(base.addDays(2), QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n")
                             .arg(stampUtc(base.addDays(2), QTime(10, 0))),
                         QStringLiteral("Later day"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("agenda.ics"), events).isEmpty());

    CalendarService service({temp.path()});

    // No second clock: an unparseable start is an empty agenda, not "today".
    QVERIFY(service.agenda(QStringLiteral("not-a-date"), 7).isEmpty());
    QVERIFY(service.agenda(QString(), 7).isEmpty());

    const QVariantList groups = service.agenda(base.toString(Qt::ISODate), 5);
    QCOMPARE(groups.size(), 2); // base + 2, the empty day between is omitted
    QCOMPARE(groups.at(0).toMap().value(QStringLiteral("dayIso")).toString(),
             base.toString(Qt::ISODate));
    QCOMPARE(groups.at(1).toMap().value(QStringLiteral("dayIso")).toString(),
             base.addDays(2).toString(Qt::ISODate));

    // All-day first, then timed by start time.
    QCOMPARE(titles(groups.at(0).toMap().value(QStringLiteral("events")).toList()),
             (QStringList{QStringLiteral("All day"), QStringLiteral("Early"),
                          QStringLiteral("Late")}));
}

void TestCalendar::monthViewHas42CellsAndMarksLocalDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("month.ics"),
                 eventBlock(QStringLiteral("month-uid"),
                            QStringLiteral("DTSTART;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T210000")),
                            QStringLiteral("DTEND;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T220000")),
                            QStringLiteral("Month event"))).isEmpty());

    CalendarService service({temp.path()});
    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    const QVariantMap view =
        service.monthView(base.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);

    const QVariantList cells = view.value(QStringLiteral("cells")).toList();
    QCOMPARE(cells.size(), 42);
    QCOMPARE(view.value(QStringLiteral("year")).toInt(), base.year());
    QCOMPARE(view.value(QStringLiteral("month")).toInt(), base.month());

    const QString localDay = base.addDays(1).toString(Qt::ISODate);
    int localDayCount = -1;
    int eventZoneDayCount = -1;
    for (const QVariant &value : cells) {
        const QVariantMap cell = value.toMap();
        const QString iso = cell.value(QStringLiteral("iso")).toString();
        if (iso == localDay)
            localDayCount = cell.value(QStringLiteral("eventCount")).toInt();
        if (iso == base.toString(Qt::ISODate))
            eventZoneDayCount = cell.value(QStringLiteral("eventCount")).toInt();
    }
    QCOMPARE(localDayCount, 1);
    QCOMPARE(eventZoneDayCount, 0);
}

void TestCalendar::exdateIsExcluded()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    // Three weekly occurrences, the middle one excluded.
    const QDate first = QDate::currentDate().addDays(-7);
    const QDate second = QDate::currentDate();
    const QDate third = QDate::currentDate().addDays(7);
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("weekly.ics"),
                 eventBlock(QStringLiteral("weekly-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(first, QTime(10, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(first, QTime(11, 0))),
                            QStringLiteral("Weekly"),
                            QStringLiteral("RRULE:FREQ=WEEKLY;COUNT=3\r\nEXDATE:%1\r\n")
                                .arg(stampUtc(second, QTime(10, 0))))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 2);
    QVERIFY(service.eventsForDay(second.toString(Qt::ISODate)).isEmpty());
    QCOMPARE(titles(service.eventsForDay(first.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Weekly")});
    QCOMPARE(titles(service.eventsForDay(third.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Weekly")});
}

void TestCalendar::recurrenceIdReplacesOneOccurrence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate first = QDate::currentDate().addDays(-7);
    const QDate second = QDate::currentDate();
    QString events = eventBlock(
        QStringLiteral("series-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(first, QTime(10, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(first, QTime(11, 0))),
        QStringLiteral("Series"), QStringLiteral("RRULE:FREQ=WEEKLY;COUNT=3\r\n"));
    // The same UID with a RECURRENCE-ID is one moved occurrence, not a duplicate.
    events += eventBlock(
        QStringLiteral("series-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(second, QTime(12, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(second, QTime(13, 0))),
        QStringLiteral("Moved"),
        QStringLiteral("RECURRENCE-ID:%1\r\n").arg(stampUtc(second, QTime(10, 0))));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("series.ics"), events).isEmpty());

    CalendarService service({temp.path()});

    const QVariantList moved = service.eventsForDay(second.toString(Qt::ISODate));
    QCOMPARE(titles(moved), QStringList{QStringLiteral("Moved")});
    QCOMPARE(parsedLocal(isoValue(moved, 0, "startIso")).time(), QTime(12, 0));

    // The other occurrences are untouched.
    QCOMPARE(titles(service.eventsForDay(first.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Series")});
    QCOMPARE(titles(service.eventsForDay(second.addDays(7).toString(Qt::ISODate))),
             QStringList{QStringLiteral("Series")});
}

void TestCalendar::malformedFileIsIsolated()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("good.ics"),
                 eventBlock(QStringLiteral("good-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(8, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                            QStringLiteral("Good"))).isEmpty());

    QFile broken(temp.path() + QStringLiteral("/broken.ics"));
    QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
    broken.write("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VEVENT\r\n"
                 "UID:broken-uid\r\nSUMMARY:Unterminated\r\n");
    broken.close();

    CalendarService service({temp.path()});
    QVERIFY(!service.lastError().isEmpty());
    QVERIFY(service.lastError().contains(QStringLiteral("broken.ics")));
    QCOMPARE(service.eventCount(), 1);
    QCOMPARE(titles(service.eventsForDay(base.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Good")});
}

void TestCalendar::setActiveRefreshesOnlyOnATransition()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("active.ics"),
                 eventBlock(QStringLiteral("active-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(7, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(8, 0))),
                            QStringLiteral("Active"))).isEmpty());

    CalendarService service({temp.path()});
    QSignalSpy changed(&service, &CalendarService::eventsChanged);

    // A focus change while already active must not reload every file.
    service.setActive(true);
    QCOMPARE(changed.count(), 0);
    service.setActive(false);
    QCOMPARE(changed.count(), 0);
    service.setActive(true);
    QCOMPARE(changed.count(), 1);
}

int main(int argc, char *argv[])
{
    // Local is UTC so the zone assertions cannot depend on the machine running
    // the test; a New York 21:00 event is then the next local day, always.
    qputenv("TZ", "UTC");
    tzset();

    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setApplicationVersion(QStringLiteral("calendar-test"));

    TestCalendar test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calendar.moc"
