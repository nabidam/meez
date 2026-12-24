#pragma once

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class QFileSystemWatcher;
class QTimer;

// Read-only calendar over local .ics files or directories. KCalendarCore does the
// parsing, recurrence expansion and time-zone handling; this class owns the merge,
// the cached occurrences and the day/agenda/month queries (R8, R9, R10).
//
// There is no second clock in the queries: the caller supplies "today" to
// monthView(), and the agenda starts from the date it is given. Recurrences are
// materialized once, in load(), across today-365 … today+730. Every month a 42-day
// grid covers that the window does not is expanded on demand from the same files,
// cached until the next reload, and answered with real cells (R9), so a grid that
// straddles the window edge still shows its out-of-window days. outsideRange is set
// only when those files could not be read, so a month the service truly cannot see
// is never presented as an empty one. The five-minute timer only reloads the files,
// and stops while the window is inactive.
class CalendarService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY eventsChanged)
    Q_PROPERTY(QStringList paths READ paths CONSTANT)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)
    // Number of expanded occurrences in the cache. The agenda card uses it only to
    // tell "no calendar events at all" from "nothing in the next few days".
    Q_PROPERTY(int eventCount READ eventCount NOTIFY eventsChanged)

public:
    explicit CalendarService(const QStringList &paths, QObject *parent = nullptr);

    int revision() const { return m_revision; }
    int eventCount() const { return m_events.size() + m_expandedEvents.size(); }
    QStringList paths() const { return m_paths; }
    QString lastError() const { return m_lastError; }

    // Occurrences covering that local day, all-day first, then by start time.
    // Maps are {uid, title, startIso, endIso, allDay, dayIso}; timed ISO values
    // carry the local offset, all-day values are date-only.
    Q_INVOKABLE QVariantList eventsForDay(const QString &isoDate) const;

    // [{dayIso, events:[...]}], one group per day that has events, days clamped
    // to 1…14.
    Q_INVOKABLE QVariantList agenda(const QString &fromIso, int days) const;

    // A 42-cell month grid. system is "gregorian" or "jalali"; weekStart is a Qt
    // day number (Monday=1 … Sunday=7); todayIso is the caller's clock. Month
    // arithmetic and lengths come from QCalendar, never from JavaScript.
    Q_INVOKABLE QVariantMap monthView(const QString &anchorIso, const QString &system,
                                      int weekStart, const QString &todayIso) const;

    // Calendar arithmetic for the day grid's roving focus: the ISO date `days`
    // after `isoDate` (negative goes back). QML never constructs a date, and an
    // invalid input returns an empty string rather than a guessed day (R11).
    Q_INVOKABLE QString dateStep(const QString &isoDate, int days) const;

    // Re-reads every configured path. Broken files are isolated: their error is
    // reported and the good files still load.
    Q_INVOKABLE void refresh();

    // The fallback timer runs only while the board is visible.
    Q_INVOKABLE void setActive(bool active);

signals:
    void eventsChanged();
    void errorChanged();

private:
    struct Occurrence
    {
        QString uid;
        QString title;
        QDateTime start;
        QDateTime end;
        bool allDay = false;
    };

    void load();
    void rebuildWatches();
    void report(const QStringList &errors);

    // Reads every configured path and materializes the occurrences covering
    // [from, to] into `out`. Returns false only when sources existed but none
    // could be read, which is what monthView() reports as outsideRange.
    bool readRange(const QDate &from, const QDate &to, QVector<Occurrence> &out,
                   QStringList *errors) const;
    static QString occurrenceKey(const Occurrence &occurrence);

    QStringList m_paths;
    QVector<Occurrence> m_events;
    // Months expanded on demand (R9), keyed by resolved system/year/month. The
    // value is true when the sources for that month could not be read. Both are
    // cleared on every load(), so the existing revision/watcher path invalidates
    // them with the window. monthView() fills these for every month its 42-cell
    // grid covers beyond the window, not only the requested one.
    mutable QHash<QString, bool> m_expandedMonths;
    mutable QVector<Occurrence> m_expandedEvents;
    // uid + start identity across the window and every expanded month, so an
    // event reached through two overlapping expansions is counted once.
    mutable QSet<QString> m_identities;
    // The span load() materialized. monthView() expands an anchor outside it on
    // demand and uses outsideRange only when that expansion cannot read its files.
    QDate m_windowFrom;
    QDate m_windowTo;
    QString m_lastError;
    int m_revision = 0;
    bool m_active = true;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_timer = nullptr;
};
