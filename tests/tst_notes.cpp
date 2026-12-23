#include "services/MarkdownRenderer.h"
#include "services/NotesLibrary.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

// The Notes services behind the widget: one Markdown file per card (R6), fail
// closed on every unreadable or unwritable path and on every id that could leave
// the directory (R7), and a Markdown preview with no parser in QML. Every test
// works inside a QTemporaryDir; no real notes directory is read or written.
class TestNotes : public QObject
{
    Q_OBJECT

private slots:
    void createMakesAMissingDirectory();
    void createIsIdempotentAndNeverOverwrites();
    void writeKeepsExactUtf8Bytes();
    void writeReplacesTheFileAtomically();
    void duplicateCopiesTheBytes();
    void duplicateWithoutASourceStartsEmpty();
    void duplicateRejectsAnInvalidSource();
    void unsafeIdsAreRefused();
    void symlinkTargetIsNeverWritten();
    void missingFileIsTheEmptyState();
    void unreadableFileIsNeverOverwritten();
    void readErrorClearsAfterRecovery();
    void failedCreateStaysVisibleThroughRead();
    void readOnlyDirectoryFailsClosed();
    void externalWriteIsReportedOnce();
    void ownWriteIsNotAnExternalChange();
    void externalDeleteIsReported();
    void watcherReportsAnUnreadableNote();
    void scanKeepsWatchingExistingNotes();
    void recreatedDirectoryIsWatchedAgain();
    void markdownRendersTheDocumentedSubset();
    void markdownRendersAutolinks();
    void markdownFallsBackToEscapedPlainText();
};

namespace {

QByteArray fileBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QStringList noteFiles(const QString &directory)
{
    return QDir(directory).entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
}

} // namespace

void TestNotes::createMakesAMissingDirectory()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    // Nested and absent: the library is the one that makes it, so a first run
    // cannot land the file somewhere unexpected.
    const QString directory = temp.filePath(QStringLiteral("missing/nested/notes"));
    QVERIFY(!QDir(directory).exists());

    NotesLibrary notes(directory);
    QCOMPARE(notes.directory(), directory);
    QVERIFY(QDir(directory).exists());

    QVERIFY(notes.create(QStringLiteral("w_notes_first")));
    const QString path = notes.pathFor(QStringLiteral("w_notes_first"));
    QVERIFY(path.startsWith(directory + QLatin1Char('/')));
    QVERIFY(path.endsWith(QStringLiteral("w_notes_first.md")));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(fileBytes(path), QByteArray());
    QCOMPARE(notes.read(QStringLiteral("w_notes_first")), QString());
    QCOMPARE(notes.lastErrorFor(QStringLiteral("w_notes_first")), QString());
}

void TestNotes::createIsIdempotentAndNeverOverwrites()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    const QString markdown = QStringLiteral("# Keep me\n\n- [ ] untouched");
    QVERIFY(notes.write(QStringLiteral("w_notes_keep"), markdown));
    const QString path = notes.pathFor(QStringLiteral("w_notes_keep"));
    const QByteArray before = fileBytes(path);
    const int revision = notes.revision();

    // Re-creating a card must open its existing note, not reset it.
    QVERIFY(notes.create(QStringLiteral("w_notes_keep")));
    QCOMPARE(fileBytes(path), before);
    QCOMPARE(notes.read(QStringLiteral("w_notes_keep")), markdown);
    QCOMPARE(notes.revision(), revision);
    QCOMPARE(notes.lastErrorFor(QStringLiteral("w_notes_keep")), QString());

    // A file that was already on disk is adopted, not announced: the pending
    // watcher scan for it is not an "external change" the user caused.
    QFile existing(temp.filePath(QStringLiteral("w_notes_existing.md")));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    QVERIFY(existing.write("# written before the library knew it") > 0);
    existing.close();

    QVERIFY(notes.create(QStringLiteral("w_notes_existing")));
    QCOMPARE(fileBytes(temp.filePath(QStringLiteral("w_notes_existing.md"))),
             QByteArray("# written before the library knew it"));

    QSignalSpy external(&notes, &NotesLibrary::notesChanged);
    QTest::qWait(200);
    QCOMPARE(external.count(), 0);
}

