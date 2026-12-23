#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

class QFileSystemWatcher;

// One Markdown file per widget id, inside the configured notes directory. The
// file is the source of truth: the card renders it, the editor replaces it
// atomically, and removing a card never deletes it (R6, R7, R12).
//
// The directory is watched. read() is cheap and total: a missing file is empty,
// an unreadable file is an error that keeps the previous text on screen.
class NotesLibrary : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString directory READ directory CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    explicit NotesLibrary(const QString &directory, QObject *parent = nullptr);

    QString directory() const { return m_directory; }
    int revision() const { return m_revision; }

    // <directory>/<id>.md, or empty for an id outside [A-Za-z0-9_-]+.
    Q_INVOKABLE QString pathFor(const QString &widgetId) const;
    Q_INVOKABLE bool exists(const QString &widgetId) const;
    // Empty for a missing file. Sets the per-card error and returns empty when an
    // existing file cannot be read. Not const: the failure is recorded and
    // announced, so the card can show it (R7).
    Q_INVOKABLE QString read(const QString &widgetId);
    // Atomic QSaveFile write, UTF-8, exactly the given bytes: a missing trailing
    // newline stays missing. Refuses an id outside the safe alphabet and an
    // existing file that could not be read.
    Q_INVOKABLE bool write(const QString &widgetId, const QString &markdown);
    // Idempotent and never overwriting. With copyFrom, an existing source note is
    // copied byte for byte; a missing source gives a new empty note.
    Q_INVOKABLE bool create(const QString &widgetId, const QString &copyFrom = {});
    Q_INVOKABLE QString lastErrorFor(const QString &widgetId) const;

signals:
    // Bumped on every content change, including this library's own writes, so a
    // card can re-read its preview.
    void changed();
    // Only for an external change (another editor, a file dropped in).
    void notesChanged(const QString &widgetId);
    void error(const QString &widgetId, const QString &message);

private:
    static bool validId(const QString &widgetId);
    static bool isNoteFile(const QString &fileName);

    bool ensureDirectory();
    // Two separate channels, so a read failure and a failed operation cannot
    // erase each other. lastErrorFor() reports whichever is present, the
    // operation error first: a card that could not be created or saved must keep
    // saying so even when a later read of the missing file is "fine".
    void setOperationError(const QString &widgetId, const QString &message);
    void clearOperationError(const QString &widgetId);
    void setReadError(const QString &widgetId, const QString &message);
    void clearReadError(const QString &widgetId);
    bool readBytes(const QString &path, QByteArray *bytes, QString *error) const;

    void rebuildWatches();
    void scanForExternalChanges();
    void noteWritten(const QString &widgetId, const QByteArray &bytes);

    QString m_directory;
    QString m_directoryError;
    QFileSystemWatcher *m_watcher = nullptr;
    // Last content this library knows about, per widget id.
    QHash<QString, QByteArray> m_known;
    QSet<QString> m_unreadable;
    mutable QHash<QString, QString> m_operationErrors;
    mutable QHash<QString, QString> m_readErrors;
    int m_revision = 0;
};
