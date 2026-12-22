#include "platform/Platform.h"
#include "services/ShortcutModel.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QStringConverter>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

class TestShortcuts : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void readsApplicationEntries();
    void skipsNoDisplayAndHidden();
    void skipsNonApplications();
    void keepsTheFirstDuplicate();
    void fallsBackToTheDesktopIdForTheClass();
    void clearsIconsThatDoNotResolve();
    void sortsByName();
    void cleanExecDropsFieldCodes();
    void cleanExecKeepsLiteralPercent();

private:
    QString writeDesktop(const QString &directory, const QString &id, const QString &body);

    QTemporaryDir m_dir;
};

void TestShortcuts::init()
{
    QDir dir(m_dir.path());
    for (const QString &child : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        QDir(dir.filePath(child)).removeRecursively();
}

QString TestShortcuts::writeDesktop(const QString &directory, const QString &id,
                                    const QString &body)
{
    const QString dirPath = m_dir.filePath(directory);
    QDir().mkpath(dirPath);
    const QString path = QDir(dirPath).filePath(id);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return {};
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << body;
    file.close();
    return path;
}

void TestShortcuts::readsApplicationEntries()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("firefox.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Firefox\n"
                                "Exec=firefox %u\nIcon=nonexistent-icon-xyz\n"
                                "StartupWMClass=firefox\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.nameAt(0), QStringLiteral("Firefox"));
    QCOMPARE(model.execForId(QStringLiteral("firefox.desktop")),
             QStringLiteral("firefox %u"));
    QCOMPARE(model.windowClassForId(QStringLiteral("firefox.desktop")),
             QStringLiteral("firefox"));
}

void TestShortcuts::skipsNoDisplayAndHidden()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("visible.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Visible\n"
                                "Exec=visible\n"));
    writeDesktop(QStringLiteral("apps"), QStringLiteral("nodisplay.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=No\n"
                                "Exec=no\nNoDisplay=true\n"));
    writeDesktop(QStringLiteral("apps"), QStringLiteral("hidden.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Hidden\n"
                                "Exec=hidden\nHidden=true\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.nameAt(0), QStringLiteral("Visible"));
}

void TestShortcuts::skipsNonApplications()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("link.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Link\nName=Link\nURL=https://x\n"));
    writeDesktop(QStringLiteral("apps"), QStringLiteral("noexec.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=NoExec\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.count(), 0);
}

void TestShortcuts::keepsTheFirstDuplicate()
{
    writeDesktop(QStringLiteral("system"), QStringLiteral("same.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=System\n"
                                "Exec=system\n"));
    writeDesktop(QStringLiteral("user"), QStringLiteral("same.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=User\n"
                                "Exec=user\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("system")),
                         m_dir.filePath(QStringLiteral("user"))});
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.nameAt(0), QStringLiteral("System"));
}

void TestShortcuts::fallsBackToTheDesktopIdForTheClass()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("org.example.Thing.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Thing\n"
                                "Exec=thing\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.windowClassForId(QStringLiteral("org.example.Thing.desktop")),
             QStringLiteral("org.example.Thing"));
}

void TestShortcuts::clearsIconsThatDoNotResolve()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("bad.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Bad\n"
                                "Exec=bad\nIcon=this-theme-icon-does-not-exist-xyz\n"));
    writeDesktop(QStringLiteral("apps"), QStringLiteral("path.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Path\n"
                                "Exec=path\nIcon=/nonexistent/icon.png\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.iconAt(0), QString());
    QCOMPARE(model.iconAt(1), QString());
}

void TestShortcuts::sortsByName()
{
    writeDesktop(QStringLiteral("apps"), QStringLiteral("z.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Zoom\nExec=z\n"));
    writeDesktop(QStringLiteral("apps"), QStringLiteral("a.desktop"),
                 QStringLiteral("[Desktop Entry]\nType=Application\nName=Ark\nExec=a\n"));

    ShortcutModel model({m_dir.filePath(QStringLiteral("apps"))});
    QCOMPARE(model.nameAt(0), QStringLiteral("Ark"));
    QCOMPARE(model.nameAt(1), QStringLiteral("Zoom"));
}

void TestShortcuts::cleanExecDropsFieldCodes()
{
    QCOMPARE(Platform::cleanExec(QStringLiteral("firefox %u")), QStringLiteral("firefox"));
    QCOMPARE(Platform::cleanExec(QStringLiteral("app --open %f --name %c")),
             QStringLiteral("app --open --name"));
    QCOMPARE(Platform::cleanExec(QStringLiteral("  spaced   out  ")),
             QStringLiteral("spaced out"));
}

void TestShortcuts::cleanExecKeepsLiteralPercent()
{
    QCOMPARE(Platform::cleanExec(QStringLiteral("sh -c 'printf 100%%'")),
             QStringLiteral("sh -c 'printf 100%'"));
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));

    TestShortcuts test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_shortcuts.moc"