void TestNotes::writeKeepsExactUtf8Bytes()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    // No trailing newline, mixed scripts and an emoji: the editor stores exactly
    // the bytes the user typed (R6).
    const QString markdown =
        QStringLiteral("# Today\n\n- [ ] review M3\n\nسلام دنیا 🎉 `code` *emphasis*");
    QVERIFY(notes.write(QStringLiteral("w_notes_utf8"), markdown));
    const QString path = notes.pathFor(QStringLiteral("w_notes_utf8"));
    QCOMPARE(fileBytes(path), markdown.toUtf8());
    QVERIFY(!fileBytes(path).endsWith('\n'));
    QCOMPARE(notes.read(QStringLiteral("w_notes_utf8")), markdown);

    const QString replaced = QStringLiteral("# Later\n\nسلام");
    QVERIFY(notes.write(QStringLiteral("w_notes_utf8"), replaced));
    QCOMPARE(fileBytes(path), replaced.toUtf8());
    QCOMPARE(notes.read(QStringLiteral("w_notes_utf8")), replaced);
}

void TestNotes::writeReplacesTheFileAtomically()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.write(QStringLiteral("w_notes_atomic"), QStringLiteral("first")));
    const QString path = notes.pathFor(QStringLiteral("w_notes_atomic"));

    // A handle on the old file proves QSaveFile renamed a finished temp file over
    // the note: the handle keeps reading the old bytes. An in-place truncate would
    // have changed the bytes under it.
    QFile open(path);
    QVERIFY(open.open(QIODevice::ReadOnly));

    QVERIFY(notes.write(QStringLiteral("w_notes_atomic"), QStringLiteral("second")));
    QCOMPARE(fileBytes(path), QByteArray("second"));
    QCOMPARE(open.readAll(), QByteArray("first"));
    open.close();

    // No half-written temp file is left beside the note.
    QCOMPARE(noteFiles(temp.path()), QStringList{QStringLiteral("w_notes_atomic.md")});
}

void TestNotes::duplicateCopiesTheBytes()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    const QString source = QStringLiteral("# Source\n\n- [x] done");
    QVERIFY(notes.write(QStringLiteral("w_notes_source"), source));
    QVERIFY(notes.create(QStringLiteral("w_notes_copy"), QStringLiteral("w_notes_source")));

    const QString sourcePath = notes.pathFor(QStringLiteral("w_notes_source"));
    const QString copyPath = notes.pathFor(QStringLiteral("w_notes_copy"));
    QVERIFY(sourcePath != copyPath);
    QCOMPARE(fileBytes(copyPath), source.toUtf8());
    QCOMPARE(notes.read(QStringLiteral("w_notes_copy")), source);

    // A copy, not a share: editing one leaves the other byte-identical.
    QVERIFY(notes.write(QStringLiteral("w_notes_copy"), QStringLiteral("changed")));
    QCOMPARE(fileBytes(sourcePath), source.toUtf8());
    QCOMPARE(fileBytes(copyPath), QByteArray("changed"));
    QCOMPARE(notes.read(QStringLiteral("w_notes_source")), source);
}

void TestNotes::duplicateWithoutASourceStartsEmpty()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.create(QStringLiteral("w_notes_from_nowhere"),
                         QStringLiteral("w_notes_ghost")));
    const QString path = notes.pathFor(QStringLiteral("w_notes_from_nowhere"));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(fileBytes(path), QByteArray());
    QCOMPARE(notes.read(QStringLiteral("w_notes_from_nowhere")), QString());
    QCOMPARE(notes.lastErrorFor(QStringLiteral("w_notes_from_nowhere")), QString());
}

