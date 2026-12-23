#include "services/NotesLibrary.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>

namespace {

const QString kSuffix = QStringLiteral(".md");

} // namespace

NotesLibrary::NotesLibrary(const QString &directory, QObject *parent)
    : QObject(parent)
    , m_directory(directory)
    , m_watcher(new QFileSystemWatcher(this))
{
    // The configured directory is created up front; if that is impossible the
    // per-card error carries the reason and create() fails rather than writing
    // somewhere unexpected.
    if (!m_directory.isEmpty() && !QDir().mkpath(m_directory)) {
        m_directoryError = tr("Could not create the notes directory: %1").arg(m_directory);
    } else if (m_directory.isEmpty()) {
        m_directoryError = tr("The notes directory is not configured.");
    } else {
        rebuildWatches();
    }

    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this] { scanForExternalChanges(); });
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this,
            [this] { scanForExternalChanges(); });
}

bool NotesLibrary::validId(const QString &widgetId)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_-]+$"));
    return pattern.match(widgetId).hasMatch();
}

bool NotesLibrary::isNoteFile(const QString &fileName)
{
    return fileName.endsWith(kSuffix) && fileName.size() > kSuffix.size();
}

QString NotesLibrary::pathFor(const QString &widgetId) const
{
    if (m_directory.isEmpty() || !validId(widgetId))
        return {};
    return m_directory + QLatin1Char('/') + widgetId + kSuffix;
}

bool NotesLibrary::ensureDirectory()
{
    if (m_directory.isEmpty()) {
        m_directoryError = tr("The notes directory is not configured.");
        return false;
    }
    if (QDir().mkpath(m_directory)) {
        m_directoryError.clear();
        return true;
    }
    m_directoryError = tr("Could not create the notes directory: %1").arg(m_directory);
    return false;
}

void NotesLibrary::setOperationError(const QString &widgetId, const QString &message)
{
    m_operationErrors.insert(widgetId, message);
    emit error(widgetId, message);
}

void NotesLibrary::clearOperationError(const QString &widgetId)
{
    m_operationErrors.remove(widgetId);
}

void NotesLibrary::setReadError(const QString &widgetId, const QString &message)
{
    m_readErrors.insert(widgetId, message);
    emit error(widgetId, message);
}

void NotesLibrary::clearReadError(const QString &widgetId)
{
    m_readErrors.remove(widgetId);
}

QString NotesLibrary::lastErrorFor(const QString &widgetId) const
{
    // The operation error wins: after a failed create() or write() the card must
    // keep showing why nothing was written, even if the file is simply missing.
    const auto operation = m_operationErrors.constFind(widgetId);
    if (operation != m_operationErrors.constEnd())
        return operation.value();
    const auto readFailure = m_readErrors.constFind(widgetId);
    if (readFailure != m_readErrors.constEnd())
        return readFailure.value();
    return m_directoryError;
}

bool NotesLibrary::exists(const QString &widgetId) const
{
    const QString path = pathFor(widgetId);
    return !path.isEmpty() && QFileInfo::exists(path);
}

bool NotesLibrary::readBytes(const QString &path, QByteArray *bytes, QString *error) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    *bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

QString NotesLibrary::read(const QString &widgetId)
{
    const QString path = pathFor(widgetId);
    if (path.isEmpty())
        return {};

    QFileInfo info(path);
    if (info.isSymLink()) {
        // A note file that is a symlink may name anything outside the notes
        // directory. Reading it would show foreign content and make a refused
        // write look harmless, so treat the link as an unreadable file (R7).
        m_unreadable.insert(widgetId);
        setReadError(widgetId, tr("Refusing to read %1: it is a symbolic link.")
                                   .arg(info.fileName()));
        return {};
    }
    if (!info.exists()) {
        // A missing file is the empty state, not an error. A stale read error is
        // dropped (the file is gone); an operation error is not: a create() that
        // failed is why the file is missing, and the card must still say so (R7).
        m_known.remove(widgetId);
        m_unreadable.remove(widgetId);
        clearReadError(widgetId);
        return {};
    }

    QByteArray bytes;
    QString problem;
    if (!readBytes(path, &bytes, &problem)) {
        m_unreadable.insert(widgetId);
        setReadError(widgetId, tr("Could not read %1: %2").arg(info.fileName(), problem));
        return {};
    }

    // A successful read of an existing file proves both channels are clean.
    m_unreadable.remove(widgetId);
    clearReadError(widgetId);
    clearOperationError(widgetId);
    m_known.insert(widgetId, bytes);
    return QString::fromUtf8(bytes);
}

