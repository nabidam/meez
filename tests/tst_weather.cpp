#include "services/WeatherService.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QtTest>

#include <cmath>

// R1/R3 with a local fake: an in-process QTcpServer serves the committed JSON
// under tests/fixtures/weather/. ctest never reaches a real host. The same parser
// suite (expectCurrent) runs against the fake in every ctest run and against the
// real Open-Meteo host only when `canary` is passed on the command line, which
// main() routes to a separate object; ctest passes no arguments.
class TestWeather : public QObject
{
    Q_OBJECT

private slots:
    void freshFetchParsesWritesCacheAndUsesTheWireContract();
    void readingInsideTheTtlIsReused();
    void cachedReadingIsHydratedBeforeTheFirstRequest();
    void failedRefreshKeepsTheReadingAndMarksItStale();
    void noCacheFailureThenRetryAfterRecovery();
    void malformedResponseIsAnError();
    void timeoutIsAnErrorLineNotAHang();
    void totalTimeoutCoversATricklingServer();
    void labelOnlyChangeDoesNotPublishAnAbort();
    void invalidCoordinatesIssueNoRequest();
    void conditionKeysFollowTheWmoGroups();
};

namespace {

// The one fake. Each request is answered according to `mode`; the recorded
// request line, query and User-Agent are what the wire-contract checks inspect.
class FixtureServer : public QTcpServer
{
public:
    enum class Mode {
        Json,
        HttpError,
        Malformed,
        Hang,
        Trickle,
    };

    Mode mode = Mode::Json;
    QByteArray body;
    int requestCount = 0;
    QList<QUrlQuery> queries;
    QStringList userAgents;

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
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            readRequest(socket);
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }

private:
    void readRequest(QTcpSocket *socket)
    {
        if (socket->property("handled").toBool())
            return;
        QByteArray buffer = socket->property("buffer").toByteArray();
        buffer += socket->readAll();
        socket->setProperty("buffer", buffer);

        const int headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        socket->setProperty("handled", true);

        const QByteArray head = buffer.left(headerEnd);
        const QList<QByteArray> lines = head.split('\n');
        const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
        QUrl target(QStringLiteral("http://fake") + QString::fromUtf8(requestLine.value(1)));
        queries.append(QUrlQuery(target));
        for (const QByteArray &line : lines) {
            const int colon = line.indexOf(':');
            if (colon < 0)
                continue;
            if (line.left(colon).trimmed().toLower() == "user-agent")
                userAgents.append(QString::fromUtf8(line.mid(colon + 1).trimmed()));
        }
        ++requestCount;

        switch (mode) {
        case Mode::Hang:
            // Accept and never answer: the service's own 10 s budget decides.
            return;
        case Mode::Trickle:
            // Headers, then one byte at a time forever. An inactivity timeout is
            // reset by every byte; only a total deadline can end this request.
            trickle(socket);
            return;
        case Mode::HttpError:
            respond(socket, 500, "text/plain", QByteArrayLiteral("nope"));
            return;
        case Mode::Malformed:
            respond(socket, 200, "application/json", body);
            return;
        case Mode::Json:
            respond(socket, 200, "application/json", body);
            return;
        }
    }

    static void trickle(QTcpSocket *socket)
    {
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                      "Content-Length: 512\r\nConnection: close\r\n\r\n");
        auto *timer = new QTimer(socket);
        timer->setInterval(250);
        connect(timer, &QTimer::timeout, socket, [socket] { socket->write(" "); });
        timer->start();
    }

    static void respond(QTcpSocket *socket, int status, const char *type, const QByteArray &payload)
    {
        QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + " X\r\n";
        response += "Content-Type: " + QByteArray(type) + "\r\n";
        response += "Content-Length: " + QByteArray::number(payload.size()) + "\r\n";
        response += "Connection: close\r\n\r\n";
        response += payload;
        socket->write(response);
        socket->disconnectFromHost();
    }
};