void TestNotes::unsafeIdsAreRefused()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString directory = temp.filePath(QStringLiteral("notes"));
    NotesLibrary notes(directory);

    const QStringList unsafe{QStringLiteral("../escape"), QStringLiteral("a/b"),
                             QString(), QStringLiteral("..")};
    QSignalSpy errors(&notes, &NotesLibrary::error);
    for (const QString &id : unsafe) {
        QVERIFY2(notes.pathFor(id).isEmpty(),
                 qPrintable(QStringLiteral("pathFor accepted \"%1\"").arg(id)));
        QVERIFY2(!notes.write(id, QStringLiteral("# nope")),
                 qPrintable(QStringLiteral("write accepted \"%1\"").arg(id)));
        QVERIFY2(!notes.lastErrorFor(id).isEmpty(),
                 qPrintable(QStringLiteral("write refused \"%1\" without an error").arg(id)));
        QVERIFY2(!notes.create(id),
                 qPrintable(QStringLiteral("create accepted \"%1\"").arg(id)));
        QVERIFY2(!notes.lastErrorFor(id).isEmpty(),
                 qPrintable(QStringLiteral("create refused \"%1\" without an error").arg(id)));
    }
    QCOMPARE(errors.count(), 8);

    // Every refusal is reported against the card that asked.
    QCOMPARE(errors.at(0).at(0).toString(), QStringLiteral("../escape"));

    // Nothing escaped: the temporary root holds the notes directory and nothing
    // else, so "../escape" never became <root>/escape.md.
    QCOMPARE(QDir(temp.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
             QStringList{QStringLiteral("notes")});
    QVERIFY(!QFileInfo::exists(temp.filePath(QStringLiteral("escape.md"))));
    QVERIFY(noteFiles(directory).isEmpty());
}

void TestNotes::duplicateRejectsAnInvalidSource()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    // A source id that cannot name a note is a caller bug. Creating an empty note
    // would hide it, so the create fails with an error and writes nothing.
    QSignalSpy errors(&notes, &NotesLibrary::error);
    const QString id = QStringLiteral("w_notes_bad_copy");
    QVERIFY(!notes.create(id, QStringLiteral("../escape")));
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    QCOMPARE(errors.count(), 1);
    QVERIFY(!QFileInfo::exists(notes.pathFor(id)));
    QVERIFY(noteFiles(temp.path()).isEmpty());

    // A valid id whose file is missing keeps the documented empty-note behaviour.
    const QString empty = QStringLiteral("w_notes_copy_of_nothing");
    QVERIFY(notes.create(empty, QStringLiteral("w_notes_ghost")));
    QCOMPARE(fileBytes(notes.pathFor(empty)), QByteArray());
    QVERIFY(notes.lastErrorFor(empty).isEmpty());
}

void TestNotes::symlinkTargetIsNeverWritten()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString directory = temp.filePath(QStringLiteral("notes"));
    NotesLibrary notes(directory);

    // A note path that is already a symlink to a file outside the directory: the
    // card must be refused rather than writing through the link (R7).
    const QString outside = temp.filePath(QStringLiteral("outside.txt"));
    QFile target(outside);
    QVERIFY(target.open(QIODevice::WriteOnly));
    QVERIFY(target.write("outside bytes") > 0);
    target.close();

    const QString id = QStringLiteral("w_notes_link");
    const QString path = notes.pathFor(id);
    QVERIFY(QFile::link(outside, path));
    QVERIFY(QFileInfo(path).isSymLink());

    QSignalSpy errors(&notes, &NotesLibrary::error);
    QVERIFY(!notes.write(id, QStringLiteral("# replaced")));
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    QVERIFY(!notes.create(id));
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    // Reading through the link is refused too: showing foreign content would
    // make the refused write look harmless.
    QCOMPARE(notes.read(id), QString());
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    QCOMPARE(errors.count(), 3);

    // The link is preserved and the target is byte-identical.
    QVERIFY(QFileInfo(path).isSymLink());
    QCOMPARE(fileBytes(outside), QByteArray("outside bytes"));
}

