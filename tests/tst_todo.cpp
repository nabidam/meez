#include "services/TodoModel.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QStringConverter>
#include <QTextStream>
#include <QtTest>

class TestTodo : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void createsADefaultFile();
    void parsesOnlyCheckboxes();
    void toggleWritesTheFile();
    void addAppendsAndKeepsOtherLines();
    void uncheckedUppercaseXIsDone();
    void reloadSeesExternalEdits();

private:
    QString writeFile(const QString &contents);

    QTemporaryDir m_dir;
    QString m_path;
};

void TestTodo::init()
{
    m_path = m_dir.filePath(QStringLiteral("todo.md"));
    QFile::remove(m_path);
}

QString TestTodo::writeFile(const QString &contents)
{
    QFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return {};
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << contents;
    file.close();
    return m_path;
}

void TestTodo::createsADefaultFile()
{
    TodoModel model(m_path);
    QVERIFY(QFile::exists(m_path));
    QVERIFY(model.count() >= 1);
}

void TestTodo::parsesOnlyCheckboxes()
{
    writeFile(QStringLiteral("# Todo\n\nSome prose.\n- [ ] first\n- [x] second\n  - [ ] nested\n"));
    TodoModel model(m_path);
    QCOMPARE(model.count(), 3);
    QCOMPARE(model.data(model.index(0), TodoModel::TextRole).toString(), QStringLiteral("first"));
    QCOMPARE(model.data(model.index(0), TodoModel::DoneRole).toBool(), false);
    QCOMPARE(model.data(model.index(1), TodoModel::DoneRole).toBool(), true);
    QCOMPARE(model.data(model.index(2), TodoModel::TextRole).toString(), QStringLiteral("nested"));
}

void TestTodo::toggleWritesTheFile()
{
    writeFile(QStringLiteral("- [ ] first\n- [x] second\n"));
    TodoModel model(m_path);
    QCOMPARE(model.count(), 2);

    model.toggle(0);
    QCOMPARE(model.data(model.index(0), TodoModel::DoneRole).toBool(), true);

    QFile file(m_path);
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contents = QString::fromUtf8(file.readAll());
    file.close();
    QVERIFY(contents.contains(QStringLiteral("- [x] first")));

    TodoModel reloaded(m_path);
    QCOMPARE(reloaded.data(reloaded.index(0), TodoModel::DoneRole).toBool(), true);
}

void TestTodo::addAppendsAndKeepsOtherLines()
{
    writeFile(QStringLiteral("# Todo\n\n- [ ] first\n"));
    TodoModel model(m_path);
    model.add(QStringLiteral("  second   task  "));

    QCOMPARE(model.count(), 2);
    QCOMPARE(model.data(model.index(1), TodoModel::TextRole).toString(),
             QStringLiteral("second task"));

    QFile file(m_path);
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contents = QString::fromUtf8(file.readAll());
    file.close();
    QVERIFY(contents.startsWith(QStringLiteral("# Todo")));
    QVERIFY(contents.contains(QStringLiteral("- [ ] first")));
    QVERIFY(contents.contains(QStringLiteral("- [ ] second task")));
}

void TestTodo::uncheckedUppercaseXIsDone()
{
    writeFile(QStringLiteral("- [X] done\n"));
    TodoModel model(m_path);
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.data(model.index(0), TodoModel::DoneRole).toBool(), true);
}

void TestTodo::reloadSeesExternalEdits()
{
    writeFile(QStringLiteral("- [ ] first\n"));
    TodoModel model(m_path);
    QCOMPARE(model.count(), 1);

    {
        QFile file(m_path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
        QTextStream stream(&file);
        stream.setEncoding(QStringConverter::Utf8);
        stream << "- [ ] first\n- [ ] second\n- [ ] third\n";
    }

    model.load();
    QCOMPARE(model.count(), 3);
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("meez"));
    QCoreApplication::setOrganizationName(QString());

    TestTodo test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_todo.moc"