QByteArray fixture(const QString &name)
{
    QFile file(QStringLiteral(MEEZ_WEATHER_FIXTURES_DIR) + QLatin1Char('/') + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QString cacheFile(const QString &cardId, double latitude, double longitude)
{
    static const QString directory = WeatherService::cacheDirectory();
    return directory + QLatin1Char('/') + cardId + QLatin1Char('-')
           + QString::number(latitude, 'f', 3) + QLatin1Char('-')
           + QString::number(longitude, 'f', 3) + QStringLiteral(".json");
}

// A cache entry that a previous launch would have written: readable, but an hour
// old, so the next success is not mistaken for a fresh one.
void seedCache(const QString &cardId, double latitude, double longitude, double temperature,
               int code)
{
    QDir().mkpath(WeatherService::cacheDirectory());
    const QJsonObject object{
        {QStringLiteral("label"), QStringLiteral("Tehran")},
        {QStringLiteral("latitude"), latitude},
        {QStringLiteral("longitude"), longitude},
        {QStringLiteral("temperatureC"), temperature},
        {QStringLiteral("code"), code},
        {QStringLiteral("fetchedAtIso"),
         QDateTime::currentDateTime().addSecs(-3600).toString(Qt::ISODate)},
    };
    QFile file(cacheFile(cardId, latitude, longitude));
    QVERIFY2(file.open(QIODevice::WriteOnly), qPrintable(file.fileName()));
    file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    file.close();
}

void removeCache(const QString &cardId, double latitude, double longitude)
{
    QFile::remove(cacheFile(cardId, latitude, longitude));
}

// R1/PLAN §7: the one parser suite. The local fake in ctest and the real host in
// the opt-in canary run exactly these assertions. `fake` is null for the live
// host, which cannot answer the transport questions; everything about the parsed
// reading and the cache is asserted identically on both sides.
void expectCurrent(WeatherService &weather, const QString &cardId, const QString &label,
                   double latitude, double longitude, int waitMs, FixtureServer *fake)
{
    removeCache(cardId, latitude, longitude);
    weather.setLocation(cardId, label, latitude, longitude);

    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(cardId).value(QStringLiteral("hasData")).toBool()
                                 || !weather.readingFor(cardId)
                                         .value(QStringLiteral("error"))
                                         .toString()
                                         .isEmpty(),
                             waitMs);

    const QVariantMap reading = weather.readingFor(cardId);
    const QString error = reading.value(QStringLiteral("error")).toString();
    QVERIFY2(error.isEmpty(),
             qPrintable(QStringLiteral("fetch failed: ") + error));
    QCOMPARE(reading.value(QStringLiteral("hasData")).toBool(), true);
    QCOMPARE(reading.value(QStringLiteral("label")).toString(), label);
    QCOMPARE(reading.value(QStringLiteral("stale")).toBool(), false);

    // The parser's contract: a real number, a WMO integer and its key.
    const double temperature = reading.value(QStringLiteral("temperatureC")).toDouble();
    QVERIFY(std::isfinite(temperature));
    QVERIFY2(temperature > -90.0 && temperature < 70.0,
             qPrintable(QStringLiteral("temperature out of range: ")
                        + QString::number(temperature)));
    const int code = reading.value(QStringLiteral("code")).toInt();
    QVERIFY(code >= 0 && code <= 99);
    QCOMPARE(reading.value(QStringLiteral("conditionKey")).toString(),
             WeatherService::conditionKeyFor(code));

    // Fetch time is this machine's clock and must be a fresh, parseable stamp.
    const QDateTime fetched =
        QDateTime::fromString(reading.value(QStringLiteral("fetchedAtIso")).toString(),
                              Qt::ISODate);
    QVERIFY(fetched.isValid());
    QVERIFY(qAbs(fetched.secsTo(QDateTime::currentDateTime())) < 300);

    // The documented cache file exists and keeps data, not a rendering (R4).
    const QString path = cacheFile(cardId, latitude, longitude);
    QVERIFY2(QFileInfo::exists(path), qPrintable(path));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonObject cached = QJsonDocument::fromJson(file.readAll()).object();
    QVERIFY(qFuzzyCompare(cached.value(QStringLiteral("temperatureC")).toDouble(), temperature));
    QCOMPARE(cached.value(QStringLiteral("code")).toInt(), code);
    QVERIFY(!cached.value(QStringLiteral("fetchedAtIso")).toString().isEmpty());

    if (!fake)
        return;

    // Exactly the four documented parameters and a meez/<version> agent.
    QCOMPARE(fake->requestCount, 1);
    const QUrlQuery query = fake->queries.constFirst();
    QStringList names;
    for (const auto &item : query.queryItems(QUrl::FullyDecoded))
        names.append(item.first);
    QCOMPARE(names, (QStringList{QStringLiteral("latitude"), QStringLiteral("longitude"),
                                 QStringLiteral("current"), QStringLiteral("timezone")}));
    QVERIFY(qFuzzyCompare(query.queryItemValue(QStringLiteral("latitude"), QUrl::FullyDecoded)
                              .toDouble(),
                          latitude));
    QVERIFY(qFuzzyCompare(query.queryItemValue(QStringLiteral("longitude"), QUrl::FullyDecoded)
                              .toDouble(),
                          longitude));
    QCOMPARE(query.queryItemValue(QStringLiteral("current"), QUrl::FullyDecoded),
             QStringLiteral("temperature_2m,weather_code"));
    QCOMPARE(query.queryItemValue(QStringLiteral("timezone"), QUrl::FullyDecoded),
             QStringLiteral("auto"));
    QCOMPARE(fake->userAgents.size(), 1);
    QVERIFY(fake->userAgents.constFirst().startsWith(QStringLiteral("meez/")));
}

} // namespace