bool NotesLibrary::write(const QString &widgetId, const QString &markdown)
{
    if (!validId(widgetId)) {
        setOperationError(widgetId, tr("Invalid note id: %1").arg(widgetId));
        return false;
    }
    if (!ensureDirectory()) {
        setOperationError(widgetId, m_directoryError);
        return false;
    }

    const QString path = pathFor(widgetId);

    // Never follow a symlink: the target may live outside the notes directory, and
    // writing through it would break the "inside the notes directory" guarantee.
    // Refuse instead of resolving (R7).
    if (QFileInfo(path).isSymLink()) {
        setOperationError(widgetId, tr("Refusing to write %1: it is a symbolic link.")
                                       .arg(QFileInfo(path).fileName()));
        return false;
    }

    // Never write over a path that could not be read: the user's bytes win.
    if (QFileInfo::exists(path)) {
        if (m_unreadable.contains(widgetId)) {
            setOperationError(widgetId,
                              tr("Refusing to overwrite %1: the file could not be read.")
                                  .arg(QFileInfo(path).fileName()));
            return false;
        }
        QFile probe(path);
        if (!probe.open(QIODevice::ReadOnly)) {
            setOperationError(widgetId, tr("Could not read %1: %2").arg(QFileInfo(path).fileName(),
                                                                        probe.errorString()));
            return false;
        }
    }

    const QByteArray bytes = markdown.toUtf8();
    QSaveFile file(path);
    // The user-facing sentence names the note, not the absolute path: the card
    // already shows which note it is.
    const QString fileName = QFileInfo(path).fileName();
    if (!file.open(QIODevice::WriteOnly)) {
        setOperationError(widgetId, tr("Could not write %1: %2").arg(fileName, file.errorString()));
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        setOperationError(widgetId, tr("Could not write %1: %2").arg(fileName, file.errorString()));
        return false;
    }
    if (!file.commit()) {
        setOperationError(widgetId, tr("Could not write %1: %2").arg(fileName, file.errorString()));
        return false;
    }

    noteWritten(widgetId, bytes);
    return true;
}

bool NotesLibrary::create(const QString &widgetId, const QString &copyFrom)
{
    if (!validId(widgetId)) {
        setOperationError(widgetId, tr("Invalid note id: %1").arg(widgetId));
        return false;
    }
    if (!ensureDirectory()) {
        setOperationError(widgetId, m_directoryError);
        return false;
    }

    const QString path = pathFor(widgetId);
    if (QFileInfo(path).isSymLink()) {
        // A symlink in the notes directory may point anywhere. Never write
        // through it, and never adopt the file it names (R7).
        setOperationError(widgetId, tr("Refusing to create %1: it is a symbolic link.")
                                       .arg(QFileInfo(path).fileName()));
        return false;
    }
    if (QFileInfo::exists(path)) {
        // Idempotent: a card that is re-created after a restart opens its note.
        // Adopting a file that was already there is not an external change, so its
        // bytes are recorded without a signal; the next watcher scan then stays
        // quiet instead of reporting a note nobody edited.
        if (!m_known.contains(widgetId)) {
            QByteArray existing;
            QString problem;
            if (readBytes(path, &existing, &problem))
                m_known.insert(widgetId, existing);
        }
        clearOperationError(widgetId);
        clearReadError(widgetId);
        return true;
    }

    QByteArray bytes;
    if (!copyFrom.isEmpty() && copyFrom != widgetId) {
        const QString source = pathFor(copyFrom);
        if (source.isEmpty()) {
            // An id that cannot name a note cannot be a copy source. Silently
            // creating an empty note would hide the caller's bug.
            setOperationError(widgetId, tr("Invalid note id to copy: %1").arg(copyFrom));
            return false;
        }
        if (QFileInfo::exists(source)) {
            QString problem;
            if (!readBytes(source, &bytes, &problem)) {
                // Do not replace an unreadable source with an empty note.
                setOperationError(widgetId, tr("Could not copy %1: %2").arg(
                                                 QFileInfo(source).fileName(), problem));
                return false;
            }
        }
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setOperationError(widgetId, tr("Could not create %1: %2").arg(path, file.errorString()));
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        setOperationError(widgetId, tr("Could not create %1: %2").arg(path, file.errorString()));
        return false;
    }

    noteWritten(widgetId, bytes);
    return true;
}

void NotesLibrary::noteWritten(const QString &widgetId, const QByteArray &bytes)
{
    m_known.insert(widgetId, bytes);
    m_unreadable.remove(widgetId);
    // A successful write clears both channels: the file now says what the card
    // says, so an older read or save failure is no longer true.
    clearOperationError(widgetId);
    clearReadError(widgetId);
    ++m_revision;
    emit changed();
    // Deliberately no notesChanged(): the card that just saved already has the
    // text, and re-reading it would fight the open editor.
}