void TestNotes::missingFileIsTheEmptyState()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    // A missing note is the empty state, not a failure: no error, no revision.
    const int revision = notes.revision();
    QCOMPARE(notes.read(QStringLiteral("w_notes_absent")), QString());
    QVERIFY(notes.lastErrorFor(QStringLiteral("w_notes_absent")).isEmpty());
    QVERIFY(!notes.exists(QStringLiteral("w_notes_absent")));
    QCOMPARE(notes.revision(), revision);

    // An id that is refused has no path at all, so no read can touch one.
    QCOMPARE(notes.read(QStringLiteral("../nope")), QString());
    QVERIFY(notes.pathFor(QStringLiteral("../nope")).isEmpty());
}

void TestNotes::unreadableFileIsNeverOverwritten()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.write(QStringLiteral("w_notes_locked"), QStringLiteral("# precious\n")));
    const QString path = notes.pathFor(QStringLiteral("w_notes_locked"));
    const QByteArray before = fileBytes(path);
    QVERIFY(QFile::setPermissions(path, QFile::Permissions()));

    // Root and some filesystems ignore file permissions. Restore the file and say
    // so instead of asserting something the environment cannot express.
    bool stillReadable = false;
    {
        QFile probe(path);
        stillReadable = probe.open(QIODevice::ReadOnly);
        probe.close();
    }
    if (stillReadable) {
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("file permissions are not enforced here; cannot make a file unreadable");
    }

    QSignalSpy errors(&notes, &NotesLibrary::error);
    QCOMPARE(notes.read(QStringLiteral("w_notes_locked")), QString());
    QVERIFY(!notes.lastErrorFor(QStringLiteral("w_notes_locked")).isEmpty());
    QCOMPARE(errors.count(), 1);

    // The user's bytes win: a save over a path this library could not read is
    // refused, not attempted.
    QVERIFY(!notes.write(QStringLiteral("w_notes_locked"), QStringLiteral("# replaced\n")));
    QVERIFY(!notes.lastErrorFor(QStringLiteral("w_notes_locked")).isEmpty());

    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    QCOMPARE(fileBytes(path), before);
}

void TestNotes::readErrorClearsAfterRecovery()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    const QString id = QStringLiteral("w_notes_recover");
    const QString markdown = QStringLiteral("# v1\n");
    QVERIFY(notes.write(id, markdown));
    const QString path = notes.pathFor(id);
    QVERIFY(QFile::setPermissions(path, QFile::Permissions()));

    bool stillReadable = false;
    {
        QFile probe(path);
        stillReadable = probe.open(QIODevice::ReadOnly);
        probe.close();
    }
    if (stillReadable) {
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("file permissions are not enforced here; cannot make a file unreadable");
    }

    QSignalSpy errors(&notes, &NotesLibrary::error);
    QCOMPARE(notes.read(id), QString());
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    QCOMPARE(errors.count(), 1);
    // A save on top of the read failure is refused, not attempted.
    QVERIFY(!notes.write(id, QStringLiteral("# replaced\n")));

    // The file reads again: the read error is gone and so is the save refusal.
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    QCOMPARE(notes.read(id), markdown);
    QVERIFY(notes.lastErrorFor(id).isEmpty());
    QVERIFY(notes.write(id, QStringLiteral("# v2\n")));

    QCOMPARE(fileBytes(path), QByteArray("# v2\n"));
}

void TestNotes::failedCreateStaysVisibleThroughRead()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString directory = temp.filePath(QStringLiteral("notes"));
    NotesLibrary notes(directory);

    // A directory that exists but cannot be written: create() fails and its error
    // must survive the card's own read() of the (still missing) file, or the card
    // shows "This note is empty" forever (R7).
    QVERIFY(notes.write(QStringLiteral("w_notes_kept"), QStringLiteral("# kept\n")));
    const QFile::Permissions writable = QFile::permissions(directory);
    QVERIFY(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    bool enforced = true;
    {
        QFile probe(directory + QStringLiteral("/probe.tmp"));
        enforced = !probe.open(QIODevice::WriteOnly);
        if (!enforced) {
            probe.close();
            probe.remove();
        }
    }
    if (!enforced) {
        QVERIFY(QFile::setPermissions(directory, writable));
        QSKIP("directory permissions are not enforced here; cannot make a directory read-only");
    }

    QSignalSpy errors(&notes, &NotesLibrary::error);
    const QString absent = QStringLiteral("w_notes_new");
    QVERIFY(!notes.create(absent));
    QVERIFY(!notes.lastErrorFor(absent).isEmpty());

    QCOMPARE(notes.read(absent), QString());
    QVERIFY2(!notes.lastErrorFor(absent).isEmpty(),
             "read() of the missing file erased the create failure");
    QCOMPARE(errors.count(), 1);

    QVERIFY(QFile::setPermissions(directory, writable));
    QVERIFY(!QFileInfo::exists(notes.pathFor(absent)));
}