void TestWeather::freshFetchParsesWritesCacheAndUsesTheWireContract()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.body = fixture(QStringLiteral("current-tehran.json"));
    QVERIFY(!server.body.isEmpty());

    WeatherService weather;
    weather.setApiBase(server.baseUrl());

    // R1/PLAN §7: the shared parser suite, here against the local fake.
    expectCurrent(weather, QStringLiteral("fresh"), QStringLiteral("Tehran"), 35.70, 51.42,
                  5000, &server);

    // The committed fixture's own values, so a fixture that silently stopped
    // parsing is caught even when the generic contract above still holds.
    const QVariantMap reading = weather.readingFor(QStringLiteral("fresh"));
    QVERIFY(qFuzzyCompare(reading.value(QStringLiteral("temperatureC")).toDouble(), 4.3));
    QCOMPARE(reading.value(QStringLiteral("code")).toInt(), 3);
    QCOMPARE(reading.value(QStringLiteral("conditionKey")).toString(), QStringLiteral("cloudy"));

    QFile file(cacheFile(QStringLiteral("fresh"), 35.70, 51.42));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonObject cached = QJsonDocument::fromJson(file.readAll()).object();
    QCOMPARE(cached.value(QStringLiteral("observedAtIso")).toString(),
             QStringLiteral("2026-12-24T12:00"));
}

void TestWeather::readingInsideTheTtlIsReused()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.body = fixture(QStringLiteral("current-tehran.json"));
    removeCache(QStringLiteral("ttl"), 35.70, 51.42);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("ttl"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("ttl"))
                                 .value(QStringLiteral("hasData"))
                                 .toBool(),
                             5000);
    QCOMPARE(server.requestCount, 1);

    // R1: a reading younger than ten minutes is reused without a request.
    weather.setLocation(QStringLiteral("ttl"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTest::qWait(300);
    QCOMPARE(server.requestCount, 1);

    // A relaunch hydrates the same cache synchronously and still reuses it.
    WeatherService relaunch;
    relaunch.setApiBase(server.baseUrl());
    relaunch.setActive(false);
    relaunch.setLocation(QStringLiteral("ttl"), QStringLiteral("Tehran"), 35.70, 51.42);
    QVERIFY(relaunch.readingFor(QStringLiteral("ttl"))
                .value(QStringLiteral("hasData"))
                .toBool());
    QTest::qWait(300);
    QCOMPARE(server.requestCount, 1);
}

void TestWeather::cachedReadingIsHydratedBeforeTheFirstRequest()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::Hang;
    seedCache(QStringLiteral("hydrate"), 35.70, 51.42, 1.5, 71);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("hydrate"), QStringLiteral("Tehran"), 35.70, 51.42);

    // R1: the cache is read inside setLocation(), before any request completes.
    const QVariantMap reading = weather.readingFor(QStringLiteral("hydrate"));
    QCOMPARE(reading.value(QStringLiteral("hasData")).toBool(), true);
    QVERIFY(qFuzzyCompare(reading.value(QStringLiteral("temperatureC")).toDouble(), 1.5));
    QCOMPARE(reading.value(QStringLiteral("conditionKey")).toString(), QStringLiteral("snow"));

    // Hiding the board aborts the hanging request without degrading the reading.
    weather.setActive(false);
    QTest::qWait(200);
    QCOMPARE(weather.readingFor(QStringLiteral("hydrate")).value(QStringLiteral("stale")).toBool(),
             false);
}

