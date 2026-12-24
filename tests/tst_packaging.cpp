#include "app/Fonts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

// R10: install the real build into a temporary prefix, then check the package as
// a user receives it. The install runs through CMake's own install rules, the
// same rules CPack serves the tarball from, so the file set is not a test copy.
class TestPackaging : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void installSetIsComplete();
    void metainfoValidatesWhenAppstreamIsPresent();
    void embeddedFontsLoadFromTheResource();
    void installedBinaryRunsWithoutTheSourceTree();

private:
    QTemporaryDir m_root;
    QString m_prefix;
};

void TestPackaging::initTestCase()
{
    QVERIFY2(m_root.isValid(), "temporary install root");
    m_prefix = m_root.filePath(QStringLiteral("prefix"));

    QProcess install;
    install.setProcessChannelMode(QProcess::MergedChannels);
    install.setWorkingDirectory(m_root.path());
    install.start(QStringLiteral(MEEZ_CMAKE_COMMAND),
                  {QStringLiteral("--install"), QStringLiteral(MEEZ_BUILD_DIR),
                   QStringLiteral("--prefix"), m_prefix});
    QVERIFY2(install.waitForFinished(120000), qPrintable(install.errorString()));
    QVERIFY2(install.exitCode() == 0,
             qPrintable(QString::fromLocal8Bit(install.readAll())));
    QVERIFY2(QFileInfo::exists(m_prefix + QStringLiteral("/bin/meez")),
             qPrintable(m_prefix));
}

void TestPackaging::installSetIsComplete()
{
    const QStringList expected{
        QStringLiteral("bin/meez"),
        QStringLiteral("share/applications/meez.desktop"),
        QStringLiteral("share/metainfo/org.meez.Board.metainfo.xml"),
        QStringLiteral("share/icons/hicolor/scalable/apps/meez.svg"),
        QStringLiteral("share/licenses/meez/MIT"),
        QStringLiteral("share/licenses/meez/Apache-2.0"),
        QStringLiteral("share/licenses/meez/Vazirmatn-OFL-1.1"),
    };

    for (const QString &relative : expected) {
        const QFileInfo file(m_prefix + QLatin1Char('/') + relative);
        QVERIFY2(file.isFile(), qPrintable(relative));
        QVERIFY2(file.size() > 0, qPrintable(relative));
    }

    const QFileInfo binary(m_prefix + QStringLiteral("/bin/meez"));
    QVERIFY2(binary.isExecutable(), "bin/meez is executable");

    // The desktop file and window class stay `meez`; only AppStream carries the
    // reverse-DNS id, because the shipped Hyprland rule matches `meez`.
    QFile desktop(m_prefix + QStringLiteral("/share/applications/meez.desktop"));
    QVERIFY(desktop.open(QIODevice::ReadOnly));
    const QByteArray desktopText = desktop.readAll();
    QVERIFY2(desktopText.contains("Exec=meez"), desktopText.constData());
    QVERIFY2(desktopText.contains("StartupWMClass=meez"), desktopText.constData());

    QFile metainfo(m_prefix
                   + QStringLiteral("/share/metainfo/org.meez.Board.metainfo.xml"));
    QVERIFY(metainfo.open(QIODevice::ReadOnly));
    const QByteArray metainfoText = metainfo.readAll();
    QVERIFY2(metainfoText.contains("<id>org.meez.Board</id>"), metainfoText.constData());
    QVERIFY2(metainfoText.contains("<binary>meez</binary>"), metainfoText.constData());
}

void TestPackaging::metainfoValidatesWhenAppstreamIsPresent()
{
    const QString appstream = QStandardPaths::findExecutable(QStringLiteral("appstreamcli"));
    if (appstream.isEmpty())
        QSKIP("appstreamcli is not installed");

    QProcess validate;
    validate.setProcessChannelMode(QProcess::MergedChannels);
    validate.start(appstream,
                   {QStringLiteral("validate"), QStringLiteral("--no-net"),
                    m_prefix + QStringLiteral("/share/metainfo/org.meez.Board.metainfo.xml")});
    QVERIFY2(validate.waitForFinished(60000), qPrintable(validate.errorString()));
    const QByteArray report = validate.readAll();
    QVERIFY2(validate.exitCode() == 0,
             qPrintable(QString::fromLocal8Bit(report)));
    QVERIFY2(!report.contains("Validation failed"), report.constData());
}

void TestPackaging::embeddedFontsLoadFromTheResource()
{
    MeezFonts::ensureRegistered();

    const int regular = QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/Vazirmatn-Regular.ttf"));
    QVERIFY2(regular >= 0, "Regular TTF is embedded under qrc:/fonts");
    QVERIFY2(QFontDatabase::applicationFontFamilies(regular).contains(
                 QStringLiteral("Vazirmatn")),
             qPrintable(QFontDatabase::applicationFontFamilies(regular).join(QLatin1Char(','))));

    const int bold = QFontDatabase::addApplicationFont(
        QStringLiteral(":/fonts/Vazirmatn-Bold.ttf"));
    QVERIFY2(bold >= 0, "Bold TTF is embedded under qrc:/fonts");
    QVERIFY2(QFontDatabase::applicationFontFamilies(bold).contains(
                 QStringLiteral("Vazirmatn")),
             qPrintable(QFontDatabase::applicationFontFamilies(bold).join(QLatin1Char(','))));

    const QStringList styles = QFontDatabase::styles(QStringLiteral("Vazirmatn"));
    QVERIFY2(styles.contains(QStringLiteral("Regular")), qPrintable(styles.join(QLatin1Char(','))));
    QVERIFY2(styles.contains(QStringLiteral("Bold")), qPrintable(styles.join(QLatin1Char(','))));
}

void TestPackaging::installedBinaryRunsWithoutTheSourceTree()
{
    QTemporaryDir roots;
    QVERIFY(roots.isValid());

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("XDG_CONFIG_HOME"), roots.filePath(QStringLiteral("config")));
    environment.insert(QStringLiteral("XDG_DATA_HOME"), roots.filePath(QStringLiteral("data")));
    environment.insert(QStringLiteral("XDG_CACHE_HOME"), roots.filePath(QStringLiteral("cache")));
    environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));

    QProcess version;
    version.setProcessEnvironment(environment);
    // The working directory is the install prefix, never the source tree.
    version.setWorkingDirectory(m_prefix);
    version.start(m_prefix + QStringLiteral("/bin/meez"),
                  {QStringLiteral("--version")});
    QVERIFY2(version.waitForFinished(30000), qPrintable(version.errorString()));
    QCOMPARE(version.exitCode(), 0);
    QCOMPARE(QString::fromLocal8Bit(version.readAllStandardOutput()).trimmed(),
             QStringLiteral("meez " MEEZ_PACKAGED_VERSION));

    // The installed binary carries the qrc fonts and finds the OFL licence beside
    // itself, which is the other half of the doctor fonts check.
    QVERIFY(QDir().mkpath(roots.filePath(QStringLiteral("data/meez/notes"))));
    QProcess doctor;
    doctor.setProcessEnvironment(environment);
    doctor.setWorkingDirectory(m_prefix);
    doctor.start(m_prefix + QStringLiteral("/bin/meez"), {QStringLiteral("doctor")});
    QVERIFY2(doctor.waitForFinished(30000), qPrintable(doctor.errorString()));
    const QByteArray report = doctor.readAllStandardOutput();
    QVERIFY2(report.contains("ok fonts"), report.constData());
}

QTEST_MAIN(TestPackaging)

#include "tst_packaging.moc"
