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

void NotesLibrary::setError(const QString &widgetId, const QString &message)
{
    m_errors.insert(widgetId, message);
    emit error(widgetId, message);
}

void NotesLibrary::clearError(const QString &widgetId)
{
    m_errors.remove(widgetId);
}

QString NotesLibrary::lastErrorFor(const QString &widgetId) const
{
    const auto it = m_errors.constFind(widgetId);
    if (it != m_errors.constEnd())
        return it.value();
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
    if (!info.exists()) {
        // A missing file is the empty state, not an error.
        m_known.remove(widgetId);
        m_unreadable.remove(widgetId);
        clearError(widgetId);
        return {};
    }

    QByteArray bytes;
    QString problem;
    if (!readBytes(path, &bytes, &problem)) {
        m_unreadable.insert(widgetId);
        setError(widgetId, tr("Could not read %1: %2").arg(info.fileName(), problem));
        return {};
    }

    m_unreadable.remove(widgetId);
    clearError(widgetId);
    m_known.insert(widgetId, bytes);
    return QString::fromUtf8(bytes);
}

bool NotesLibrary::write(const QString &widgetId, const QString &markdown)
{
    if (!validId(widgetId)) {
        setError(widgetId, tr("Invalid note id: %1").arg(widgetId));
        return false;
    }
    if (!ensureDirectory()) {
        setError(widgetId, lastErrorFor(widgetId));
        return false;
    }

    const QString path = pathFor(widgetId);

    // Never write over a path that could not be read: the user's bytes win.
    if (QFileInfo::exists(path)) {
        if (m_unreadable.contains(widgetId)) {
            setError(widgetId, tr("Refusing to overwrite %1: the file could not be read.")
                                   .arg(QFileInfo(path).fileName()));
            return false;
        }
        QFile probe(path);
        if (!probe.open(QIODevice::ReadOnly)) {
            setError(widgetId, tr("Could not read %1: %2").arg(QFileInfo(path).fileName(),
                                                               probe.errorString()));
            return false;
        }
    }

    const QByteArray bytes = markdown.toUtf8();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(widgetId, tr("Could not write %1: %2").arg(path, file.errorString()));
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        setError(widgetId, tr("Could not write %1: %2").arg(path, file.errorString()));
        return false;
    }
    if (!file.commit()) {
        setError(widgetId, tr("Could not write %1: %2").arg(path, file.errorString()));
        return false;
    }

    noteWritten(widgetId, bytes);
    return true;
}

bool NotesLibrary::create(const QString &widgetId, const QString &copyFrom)
{
    if (!validId(widgetId)) {
        setError(widgetId, tr("Invalid note id: %1").arg(widgetId));
        return false;
    }
    if (!ensureDirectory()) {
        setError(widgetId, lastErrorFor(widgetId));
        return false;
    }

    const QString path = pathFor(widgetId);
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
        clearError(widgetId);
        return true;
    }

    QByteArray bytes;
    if (!copyFrom.isEmpty() && copyFrom != widgetId) {
        const QString source = pathFor(copyFrom);
        if (!source.isEmpty() && QFileInfo::exists(source)) {
            QString problem;
            if (!readBytes(source, &bytes, &problem)) {
                // Do not replace an unreadable source with an empty note.
                setError(widgetId, tr("Could not copy %1: %2").arg(QFileInfo(source).fileName(),
                                                                   problem));
                return false;
            }
        }
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(widgetId, tr("Could not create %1: %2").arg(path, file.errorString()));
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        setError(widgetId, tr("Could not create %1: %2").arg(path, file.errorString()));
        return false;
    }

    noteWritten(widgetId, bytes);
    return true;
}

void NotesLibrary::noteWritten(const QString &widgetId, const QByteArray &bytes)
{
    m_known.insert(widgetId, bytes);
    m_unreadable.remove(widgetId);
    clearError(widgetId);
    ++m_revision;
    emit changed();
    // Deliberately no notesChanged(): the card that just saved already has the
    // text, and re-reading it would fight the open editor.
}

void NotesLibrary::rebuildWatches()
{
    if (m_directory.isEmpty() || !QDir(m_directory).exists())
        return;

    QStringList watched = m_watcher->directories();
    QStringList files = m_watcher->files();
    if (!watched.isEmpty())
        m_watcher->removePaths(watched);
    if (!files.isEmpty())
        m_watcher->removePaths(files);

    m_watcher->addPath(m_directory);

    const QStringList notes =
        QDir(m_directory).entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
    for (const QString &note : notes) {
        const QString path = m_directory + QLatin1Char('/') + note;
        m_watcher->addPath(path);

        // Prime the known bytes without a signal: the first scan after startup is
        // not an external change, so it must not fire notesChanged().
        const QString widgetId = note.chopped(kSuffix.size());
        if (!isNoteFile(note) || m_known.contains(widgetId))
            continue;
        QByteArray bytes;
        QString problem;
        if (readBytes(path, &bytes, &problem))
            m_known.insert(widgetId, bytes);
    }
}

void NotesLibrary::scanForExternalChanges()
{
    if (m_directory.isEmpty())
        return;
    const QDir dir(m_directory);
    if (!dir.exists())
        return;

    QSet<QString> present;
    const QStringList notes = dir.entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
    for (const QString &fileName : notes) {
        if (!isNoteFile(fileName))
            continue;
        const QString widgetId = fileName.chopped(kSuffix.size());
        present.insert(widgetId);

        QByteArray bytes;
        QString problem;
        if (!readBytes(dir.filePath(fileName), &bytes, &problem))
            continue;

        if (!m_known.contains(widgetId) || m_known.value(widgetId) != bytes) {
            m_known.insert(widgetId, bytes);
            m_unreadable.remove(widgetId);
            clearError(widgetId);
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
        ++m_revision;
        emit changed();
        emit notesChanged(widgetId);
    }

    rebuildWatches();
}
