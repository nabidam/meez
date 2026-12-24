#include "core/Config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

constexpr int kConfigVersion = 3;

QString normalizedLocale(const QString &code)
{
    return code == QLatin1String("fa") ? QStringLiteral("fa") : QStringLiteral("en");
}

} // namespace

Config::Config(QObject *parent)
    : QObject(parent)
    , m_root(defaults())
{
}

QString Config::configDirectory()
{
    // applicationName is "meez" and no organization name is set, so this is
    // ~/.config/meez on Linux.
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}

QString Config::dataDirectory()
{
    // ~/.local/share/meez on Linux; the temporary XDG roots in tests redirect it.
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString Config::windowMode() const
{
    const QString mode = m_root.value(QStringLiteral("window"))
                             .toObject()
                             .value(QStringLiteral("mode"))
                             .toString();
    // Unknown values fall back to the default rather than guessing at a mode the
    // snippet cannot express.
    return mode == QLatin1String("fullscreen") ? QStringLiteral("fullscreen")
                                               : QStringLiteral("maximized");
}

QString Config::configPath() const
{
    return configDirectory() + QStringLiteral("/config.json");
}

QString Config::todoPath() const
{
    return dataDirectory() + QStringLiteral("/todo.md");
}

QString Config::resolvePath(const QString &configured)
{
    QString path = configured.trimmed();
    if (path.isEmpty())
        return {};

    if (path == QLatin1String("~"))
        path = QDir::homePath();
    else if (path.startsWith(QLatin1String("~/")))
        path = QDir::homePath() + path.mid(1);

    // Relative and traversal paths are refused: a note may never escape its
    // configured directory (CONVENTIONS, errors). Check ".." before cleanPath,
    // which would fold it away.
    if (!QDir::isAbsolutePath(path))
        return {};
    if (path.split(QLatin1Char('/')).contains(QLatin1String("..")))
        return {};

    return QDir::cleanPath(path);
}

QString Config::notesDirectory() const
{
    const QJsonObject notes = m_root.value(QStringLiteral("notes")).toObject();
    const QString configured = notes.value(QStringLiteral("directory")).toString();
    if (configured.trimmed().isEmpty())
        return dataDirectory() + QStringLiteral("/notes");

    // A refused path yields an empty directory: NotesLibrary then reports the
    // error instead of silently writing next to the config file.
    return resolvePath(configured);
}

QStringList Config::calendarPaths() const
{
    const QJsonObject calendar = m_root.value(QStringLiteral("calendar")).toObject();
    const QJsonArray configured = calendar.value(QStringLiteral("paths")).toArray();
    if (configured.isEmpty())
        return {dataDirectory() + QStringLiteral("/calendar")};

    QStringList paths;
    for (const QJsonValue &value : configured) {
        if (!value.isString())
            continue;
        // Refused entries stay in the list so the service can name them in its
        // error text; only absolute paths are ever read.
        const QString resolved = resolvePath(value.toString());
        paths.append(resolved.isEmpty() ? value.toString() : resolved);
    }
    return paths;
}

QJsonObject Config::defaults()
{
    QJsonArray layout{
        QJsonObject{{QStringLiteral("id"), QStringLiteral("clock")},
                    {QStringLiteral("type"), QStringLiteral("clock")},
                    {QStringLiteral("col"), 0},
                    {QStringLiteral("row"), 0},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 2},
                    {QStringLiteral("settings"), QJsonObject{}}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("todo")},
                    {QStringLiteral("type"), QStringLiteral("todo")},
                    {QStringLiteral("col"), 0},
                    {QStringLiteral("row"), 2},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 6},
                    {QStringLiteral("settings"), QJsonObject{}}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("shortcuts")},
                    {QStringLiteral("type"), QStringLiteral("shortcuts")},
                    {QStringLiteral("col"), 6},
                    {QStringLiteral("row"), 0},
                    {QStringLiteral("colSpan"), 6},
                    {QStringLiteral("rowSpan"), 8},
                    {QStringLiteral("settings"), QJsonObject{}}},
    };

    return QJsonObject{
        // 3: M3 adds locale, notes and calendar; 2 keyed layouts by column count;
        // 1 had a single "layout" array.
        {QStringLiteral("version"), kConfigVersion},
        {QStringLiteral("locale"), QStringLiteral("en")},
        {QStringLiteral("window"), QJsonObject{{QStringLiteral("mode"), QStringLiteral("maximized")}}},
        {QStringLiteral("layouts"),
         QJsonObject{{QStringLiteral("12x8"), layout}}},
        {QStringLiteral("notes"), QJsonObject{{QStringLiteral("directory"),
                                               dataDirectory() + QStringLiteral("/notes")}}},
        {QStringLiteral("calendar"), QJsonObject{{QStringLiteral("paths"),
                                                  QJsonArray{dataDirectory()
                                                             + QStringLiteral("/calendar")}}}},
    };
}

