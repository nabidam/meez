#include "services/UsageLog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStringConverter>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

class TestUsage : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void recordWritesOneJsonObjectPerLine();
    void setActiveDoesNotDuplicate();
    void reportPairsFocusWithUnfocus();
    void reportIgnoresATrailingFocus();
    void reportWithoutFile();
};

void TestUsage::init()
{
    QFile::remove(UsageLog::path());
}

void TestUsage::recordWritesOneJsonObjectPerLine()
{
    UsageLog log;
    log.recordLaunch(QStringLiteral("firefox.desktop"));

    QFile file(UsageLog::path());
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contents = QString::fromUtf8(file.readAll());
    file.close();

    const QStringList lines = contents.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 1);
    QVERIFY(lines.first().contains(QStringLiteral("\"event\":\"launch\"")));
    QVERIFY(lines.first().contains(QStringLiteral("\"detail\":\"firefox.desktop\"")));
}

void TestUsage::setActiveDoesNotDuplicate()
{
    UsageLog log;
    log.setActive(false); // already inactive, nothing recorded
    log.setActive(true);
    log.setActive(true);
    log.setActive(false);

    QFile file(UsageLog::path());
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contents = QString::fromUtf8(file.readAll());
    file.close();
    QCOMPARE(contents.count(QStringLiteral("\"event\":\"focus\"")), 1);
    QCOMPARE(contents.count(QStringLiteral("\"event\":\"unfocus\"")), 1);
}

void TestUsage::reportPairsFocusWithUnfocus()
{
    const QDateTime start(QDate::currentDate(), QTime(9, 0)); // local time
    const QDateTime end = start.addSecs(20 * 60);

    QDir().mkpath(QFileInfo(UsageLog::path()).absolutePath());
    QFile file(UsageLog::path());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << QStringLiteral("{\"at\":\"%1\",\"event\":\"focus\"}\n")
                  .arg(start.toUTC().toString(Qt::ISODate))
           << QStringLiteral("{\"at\":\"%1\",\"event\":\"unfocus\"}\n")
                  .arg(end.toUTC().toString(Qt::ISODate))
           << QStringLiteral("{\"at\":\"%1\",\"event\":\"launch\",\"detail\":\"x.desktop\"}\n")
                  .arg(start.toUTC().toString(Qt::ISODate));
    file.close();

    const QString report = UsageLog::report(14);
    QVERIFY(report.contains(QStringLiteral("20m")));
    QVERIFY(report.contains(QStringLiteral("1 launches")));
    QVERIFY(report.contains(QDate::currentDate().toString(Qt::ISODate)));
}

void TestUsage::reportIgnoresATrailingFocus()
{
    const QDateTime start(QDate::currentDate(), QTime(10, 0)); // local time
    QDir().mkpath(QFileInfo(UsageLog::path()).absolutePath());
    QFile file(UsageLog::path());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << QStringLiteral("{\"at\":\"%1\",\"event\":\"focus\"}\n")
                  .arg(start.toUTC().toString(Qt::ISODate));
    file.close();

    // No unfocus yet: a running session must not be reported as measured time.
    const QString report = UsageLog::report(14);
    QVERIFY(report.contains(QStringLiteral("0h 0m")));
}

void TestUsage::reportWithoutFile()
{
    const QString report = UsageLog::report(14);
    QVERIFY(report.startsWith(QStringLiteral("no usage recorded yet")));
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_STATE_HOME", sandbox.filePath(QStringLiteral("state")).toUtf8());
    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));

    TestUsage test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_usage.moc"