void TestWeather::failedRefreshKeepsTheReadingAndMarksItStale()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::HttpError;
    seedCache(QStringLiteral("stale"), 35.70, 51.42, 1.5, 71);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("stale"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("stale"))
                                 .value(QStringLiteral("error"))
                                 .toString()
                                 .size()
                                 > 0,
                             5000);

    const QVariantMap reading = weather.readingFor(QStringLiteral("stale"));
    QCOMPARE(reading.value(QStringLiteral("hasData")).toBool(), true);
    QCOMPARE(reading.value(QStringLiteral("stale")).toBool(), true);
    QVERIFY(qFuzzyCompare(reading.value(QStringLiteral("temperatureC")).toDouble(), 1.5));
    QVERIFY(!reading.value(QStringLiteral("fetchedAtIso")).toString().isEmpty());
    QCOMPARE(reading.value(QStringLiteral("error")).toString(),
             QStringLiteral("The weather service returned an error."));
}

void TestWeather::noCacheFailureThenRetryAfterRecovery()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::HttpError;
    removeCache(QStringLiteral("retry"), 35.70, 51.42);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("retry"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("retry"))
                                 .value(QStringLiteral("error"))
                                 .toString()
                                 .size()
                                 > 0,
                             5000);
    QCOMPARE(weather.readingFor(QStringLiteral("retry"))
                 .value(QStringLiteral("hasData"))
                 .toBool(),
             false);

    // R2: the retry after recovery is a normal fetch, and the error clears.
    server.mode = FixtureServer::Mode::Json;
    server.body = fixture(QStringLiteral("current-tehran.json"));
    weather.refresh(QStringLiteral("retry"));
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("retry"))
                                 .value(QStringLiteral("hasData"))
                                 .toBool(),
                             5000);
    const QVariantMap reading = weather.readingFor(QStringLiteral("retry"));
    QCOMPARE(reading.value(QStringLiteral("stale")).toBool(), false);
    QCOMPARE(reading.value(QStringLiteral("error")).toString(), QString());
    QCOMPARE(server.requestCount, 2);
}

void TestWeather::malformedResponseIsAnError()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::Malformed;
    server.body = fixture(QStringLiteral("malformed.json"));
    QVERIFY(!server.body.isEmpty());
    removeCache(QStringLiteral("bad"), 35.70, 51.42);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("bad"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("bad"))
                                 .value(QStringLiteral("error"))
                                 .toString()
                                 .size()
                                 > 0,
                             5000);
    QCOMPARE(weather.readingFor(QStringLiteral("bad"))
                 .value(QStringLiteral("hasData"))
                 .toBool(),
             false);
    QCOMPARE(weather.readingFor(QStringLiteral("bad")).value(QStringLiteral("error")).toString(),
             QStringLiteral("The weather service returned an unexpected response."));
}

