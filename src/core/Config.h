#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

// Owns ~/.config/meez/config.json. The file is the source of truth; the UI never
// holds state the file cannot express (docs/06-architecture.md section 6.2).
// Version 3 adds the interface locale and the notes/calendar paths; missing keys
// resolve to defaults in memory, so an older file never has to be rewritten to be
// read.
class Config : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QString todoPath READ todoPath CONSTANT)
    Q_PROPERTY(QString locale READ locale NOTIFY localeChanged)

public:
    explicit Config(QObject *parent = nullptr);

    // Reads the file. A missing file is seeded with the defaults and saved, so it
    // returns the save result. An existing file that cannot be read or parsed
    // leaves isLoaded() false, keeps defaults in memory and returns false without
    // touching the bytes on disk. A file without `layouts` keeps its parsed root,
    // defaults only that key in memory and returns false, which is the M1/M2
    // contract tests rely on.
    bool load();
    // Parses the same file without seeding or saving anything. Returns false when
    // the file is missing or unparseable; a parsed file without `layouts` is true
    // (the key is defaulted in memory). Doctor uses this so a missing config is
    // reported instead of created (R8).
    bool loadReadOnly();
    // Writes version 3 and the in-memory root. Refuses while isLoaded() is false,
    // so a config that could not be read or parsed is never overwritten.
    bool save();

    // Layouts keyed "<columns>x<rows>" ("12x8", "6x8"). `layout()` is the
    // 12-column one, kept for callers that only care about the wide board.
    QJsonObject layouts() const;
    void setLayouts(const QJsonObject &layouts);
    QJsonArray layout() const;

    // "maximized" (bar visible, default) or "fullscreen" (covers the bar).
    // ADR-012.
    QString windowMode() const;

    QString configPath() const;
    QString todoPath() const;

    // Active interface locale: "en" or "fa". An unknown or missing value resolves
    // to "en"; the stored key is left untouched until the next save.
    QString locale() const;

    // Resolved, absolute notes directory. Empty when the configured path was
    // refused (relative or escaping the notes tree), which makes NotesLibrary fail
    // closed instead of writing somewhere unexpected.
    QString notesDirectory() const;

    // Configured calendar files or directories, with "~" expanded. A refused
    // relative entry is passed through unchanged so CalendarService can report it
    // through lastError; consumers must skip non-absolute entries.
    QStringList calendarPaths() const;

    // False after an existing file could not be read or parsed.
    bool isLoaded() const { return m_loaded; }

    // Writes "locale" and saves. An unknown code is refused rather than guessed.
    Q_INVOKABLE bool setLocale(const QString &code);

signals:
    void localeChanged();

private:
    static QJsonObject defaults();
    static QString configDirectory();
    static QString dataDirectory();
    // Expands "~" and returns an absolute, cleaned path, or empty when the path is
    // relative, empty, or contains a ".." traversal component.
    static QString resolvePath(const QString &configured);

    QJsonObject m_root;
    // Fail closed: a Config that has not read the file must never save over it.
    // load() sets this true on a parsed file or after seeding the defaults;
    // loadReadOnly() sets it only for a parsed file and never writes.
    bool m_loaded = false;
};