bool Config::load()
{
    const QString path = configPath();
    if (!QFileInfo::exists(path)) {
        // First run: seed the defaults and persist them. This is the only path
        // that may create the file; save() still refuses while isLoaded() is
        // false, so an unreadable file is never replaced by this branch.
        m_root = defaults();
        m_loaded = true;
        return save();
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        // The file is there but cannot be read. That is not a first run: keep the
        // defaults in memory, refuse to save, and leave the user's file untouched
        // (R1, CONVENTIONS errors).
        m_root = defaults();
        m_loaded = false;
        return false;
    }

    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        // Do not overwrite a broken file silently: keep defaults in memory and let
        // the user fix or remove the file. save() refuses while isLoaded() is false.
        m_root = defaults();
        m_loaded = false;
        return false;
    }

    // Keep the parsed root: unknown keys, window and settings survive every save.
    m_root = doc.object();
    m_loaded = true;

    // M1 wrote one "layout". M2 keys layouts by column count. Migrate in memory;
    // the next save writes the new shape and drops the old key.
    if (!m_root.value(QStringLiteral("layouts")).isObject()) {
        const QJsonArray legacy = m_root.value(QStringLiteral("layout")).toArray();
        if (legacy.isEmpty()) {
            // Default only the missing key; the rest of the file stays as parsed.
            m_root.insert(QStringLiteral("layouts"), defaults().value(QStringLiteral("layouts")));
            return false;
        }
        m_root.insert(QStringLiteral("layouts"),
                      QJsonObject{{QStringLiteral("12x8"), legacy}});
    }
    m_root.remove(QStringLiteral("layout"));

    if (m_root.value(QStringLiteral("layouts")).toObject().isEmpty()) {
        // Same rule for an empty layouts object: default the key, not the root.
        m_root.insert(QStringLiteral("layouts"), defaults().value(QStringLiteral("layouts")));
        return false;
    }
    return true;
}

bool Config::loadReadOnly()
{
    // Never seeds, never saves, and never changes m_loaded for a file it could not
    // read: doctor reports the truth and leaves the bytes alone (R8).
    m_root = defaults();
    m_loaded = false;

    QFile file(configPath());
    if (!file.open(QIODevice::ReadOnly))
        return false;

    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return false;

    m_root = doc.object();
    m_loaded = true;

    // The same in-memory migration load() performs, minus the write. A parsed file
    // without layouts is still readable; only the key is defaulted here.
    if (!m_root.value(QStringLiteral("layouts")).isObject()) {
        const QJsonArray legacy = m_root.value(QStringLiteral("layout")).toArray();
        if (legacy.isEmpty())
            m_root.insert(QStringLiteral("layouts"), defaults().value(QStringLiteral("layouts")));
        else
            m_root.insert(QStringLiteral("layouts"),
                          QJsonObject{{QStringLiteral("12x8"), legacy}});
    }
    m_root.remove(QStringLiteral("layout"));
    if (m_root.value(QStringLiteral("layouts")).toObject().isEmpty())
        m_root.insert(QStringLiteral("layouts"), defaults().value(QStringLiteral("layouts")));

    return true;
}

bool Config::save()
{
    if (!m_loaded)
        return false;

    const QString dir = configDirectory();
    if (!QDir().mkpath(dir))
        return false;

    m_root.insert(QStringLiteral("version"), kConfigVersion);

    QSaveFile file(configPath());
    if (!file.open(QIODevice::WriteOnly))
        return false;

    file.write(QJsonDocument(m_root).toJson(QJsonDocument::Indented));
    return file.commit();
}

QString Config::locale() const
{
    return normalizedLocale(m_root.value(QStringLiteral("locale")).toString());
}

bool Config::setLocale(const QString &code)
{
    if (code != QLatin1String("en") && code != QLatin1String("fa"))
        return false;

    const bool changed = normalizedLocale(m_root.value(QStringLiteral("locale")).toString())
                         != code;
    const QJsonValue previous = m_root.value(QStringLiteral("locale"));
    m_root.insert(QStringLiteral("locale"), code);
    if (!save()) {
        // The file is the source of truth: a failed write does not change the
        // running setting either.
        if (previous.isString())
            m_root.insert(QStringLiteral("locale"), previous);
        else
            m_root.remove(QStringLiteral("locale"));
        return false;
    }
    if (changed)
        emit localeChanged();
    return true;
}

QJsonObject Config::layouts() const
{
    return m_root.value(QStringLiteral("layouts")).toObject();
}

void Config::setLayouts(const QJsonObject &layouts)
{
    if (layouts.isEmpty())
        return;
    m_root.insert(QStringLiteral("layouts"), layouts);
}

QJsonArray Config::layout() const
{
    return layouts().value(QStringLiteral("12x8")).toArray();
}