void TestNotes::readOnlyDirectoryFailsClosed()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString directory = temp.filePath(QStringLiteral("notes"));
    NotesLibrary notes(directory);

    QVERIFY(notes.write(QStringLiteral("w_notes_kept"), QStringLiteral("# kept\n")));
    const QString path = notes.pathFor(QStringLiteral("w_notes_kept"));
    const QByteArray before = fileBytes(path);
    const int revision = notes.revision();

    const QFile::Permissions writable = QFile::permissions(directory);
    QVERIFY(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    bool enforced = true;
    {
        QFile probe(directory + QStringLiteral("/probe.tmp"));
        enforced = !probe.open(QIODevice::WriteOnly);
        if (!enforced) {
            probe.close();
            probe.remove();
        }
    }
    if (!enforced) {
        QVERIFY(QFile::setPermissions(directory, writable));
        QSKIP("directory permissions are not enforced here; cannot make a directory read-only");
    }

    QSignalSpy errors(&notes, &NotesLibrary::error);
    QVERIFY(!notes.write(QStringLiteral("w_notes_kept"), QStringLiteral("# lost\n")));
    QVERIFY(!notes.lastErrorFor(QStringLiteral("w_notes_kept")).isEmpty());
    QVERIFY(!notes.create(QStringLiteral("w_notes_new")));
    QVERIFY(!notes.lastErrorFor(QStringLiteral("w_notes_new")).isEmpty());
    QCOMPARE(errors.count(), 2);
    QCOMPARE(notes.revision(), revision);

    QVERIFY(QFile::setPermissions(directory, writable));
    QCOMPARE(fileBytes(path), before);
    QVERIFY(!QFileInfo::exists(directory + QStringLiteral("/w_notes_new.md")));
    QCOMPARE(noteFiles(directory), QStringList{QStringLiteral("w_notes_kept.md")});
}

void TestNotes::externalWriteIsReportedOnce()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.write(QStringLiteral("w_notes_ext"), QStringLiteral("# v1")));
    // Let the watcher absorb the library's own write first, so the outside edit
    // below is the only change it can see.
    QTest::qWait(150);

    QSignalSpy changed(&notes, &NotesLibrary::changed);
    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    QFile outside(notes.pathFor(QStringLiteral("w_notes_ext")));
    QVERIFY(outside.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(outside.write("# v2 from another editor") > 0);
    outside.close();

    QTRY_COMPARE_WITH_TIMEOUT(external.count(), 1, 5000);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.at(0).at(0).toString(), QStringLiteral("w_notes_ext"));
    QCOMPARE(notes.read(QStringLiteral("w_notes_ext")),
             QStringLiteral("# v2 from another editor"));

    // Exactly once: the directory and the file watch may both fire, but the
    // second scan sees the same bytes and stays quiet.
    QTest::qWait(150);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.count(), 1);
}

void TestNotes::ownWriteIsNotAnExternalChange()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.write(QStringLiteral("w_notes_own"), QStringLiteral("# one")));
    QSignalSpy changed(&notes, &NotesLibrary::changed);
    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    QVERIFY(notes.write(QStringLiteral("w_notes_own"), QStringLiteral("# two")));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.count(), 0);

    // The rename the save performed reaches the watcher; it must not be reported
    // as somebody else's edit, or the open editor would warn about its own save.
    QTest::qWait(200);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.count(), 0);
    QCOMPARE(notes.read(QStringLiteral("w_notes_own")), QStringLiteral("# two"));
}