void NotesLibrary::rebuildWatches()
{
    if (m_directory.isEmpty())
        return;

    if (!QDir(m_directory).exists()) {
        // The directory is gone, so there is nothing to watch inside it. Watch its
        // parent instead: recreating the notes directory then becomes a watcher
        // event and the next scan re-arms m_directory, without a restart (R7). The
        // stale file watches go with the directory they belonged to.
        for (const QString &path : m_watcher->files())
            m_watcher->removePath(path);
        const QString parent = QFileInfo(m_directory).absolutePath();
        if (!parent.isEmpty() && parent != m_directory
            && !m_watcher->directories().contains(parent)) {
            m_watcher->addPath(parent);
        }
        return;
    }

    // Incremental: add what is missing and drop only what is gone. Rebuilding the
    // whole set on every scan made the watcher blind during the tear-down and left
    // a window in which an external edit could be missed.
    if (!m_watcher->directories().contains(m_directory))
        m_watcher->addPath(m_directory);

    const QStringList notes =
        QDir(m_directory).entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
    QStringList wanted;
    wanted.reserve(notes.size());
    for (const QString &note : notes) {
        if (!isNoteFile(note))
            continue;
        const QString path = m_directory + QLatin1Char('/') + note;
        wanted.append(path);

        // Prime the known bytes without a signal: the first scan after startup is
        // not an external change, so it must not fire notesChanged().
        const QString widgetId = note.chopped(kSuffix.size());
        if (!m_known.contains(widgetId)) {
            QByteArray bytes;
            QString problem;
            if (readBytes(path, &bytes, &problem))
                m_known.insert(widgetId, bytes);
        }
    }

    const QStringList watched = m_watcher->files();
    for (const QString &path : watched) {
        if (!wanted.contains(path))
            m_watcher->removePath(path);
    }
    for (const QString &path : wanted) {
        if (!watched.contains(path))
            m_watcher->addPath(path);
    }
}

void NotesLibrary::scanForExternalChanges()
{
    if (m_directory.isEmpty())
        return;
    const QDir dir(m_directory);
    if (!dir.exists()) {
        // Re-arm through the parent watch rather than returning blind: a directory
        // that is deleted and recreated must become a watcher event again (R7).
        rebuildWatches();
        return;
    }

    QSet<QString> present;
    const QStringList notes = dir.entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
    for (const QString &fileName : notes) {
        if (!isNoteFile(fileName))
            continue;
        const QString widgetId = fileName.chopped(kSuffix.size());
        present.insert(widgetId);

        QByteArray bytes;
        QString problem;
        if (QFileInfo(dir.filePath(fileName)).isSymLink()) {
            m_unreadable.insert(widgetId);
            setReadError(widgetId, tr("Refusing to read %1: it is a symbolic link.")
                                       .arg(fileName));
            continue;
        }
        if (!readBytes(dir.filePath(fileName), &bytes, &problem)) {
            // A note that became unreadable while idle must not keep a stale
            // preview and stay silent: report the read failure. It is a failure,
            // not a change, so revision/changed stay put.
            m_unreadable.insert(widgetId);
            setReadError(widgetId, tr("Could not read %1: %2").arg(fileName, problem));
            continue;
        }

        // The file reads again: whatever went wrong is over, even if the bytes
        // did not change.
        clearReadError(widgetId);
        m_unreadable.remove(widgetId);
        if (!m_known.contains(widgetId) || m_known.value(widgetId) != bytes) {
            m_known.insert(widgetId, bytes);
            ++m_revision;
            emit changed();
            // External: another editor, a sync tool, or a file dropped in.
            emit notesChanged(widgetId);
        }
    }

    // A file removed behind the card's back: the card falls back to its empty
    // state instead of showing stale text.
    const QStringList known = m_known.keys();
    for (const QString &widgetId : known) {
        if (present.contains(widgetId))
            continue;
        m_known.remove(widgetId);
        m_unreadable.remove(widgetId);
        clearReadError(widgetId);
        ++m_revision;
        emit changed();
        emit notesChanged(widgetId);
    }

    // An unreadable file that was deleted externally must not keep its read error
    // either: the read failure was about a file that no longer exists.
    const QStringList unreadable = m_unreadable.values();
    for (const QString &widgetId : unreadable) {
        if (present.contains(widgetId))
            continue;
        m_unreadable.remove(widgetId);
        clearReadError(widgetId);
    }

    rebuildWatches();
}
