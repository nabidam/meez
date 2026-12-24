#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantMap>

class QNetworkAccessManager;
class QNetworkReply;

// Current conditions for one configured location per card (R1, R3). The board
// owns one instance; a card identifies its location by widget id and stores the
// label, latitude and longitude in its own settings. Only those coordinates (and
// a meez/<version> User-Agent) leave the machine.
//
// A reading younger than ten minutes is reused without a request. Every
// successful reading is cached at ~/.cache/meez/weather/<cardId>-<lat3>-<lon3>.json
// and hydrated synchronously in setLocation(), before any request, so a relaunch
// shows the last reading immediately. A failed refresh keeps that reading and
// marks it stale. The base URL is injectable so the same parser runs against a
// local fixture server in ctest and against the real host only in the canary.
class WeatherService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)

public:
    explicit WeatherService(QObject *parent = nullptr);
    ~WeatherService() override;

    QString lastError() const { return m_lastError; }

    // Configures (or clears) a card's location. Invalid coordinates issue no
    // request; the cache for the configured coordinates is read synchronously.
    Q_INVOKABLE void setLocation(const QString &cardId, const QString &label,
                                 double latitude, double longitude);

    // {label, hasData, temperatureC, code, conditionKey, fetchedAtIso, stale,
    //  error}. Never creates state: an unconfigured card gets an empty reading.
    Q_INVOKABLE QVariantMap readingFor(const QString &cardId) const;

    // Explicit refresh; a no-op while inactive or when the coordinates are
    // invalid. A request already in flight for the card is not duplicated.
    Q_INVOKABLE void refresh(const QString &cardId);

    // Bound to the window's visibility (visible && not minimized), never focus.
    // Hiding the board aborts an in-flight request and starts no new one.
    Q_INVOKABLE void setActive(bool active);

    // Tests and the canary only. The default is Open-Meteo's forecast endpoint.
    void setApiBase(const QUrl &base);

    // R1's total request budget: ten seconds from the moment the request starts,
    // regardless of how slowly the server drips bytes. Qt's transfer timeout is an
    // inactivity timeout and a trickling server can reset it forever, so the budget
    // is enforced by the service's own timer.
    static int requestTimeoutMs();

    // Tests only: a trickle test should not spend ten real seconds to prove the
    // budget. The shipped value is always requestTimeoutMs(); nothing in the app
    // calls this.
    void setRequestTimeoutMs(int milliseconds);

    // The cache directory and the WMO mapping are exposed so the unit tests can
    // pin the documented file name and condition keys without a second copy.
    static QString cacheDirectory();
    static QString conditionKeyFor(int code);

signals:
    void readingsChanged();
    void errorChanged();

private:
    struct Entry
    {
        QString label;
        double latitude = 0;
        double longitude = 0;
        bool hasLocation = false;
        bool hasData = false;
        double temperatureC = 0;
        int code = 0;
        QString fetchedAtIso;
        // The observation time the service reported (current.time). Kept in the
        // cache for completeness; freshness uses fetchedAtIso, which is local.
        QString observedAtIso;
        bool stale = false;
        QString error;
        QNetworkReply *pending = nullptr;
    };

    static QString cachePath(const QString &cardId, double latitude, double longitude);
    static bool isFresh(const Entry &entry);
    static bool validCoordinates(double latitude, double longitude);
    QString userAgent() const;

    void hydrate(Entry &entry, const QString &cardId) const;
    void maybeRefresh(const QString &cardId);
    void startRequest(const QString &cardId);
    // Drops a request on purpose (superseded, hidden board): the reply is
    // disconnected before abort() so its finished() can never publish an error or
    // a stale flag for a fetch nobody is waiting on any more.
    void cancelPending(Entry &entry);
    void handleFinished(const QString &cardId, QNetworkReply *reply);
    void writeCache(const Entry &entry, const QString &cardId) const;

    QHash<QString, Entry> m_cards;
    QNetworkAccessManager *m_manager = nullptr;
    QUrl m_base;
    QString m_lastError;
    bool m_active = true;
    int m_timeoutMs = requestTimeoutMs();
};