void TestNotes::externalDeleteIsReported()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    QVERIFY(notes.create(QStringLiteral("w_notes_gone")));
    QTest::qWait(150);

    QSignalSpy changed(&notes, &NotesLibrary::changed);
    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    QVERIFY(QFile::remove(notes.pathFor(QStringLiteral("w_notes_gone"))));

    QTRY_COMPARE_WITH_TIMEOUT(external.count(), 1, 5000);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.at(0).at(0).toString(), QStringLiteral("w_notes_gone"));

    // Back to the empty state, and not an error: the card may be rewritten.
    QCOMPARE(notes.read(QStringLiteral("w_notes_gone")), QString());
    QVERIFY(notes.lastErrorFor(QStringLiteral("w_notes_gone")).isEmpty());
    QVERIFY(notes.write(QStringLiteral("w_notes_gone"), QStringLiteral("# back")));
    QCOMPARE(notes.read(QStringLiteral("w_notes_gone")), QStringLiteral("# back"));
}

void TestNotes::watcherReportsAnUnreadableNote()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    const QString id = QStringLiteral("w_notes_watched");
    QVERIFY(notes.write(id, QStringLiteral("# watched\n")));
    const QString path = notes.pathFor(id);
    const QByteArray before = fileBytes(path);
    QTest::qWait(150); // let the watcher absorb the library's own write

    QVERIFY(QFile::setPermissions(path, QFile::Permissions()));
    bool stillReadable = false;
    {
        QFile probe(path);
        stillReadable = probe.open(QIODevice::ReadOnly);
        probe.close();
    }
    if (stillReadable) {
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("file permissions are not enforced here; cannot make a file unreadable");
    }

    QSignalSpy errors(&notes, &NotesLibrary::error);
    QSignalSpy changed(&notes, &NotesLibrary::changed);
    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    // An unrelated directory event makes the scan look at the note. A file it
    // cannot read is reported, and it is a failure, not a change: no revision.
    QFile trigger(temp.filePath(QStringLiteral("trigger.txt")));
    QVERIFY(trigger.open(QIODevice::WriteOnly));
    QVERIFY(trigger.write("x") > 0);
    trigger.close();

    QTRY_VERIFY_WITH_TIMEOUT(errors.count() >= 1, 5000);
    QCOMPARE(errors.at(0).at(0).toString(), id);
    QVERIFY(!notes.lastErrorFor(id).isEmpty());
    QCOMPARE(changed.count(), 0);
    QCOMPARE(external.count(), 0);

    // The bytes were never touched.
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    QCOMPARE(fileBytes(path), before);
}

void TestNotes::scanKeepsWatchingExistingNotes()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    NotesLibrary notes(temp.path());

    const QString id = QStringLiteral("w_notes_stable");
    QVERIFY(notes.write(id, QStringLiteral("# one")));
    QTest::qWait(150);

    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    // A directory change triggers a scan and a watch rebuild. The existing note's
    // own watch must survive that rebuild, or an edit right afterwards is missed.
    QFile trigger(temp.filePath(QStringLiteral("README.txt")));
    QVERIFY(trigger.open(QIODevice::WriteOnly));
    QVERIFY(trigger.write("x") > 0);
    trigger.close();
    QTest::qWait(200);
    QCOMPARE(external.count(), 0);

    QFile outside(notes.pathFor(id));
    QVERIFY(outside.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(outside.write("# two") > 0);
    outside.close();

    QTRY_COMPARE_WITH_TIMEOUT(external.count(), 1, 5000);
    QCOMPARE(external.at(0).at(0).toString(), id);
    QCOMPARE(notes.read(id), QStringLiteral("# two"));
}

