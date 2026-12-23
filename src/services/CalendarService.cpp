#include "services/CalendarService.h"

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Event>
#include <KCalendarCore/ICalFormat>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/OccurrenceIterator>

#include <QCalendar>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QStandardPaths>
#include <QTime>
#include <QTimer>
#include <QTimeZone>

#include <algorithm>

namespace {

// The cached window. A year back covers a late event still shown on a day view;
// two years forward covers month navigation without expanding a decade of a daily
// recurrence (R11's budget).
constexpr int kPastDays = 365;
constexpr int kFutureDays = 730;
constexpr int kMinAgendaDays = 1;
constexpr int kMaxAgendaDays = 14;
constexpr int kRefreshIntervalMs = 5 * 60 * 1000;

QString defaultCalendarDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/calendar");
}

QString localIso(const QDateTime &dateTime)
{
    if (!dateTime.isValid())
        return {};
    // Local wall-clock time with its explicit offset, so a card never has to
    // guess which zone a stored occurrence belongs to.
    return dateTime.toOffsetFromUtc(dateTime.offsetFromUtc()).toString(Qt::ISODate);
}

QString isoDay(const QDateTime &dateTime)
{
    return dateTime.isValid() ? dateTime.date().toString(Qt::ISODate) : QString();
}

} // namespace

CalendarService::CalendarService(const QStringList &paths, QObject *parent)
    : QObject(parent)
    , m_paths(paths)
    , m_watcher(new QFileSystemWatcher(this))
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(kRefreshIntervalMs);
    m_timer->setTimerType(Qt::CoarseTimer);
    connect(m_timer, &QTimer::timeout, this, &CalendarService::refresh);

    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this] { refresh(); });
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { refresh(); });

    m_timer->start();
    load();
}

void CalendarService::refresh()
{
    load();
}

void CalendarService::setActive(bool active)
{
    if (active) {
        // A hidden board can miss watcher updates; catch up when it is shown.
        refresh();
        m_timer->start();
    } else {
        m_timer->stop();
    }
}

void CalendarService::report(const QStringList &errors)
{
    const QString message = errors.join(QStringLiteral("; "));
    if (message == m_lastError)
        return;
    m_lastError = message;
    emit errorChanged();
}

void CalendarService::rebuildWatches()
{
    const QStringList watched = m_watcher->directories() + m_watcher->files();
    if (!watched.isEmpty())
        m_watcher->removePaths(watched);

    for (const QString &path : m_paths) {
        if (!QDir::isAbsolutePath(path))
            continue;
        const QFileInfo info(path);
        if (info.isDir()) {
            m_watcher->addPath(path);
        } else if (info.isFile()) {
            m_watcher->addPath(path);
            m_watcher->addPath(info.absolutePath());
        }
    }
}

void CalendarService::load()
{
    m_events.clear();

    QStringList errors;
    const QString defaultDirectory = defaultCalendarDirectory();

    // One merged calendar: recurrence exceptions (RECURRENCE-ID) are resolved
    // against the calendar that holds the master event.
    KCalendarCore::Calendar::Ptr merged(
        new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));

    for (const QString &configured : m_paths) {
        if (!QDir::isAbsolutePath(configured)
            || configured.split(QLatin1Char('/')).contains(QLatin1String(".."))) {
            errors.append(tr("Calendar path must be absolute: %1").arg(configured));
            continue;
        }

        if (!QFileInfo::exists(configured)) {
            if (QDir::cleanPath(configured) == QDir::cleanPath(defaultDirectory)) {
                // The default directory is ours to create; an explicit path is not.
                QDir().mkpath(configured);
            } else {
                errors.append(tr("Calendar path not found: %1").arg(configured));
                continue;
            }
        }

        const QFileInfo info(configured);
        QStringList files;
        if (info.isDir()) {
            const QStringList entries =
                QDir(configured).entryList({QStringLiteral("*.ics")}, QDir::Files, QDir::Name);
            for (const QString &entry : entries)
                files.append(QDir(configured).filePath(entry));
        } else if (info.isFile()) {
            files.append(configured);
        } else {
            errors.append(tr("Calendar path is not a file or directory: %1").arg(configured));
            continue;
        }

        for (const QString &file : files) {
            KCalendarCore::Calendar::Ptr single(
                new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
            KCalendarCore::ICalFormat format;
            if (!format.load(single, file)) {
                // A broken file is isolated: name it and keep the good ones.
                errors.append(tr("Could not read calendar file: %1").arg(file));
                continue;
            }
            for (const KCalendarCore::Event::Ptr &event : single->events()) {
                KCalendarCore::Event::Ptr copy(event->clone());
                merged->addEvent(copy);
            }
        }
    }

    const QDate today = QDate::currentDate();
    const QDateTime from(today.addDays(-kPastDays), QTime(0, 0));
    const QDateTime to(today.addDays(kFutureDays), QTime(23, 59, 59));

    if (!merged->events().isEmpty()) {
        KCalendarCore::OccurrenceIterator it(*merged, from, to);
        while (it.hasNext()) {
            it.next();
            const KCalendarCore::Incidence::Ptr incidence = it.incidence();
            if (!incidence)
                break;

            const QDateTime start = it.occurrenceStartDate();
            if (!start.isValid())
                continue;
            QDateTime end = it.occurrenceEndDate();
            if (!end.isValid())
                end = start;

            Occurrence occurrence;
            occurrence.uid = incidence->uid();
            occurrence.title = incidence->summary();
            occurrence.start = start;
            occurrence.end = end;
            occurrence.allDay = incidence->allDay();
            m_events.append(occurrence);
        }
    }

    rebuildWatches();
    report(errors);
    ++m_revision;
    emit eventsChanged();
}