void TestWeather::timeoutIsAnErrorLineNotAHang()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::Hang;
    removeCache(QStringLiteral("timeout"), 35.70, 51.42);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    QElapsedTimer elapsed;
    elapsed.start();
    weather.setLocation(QStringLiteral("timeout"), QStringLiteral("Tehran"), 35.70, 51.42);

    // The total 10 s budget turns into a line, not an endless wait.
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("timeout"))
                                 .value(QStringLiteral("error"))
                                 .toString()
                                 .size()
                                 > 0,
                             15000);
    QVERIFY2(elapsed.elapsed() < 14000, qPrintable(QString::number(elapsed.elapsed())));
    QCOMPARE(weather.readingFor(QStringLiteral("timeout"))
                 .value(QStringLiteral("error"))
                 .toString(),
             QStringLiteral("The weather request timed out."));
    QCOMPARE(weather.readingFor(QStringLiteral("timeout"))
                 .value(QStringLiteral("hasData"))
                 .toBool(),
             false);
}

void TestWeather::totalTimeoutCoversATricklingServer()
{
    // Qt's transfer timeout is an inactivity timeout: a server that sends one byte
    // every 250 ms resets it forever. R1's ten seconds is a total budget, so the
    // service's own deadline must end the request. The shipped number is pinned
    // here; the seam below only shortens the test's wall clock.
    QCOMPARE(WeatherService::requestTimeoutMs(), 10000);

    FixtureServer server;
    QVERIFY(server.start());
    server.mode = FixtureServer::Mode::Trickle;
    removeCache(QStringLiteral("trickle"), 35.70, 51.42);

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setRequestTimeoutMs(2500);

    QElapsedTimer elapsed;
    elapsed.start();
    weather.setLocation(QStringLiteral("trickle"), QStringLiteral("Tehran"), 35.70, 51.42);

    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("trickle"))
                                 .value(QStringLiteral("error"))
                                 .toString()
                                 .size()
                                 > 0,
                             6000);
    // Past the deadline, and not before it: a bytes-arrived timeout would have
    // fired later, an inactivity timeout never.
    QVERIFY2(elapsed.elapsed() >= 2000, qPrintable(QString::number(elapsed.elapsed())));
    QCOMPARE(weather.readingFor(QStringLiteral("trickle"))
                 .value(QStringLiteral("error"))
                 .toString(),
             QStringLiteral("The weather request timed out."));
    QCOMPARE(weather.readingFor(QStringLiteral("trickle"))
                 .value(QStringLiteral("hasData"))
                 .toBool(),
             false);

    // The timeout clears the pending reply, so refresh is a real retry, not a
    // no-op for the rest of the session.
    server.mode = FixtureServer::Mode::Json;
    server.body = fixture(QStringLiteral("current-tehran.json"));
    weather.refresh(QStringLiteral("trickle"));
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("trickle"))
                                 .value(QStringLiteral("hasData"))
                                 .toBool(),
                             5000);
    QCOMPARE(weather.readingFor(QStringLiteral("trickle"))
                 .value(QStringLiteral("error"))
                 .toString(),
             QString());
    QCOMPARE(server.requestCount, 2);
}

void TestWeather::labelOnlyChangeDoesNotPublishAnAbort()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.body = fixture(QStringLiteral("current-tehran.json"));

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    weather.setLocation(QStringLiteral("label"), QStringLiteral("Tehran"), 35.70, 51.42);
    QTRY_VERIFY_WITH_TIMEOUT(weather.readingFor(QStringLiteral("label"))
                                 .value(QStringLiteral("hasData"))
                                 .toBool(),
                             5000);

    // Refresh against a server that hangs, then rename the card while the request
    // is still open. The service's own abort is not a fetch failure: the fresh
    // reading must stay current, not stale/offline.
    server.mode = FixtureServer::Mode::Hang;
    weather.refresh(QStringLiteral("label"));
    QTRY_COMPARE_WITH_TIMEOUT(server.requestCount, 2, 5000);
    QTest::qWait(200);

    weather.setLocation(QStringLiteral("label"), QStringLiteral("Tehran — home"), 35.70, 51.42);
    QTest::qWait(500);

    const QVariantMap reading = weather.readingFor(QStringLiteral("label"));
    QCOMPARE(reading.value(QStringLiteral("label")).toString(),
             QStringLiteral("Tehran — home"));
    QCOMPARE(reading.value(QStringLiteral("hasData")).toBool(), true);
    QCOMPARE(reading.value(QStringLiteral("stale")).toBool(), false);
    QCOMPARE(reading.value(QStringLiteral("error")).toString(), QString());
    QCOMPARE(weather.lastError(), QString());
}