void TestNotes::recreatedDirectoryIsWatchedAgain()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString directory = temp.filePath(QStringLiteral("notes"));
    NotesLibrary notes(directory);

    QVERIFY(notes.write(QStringLiteral("w_notes_before"), QStringLiteral("# before")));
    QTest::qWait(150); // let the watcher absorb the library's own write
    const int revisionBefore = notes.revision();

    // Delete the directory behind the library's back and give the watcher one
    // event-loop turn to notice. The missing-directory scan must arm the parent
    // watch now: recreating the directory is only an event through that watch.
    QVERIFY(QDir(directory).removeRecursively());
    QTest::qWait(200);
    QVERIFY(QDir().mkpath(directory));
    // The first scan of the recreated (empty) directory reports the old note as
    // gone. Waiting for that revision makes the spies below about the new note
    // only, instead of racing the deletion event.
    QTRY_COMPARE_WITH_TIMEOUT(notes.revision(), revisionBefore + 1, 5000);

    QSignalSpy changed(&notes, &NotesLibrary::changed);
    QSignalSpy external(&notes, &NotesLibrary::notesChanged);

    QFile file(directory + QStringLiteral("/w_notes_after.md"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("# after") > 0);
    file.close();

    QTRY_COMPARE_WITH_TIMEOUT(external.count(), 1, 5000);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(external.at(0).at(0).toString(), QStringLiteral("w_notes_after"));
    QCOMPARE(notes.read(QStringLiteral("w_notes_after")), QStringLiteral("# after"));
}