QVariantList CalendarService::eventsForDay(const QString &isoDate) const
{
    QVariantList result;
    const QDate day = QDate::fromString(isoDate, Qt::ISODate);
    if (!day.isValid())
        return result;

    QVector<const Occurrence *> matches;
    for (const Occurrence &event : m_events) {
        if (!event.start.isValid())
            continue;
        const QDate coverStart = event.start.date();
        QDate coverEnd = coverStart;
        if (event.end.isValid() && event.end > event.start) {
            // All-day ends are inclusive in KCalendarCore; a timed end is exclusive.
            coverEnd = event.allDay ? event.end.date() : event.end.addMSecs(-1).date();
        }
        if (coverEnd < coverStart)
            coverEnd = coverStart;
        if (day >= coverStart && day <= coverEnd)
            matches.append(&event);
    }

    std::stable_sort(matches.begin(), matches.end(),
                     [](const Occurrence *a, const Occurrence *b) {
                         if (a->allDay != b->allDay)
                             return a->allDay;
                         return a->start < b->start;
                     });

    result.reserve(matches.size());
    for (const Occurrence *event : matches) {
        result.append(QVariantMap{
            {QStringLiteral("uid"), event->uid},
            {QStringLiteral("title"), event->title},
            {QStringLiteral("startIso"),
             event->allDay ? event->start.date().toString(Qt::ISODate)
                           : localIso(event->start)},
            {QStringLiteral("endIso"),
             event->allDay ? event->end.date().toString(Qt::ISODate)
                           : localIso(event->end)},
            {QStringLiteral("allDay"), event->allDay},
            {QStringLiteral("dayIso"), isoDay(event->start)},
        });
    }
    return result;
}

QVariantList CalendarService::agenda(const QString &fromIso, int days) const
{
    QVariantList groups;
    QDate from = QDate::fromString(fromIso, Qt::ISODate);
    if (!from.isValid())
        from = QDate::currentDate();
    days = std::clamp(days, kMinAgendaDays, kMaxAgendaDays);

    for (int offset = 0; offset < days; ++offset) {
        const QString dayIso = from.addDays(offset).toString(Qt::ISODate);
        const QVariantList events = eventsForDay(dayIso);
        if (events.isEmpty())
            continue; // days with no events are omitted
        groups.append(QVariantMap{
            {QStringLiteral("dayIso"), dayIso},
            {QStringLiteral("events"), events},
        });
    }
    return groups;
}

QVariantMap CalendarService::monthView(const QString &anchorIso, const QString &system,
                                       int weekStart, const QString &todayIso) const
{
    const bool jalali = system == QLatin1String("jalali");
    const QString resolvedSystem = jalali ? QStringLiteral("jalali") : QStringLiteral("gregorian");
    const QCalendar calendar(jalali ? QCalendar::System::Jalali : QCalendar::System::Gregorian);

    QDate anchor = QDate::fromString(anchorIso, Qt::ISODate);
    if (!anchor.isValid())
        anchor = QDate::currentDate();
    if (weekStart < 1 || weekStart > 7)
        weekStart = 1;

    const QCalendar::YearMonthDay parts = calendar.partsFromDate(anchor);
    const int year = parts.year;
    const int month = parts.month;

    QDate first = calendar.dateFromParts(year, month, 1);
    if (!first.isValid())
        first = anchor;

    // Qt day numbers: Monday=1 … Sunday=7. The first cell is the week start on or
    // before the 1st, and the grid is always 42 cells (six weeks).
    const int offset = (first.dayOfWeek() - weekStart + 7) % 7;
    const QDate gridStart = first.addDays(-offset);

    QVariantList cells;
    cells.reserve(42);
    for (int index = 0; index < 42; ++index) {
        const QDate date = gridStart.addDays(index);
        const QString iso = date.toString(Qt::ISODate);
        const QCalendar::YearMonthDay cellParts = calendar.partsFromDate(date);
        cells.append(QVariantMap{
            {QStringLiteral("iso"), iso},
            {QStringLiteral("day"), cellParts.day},
            {QStringLiteral("inMonth"),
             cellParts.month == month && cellParts.year == year},
            {QStringLiteral("isToday"), iso == todayIso},
            {QStringLiteral("eventCount"), eventsForDay(iso).size()},
        });
    }

    const int monthLength = calendar.daysInMonth(month, year);
    const QDate next = monthLength > 0 ? first.addDays(monthLength) : first.addMonths(1);

    return {
        {QStringLiteral("system"), resolvedSystem},
        {QStringLiteral("year"), year},
        {QStringLiteral("month"), month},
        {QStringLiteral("anchorIso"), anchor.toString(Qt::ISODate)},
        {QStringLiteral("prevAnchorIso"), first.addDays(-1).toString(Qt::ISODate)},
        {QStringLiteral("nextAnchorIso"), next.toString(Qt::ISODate)},
        {QStringLiteral("cells"), cells},
    };
}