void TestWeather::invalidCoordinatesIssueNoRequest()
{
    FixtureServer server;
    QVERIFY(server.start());
    server.body = fixture(QStringLiteral("current-tehran.json"));

    WeatherService weather;
    weather.setApiBase(server.baseUrl());
    // R3: 91 / 181 / empty are refused before a request exists.
    weather.setLocation(QStringLiteral("bad"), QStringLiteral("Nowhere"), 91.0, 51.42);
    weather.setLocation(QStringLiteral("bad"), QStringLiteral("Nowhere"), 35.70, 181.0);
    weather.setLocation(QStringLiteral("bad"), QStringLiteral("Nowhere"), qQNaN(), qQNaN());

    QTest::qWait(400);
    QCOMPARE(server.requestCount, 0);
    const QVariantMap reading = weather.readingFor(QStringLiteral("bad"));
    QCOMPARE(reading.value(QStringLiteral("hasData")).toBool(), false);
    QCOMPARE(reading.value(QStringLiteral("error")).toString(), QString());
}

void TestWeather::conditionKeysFollowTheWmoGroups()
{
    QCOMPARE(WeatherService::conditionKeyFor(0), QStringLiteral("clear"));
    QCOMPARE(WeatherService::conditionKeyFor(1), QStringLiteral("mostlyClear"));
    QCOMPARE(WeatherService::conditionKeyFor(2), QStringLiteral("mostlyClear"));
    QCOMPARE(WeatherService::conditionKeyFor(3), QStringLiteral("cloudy"));
    QCOMPARE(WeatherService::conditionKeyFor(45), QStringLiteral("fog"));
    QCOMPARE(WeatherService::conditionKeyFor(48), QStringLiteral("fog"));
    QCOMPARE(WeatherService::conditionKeyFor(53), QStringLiteral("drizzle"));
    QCOMPARE(WeatherService::conditionKeyFor(63), QStringLiteral("rain"));
    QCOMPARE(WeatherService::conditionKeyFor(81), QStringLiteral("rain"));
    QCOMPARE(WeatherService::conditionKeyFor(73), QStringLiteral("snow"));
    QCOMPARE(WeatherService::conditionKeyFor(86), QStringLiteral("snow"));
    QCOMPARE(WeatherService::conditionKeyFor(96), QStringLiteral("thunder"));
    QCOMPARE(WeatherService::conditionKeyFor(42), QStringLiteral("unknown"));
}

// PLAN §7: the canary is opt-in by argument only (`tst_weather canary`). It is a
// separate object, so ctest's argument-free run never constructs it and the live
// host stays unreachable from a normal test run. It uses the shipped base URL and
// the same expectCurrent() suite the fake runs.
class WeatherCanary : public QObject
{
    Q_OBJECT

private slots:
    void openMeteoCurrent();
};

void WeatherCanary::openMeteoCurrent()
{
    qInfo("canary: requesting current conditions from the live Open-Meteo host");
    WeatherService weather; // no setApiBase(): the real endpoint is the default.
    expectCurrent(weather, QStringLiteral("canary"), QStringLiteral("Tehran"), 35.70, 51.42,
                  30000, nullptr);
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    // The canary token is removed before QtTest sees it, which would otherwise treat
    // it as an unknown test function name.
    bool canary = false;
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "canary") == 0) {
            for (int j = i; j < argc - 1; ++j)
                argv[j] = argv[j + 1];
            --argc;
            canary = true;
            break;
        }
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationVersion(QStringLiteral("weather-test"));

    if (canary) {
        WeatherCanary live;
        return QTest::qExec(&live, argc, argv);
    }

    TestWeather test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_weather.moc"