void TestNotes::markdownRendersTheDocumentedSubset()
{
    MarkdownRenderer renderer;
    const QString markdown = QStringLiteral("# Today\n"
                                           "\n"
                                           "- one\n"
                                           "- two\n"
                                           "\n"
                                           "Some *emphasis* and **strong** text.\n"
                                           "\n"
                                           "[Meez](https://example.com)\n"
                                           "\n"
                                           "`inline`\n"
                                           "\n"
                                           "```\n"
                                           "block\n"
                                           "```\n");
    const QString html = renderer.toHtml(markdown);

    QVERIFY2(html.contains(QStringLiteral("<h1")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<ul")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<li")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("font-style:italic")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("font-weight:")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("href=\"https://example.com\"")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<pre")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("font-family:")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("block")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("Today")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("one")) && html.contains(QStringLiteral("two")),
             qPrintable(html));

    // The card renders this as rich text; QML never sees the Markdown.
    QVERIFY(!html.contains(QStringLiteral("# Today")));
    QVERIFY(!html.contains(QStringLiteral("**strong**")));
    QVERIFY(!html.contains(QStringLiteral("```")));

    // A link is legible on the card: no exporter colour is baked into the HTML,
    // so Text.linkColor (theme.accent, 8.62:1) is the one that renders. The
    // anchor and its text survive, so the link stays clickable (R6, DESIGN).
    QVERIFY2(!html.contains(QStringLiteral("#0000ff")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral(">Meez<")), qPrintable(html));
    static const QRegularExpression anchor(QStringLiteral("<a\\s[^>]*>.*?</a>"),
                                           QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch anchorMatch = anchor.match(html);
    QVERIFY2(anchorMatch.hasMatch(), qPrintable(html));
    QVERIFY2(!anchorMatch.captured(0).contains(QStringLiteral("color:")),
             qPrintable(anchorMatch.captured(0)));
}

void TestNotes::markdownRendersAutolinks()
{
    MarkdownRenderer renderer;

    // A GFM autolink is link syntax, not a raw tag: the guard must not escape the
    // whole document for it (R6: links render).
    const QString url = renderer.toHtml(QStringLiteral("<https://example.com>"));
    QVERIFY2(url.contains(QStringLiteral("href=\"https://example.com\"")), qPrintable(url));
    QVERIFY2(!url.contains(QStringLiteral("&lt;https")), qPrintable(url));
    QVERIFY2(!url.contains(QStringLiteral("#0000ff")), qPrintable(url));

    const QString mail = renderer.toHtml(QStringLiteral("write to <owner@example.com>"));
    QVERIFY2(mail.contains(QStringLiteral("href=\"mailto:owner@example.com\"")), qPrintable(mail));
    QVERIFY2(!mail.contains(QStringLiteral("&lt;owner")), qPrintable(mail));

    const QString explicitMailto = renderer.toHtml(QStringLiteral("<mailto:owner@example.com>"));
    QVERIFY2(explicitMailto.contains(QStringLiteral("href=\"mailto:owner@example.com\"")),
             qPrintable(explicitMailto));
    QVERIFY2(!explicitMailto.contains(QStringLiteral("&lt;mailto")), qPrintable(explicitMailto));

    // Real tags are still refused: an autolink exception is not a hole in the
    // raw-HTML guard.
    const QString tagged = renderer.toHtml(QStringLiteral("<div>hi</div>"));
    QVERIFY2(tagged.contains(QStringLiteral("&lt;div&gt;")), qPrintable(tagged));
    QVERIFY2(!tagged.contains(QStringLiteral("<div>")), qPrintable(tagged));
}

void TestNotes::markdownFallsBackToEscapedPlainText()
{
    MarkdownRenderer renderer;

    QCOMPARE(renderer.toHtml(QString()), QString());
    QCOMPARE(renderer.toHtml(QStringLiteral("")), QString());

    // Plain text is escaped, never interpreted: no raw tag reaches the rich-text
    // control.
    const QString plain = QStringLiteral("plain text 100% & more");
    const QString html = renderer.toHtml(plain);
    QVERIFY2(!html.isEmpty(), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("&amp;")), qPrintable(html));
    QVERIFY2(!html.contains(QStringLiteral("&amp;amp;")), qPrintable(html));

    // A comparison sign is text, not a tag.
    const QString lessThan = renderer.toHtml(QStringLiteral("x < y and 1 < 2, <3"));
    QVERIFY2(lessThan.contains(QStringLiteral("&lt; y")), qPrintable(lessThan));
    QVERIFY2(lessThan.contains(QStringLiteral("&lt;3")), qPrintable(lessThan));

    // A stray tag would make Qt drop the text around it. The preview shows the
    // note literally instead of losing words (R6).
    const QString tagged = QStringLiteral("plain & <text> [unclosed link( 100%");
    const QString taggedHtml = renderer.toHtml(tagged);
    QVERIFY2(taggedHtml.contains(QStringLiteral("&amp;")), qPrintable(taggedHtml));
    QVERIFY2(taggedHtml.contains(QStringLiteral("&lt;text&gt;")), qPrintable(taggedHtml));
    QVERIFY2(taggedHtml.contains(QStringLiteral("unclosed link( 100%")), qPrintable(taggedHtml));
    QVERIFY2(!taggedHtml.contains(QStringLiteral("<text>")), qPrintable(taggedHtml));

    const QString scriptHtml = renderer.toHtml(QStringLiteral("<script>alert(1)</script>"));
    QVERIFY2(scriptHtml.contains(QStringLiteral("&lt;script&gt;")), qPrintable(scriptHtml));
    QVERIFY2(!scriptHtml.contains(QStringLiteral("<script>")), qPrintable(scriptHtml));

    // A tag inside a code sample is code: it still renders as a code block, not
    // as a whole-document fallback.
    const QString codeHtml = renderer.toHtml(QStringLiteral("```\n<div>\n```"));
    QVERIFY2(codeHtml.contains(QStringLiteral("<pre")), qPrintable(codeHtml));
    QVERIFY2(codeHtml.contains(QStringLiteral("&lt;div&gt;")), qPrintable(codeHtml));

    // Malformed Markdown (an unclosed fence, an unfinished heading) still returns
    // a document instead of an exception or an empty card.
    const QString malformed =
        QStringLiteral("```\ncode without a closing fence\n# not a heading\n\n##");
    const QString malformedHtml = renderer.toHtml(malformed);
    QVERIFY2(!malformedHtml.isEmpty(), qPrintable(malformedHtml));
    QVERIFY2(malformedHtml.contains(QStringLiteral("code without a closing fence")),
             qPrintable(malformedHtml));

    // The documented fallback itself: escaped, with line breaks preserved.
    QCOMPARE(MarkdownRenderer::escapedText(QStringLiteral("<b> & \n")),
             QStringLiteral("<p>&lt;b&gt; &amp; <br/></p>"));
}

int main(int argc, char *argv[])
{
    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setOrganizationName(QString());

    TestNotes test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_notes.moc"
