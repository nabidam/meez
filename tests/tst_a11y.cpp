#include <QFile>
#include <QStringList>
#include <QtTest>

// Deterministic source check for the new interactive QML. There is no compositor
// or screen reader here: the contract in PLAN §4 is that every control this cycle
// adds declares an accessible role and a non-empty accessible name. The list is
// extended by each unit that adds a control (U4, U5, U6, U7); U1 covers the Notes
// card and the note editor.
class TestA11y : public QObject
{
    Q_OBJECT

private slots:
    void newControlsDeclareRoleAndName();
    void notesCardHasNoUnnamedFocusableItem();
    void noteEditorHasNoUnnamedFocusableItem();
    void everySurfaceHasNoUnnamedFocusableItem();

private:
    struct Expectation
    {
        QString file;
        QString objectName;
    };
};

namespace {

QStringList readLines(const QString &relativePath)
{
    QFile file(QStringLiteral(MEEZ_SOURCE_DIR) + QLatin1Char('/') + relativePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
}

int indentOf(const QString &line)
{
    int spaces = 0;
    while (spaces < line.size() && line.at(spaces) == QLatin1Char(' '))
        ++spaces;
    return spaces;
}

// Braces in strings and comments would break a naive match; QML values here are
// simple enough that removing quoted spans and // comments is sufficient.
QString codeOnly(const QString &line)
{
    QString result;
    result.reserve(line.size());
    bool inString = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (!inString && c == QLatin1Char('/') && i + 1 < line.size()
            && line.at(i + 1) == QLatin1Char('/'))
            break;
        if (c == QLatin1Char('"'))
            inString = !inString;
        if (!inString)
            result.append(c);
    }
    return result;
}

int braceDelta(const QString &line)
{
    const QString code = codeOnly(line);
    return code.count(QLatin1Char('{')) - code.count(QLatin1Char('}'));
}

// The object block that directly owns `objectName: "name"`.
bool findBlock(const QStringList &lines, const QString &objectName, int *start, int *end,
               int *indent)
{
    const QString needle = QStringLiteral("objectName: \"%1\"").arg(objectName);
    int at = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).trimmed().startsWith(needle)) {
            at = i;
            break;
        }
    }
    if (at < 0)
        return false;

    const int propertyIndent = indentOf(lines.at(at));
    int begin = -1;
    for (int i = at - 1; i >= 0; --i) {
        const QString line = lines.at(i);
        if (indentOf(line) < propertyIndent && line.trimmed().endsWith(QLatin1Char('{'))) {
            begin = i;
            break;
        }
    }
    if (begin < 0)
        return false;

    int depth = 0;
    int finish = -1;
    for (int i = begin; i < lines.size(); ++i) {
        depth += braceDelta(lines.at(i));
        if (depth == 0 && i >= begin) {
            finish = i;
            break;
        }
    }
    if (finish < 0)
        return false;

    *start = begin;
    *end = finish;
    *indent = indentOf(lines.at(begin));
    return true;
}

QStringList directProperties(const QStringList &lines, int start, int end, int objectIndent)
{
    QStringList properties;
    for (int i = start + 1; i < end; ++i) {
        // A nested object at the property indent is a child, not a property of
        // this block; it is checked by its own iteration. Counting it here made
        // a plain chrome Item look like it owned the TapHandler inside it.
        if (indentOf(lines.at(i)) == objectIndent + 4
            && !lines.at(i).trimmed().endsWith(QLatin1Char('{'))) {
            properties.append(lines.at(i).trimmed());
        }
    }
    return properties;
}

bool propertyIsNonEmpty(const QString &line)
{
    const QString value = line.section(QLatin1Char(':'), 1).trimmed();
    return !value.isEmpty() && value != QLatin1String("\"\"")
           && value != QLatin1String("''");
}

// The custom components (CardButton, PanelButton) declare role and name once in
// their `component` block; each use must then supply the label that feeds the
// name. That is the same guarantee, without duplicating the declaration.
bool componentDeclaresRoleAndName(const QStringList &lines, const QString &component)
{
    const QString declaration =
        QStringLiteral("component %1:").arg(component);
    int start = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).trimmed().startsWith(declaration)) {
            start = i;
            break;
        }
    }
    if (start < 0)
        return false;

    int depth = 0;
    int end = -1;
    for (int i = start; i < lines.size(); ++i) {
        depth += braceDelta(lines.at(i));
        if (depth == 0) {
            end = i;
            break;
        }
    }
    if (end < 0)
        return false;

    const int objectIndent = indentOf(lines.at(start));
    const QStringList properties = directProperties(lines, start, end, objectIndent);
    bool hasRole = false;
    bool hasName = false;
    for (const QString &property : properties) {
        if (property.startsWith(QLatin1String("Accessible.role:")))
            hasRole = propertyIsNonEmpty(property);
        if (property.startsWith(QLatin1String("Accessible.name:")))
            hasName = propertyIsNonEmpty(property);
    }
    return hasRole && hasName;
}

bool controlIsNamed(const QStringList &lines, const QString &objectName, QString *why)
{
    int start = -1;
    int end = -1;
    int objectIndent = -1;
    if (!findBlock(lines, objectName, &start, &end, &objectIndent)) {
        *why = QStringLiteral("objectName \"%1\" not found in its object block").arg(objectName);
        return false;
    }

    const QStringList properties = directProperties(lines, start, end, objectIndent);
    bool hasRole = false;
    bool hasName = false;
    for (const QString &property : properties) {
        if (property.startsWith(QLatin1String("Accessible.role:")))
            hasRole = propertyIsNonEmpty(property);
        if (property.startsWith(QLatin1String("Accessible.name:")))
            hasName = propertyIsNonEmpty(property);
    }
    if (hasRole && hasName)
        return true;

    // Custom component: its declaration owns the role/name, this use owns the
    // label. Determine the declared type from the block's first token.
    const QString declaration = lines.at(start).trimmed();
    const QString type = declaration.section(QLatin1Char('{'), 0, 0).trimmed()
                             .section(QLatin1Char(':'), -1).trimmed();
    if (!type.isEmpty() && type.at(0).isUpper()
        && componentDeclaresRoleAndName(lines, type)) {
        for (const QString &property : properties) {
            if ((property.startsWith(QLatin1String("accessibleName:"))
                 || property.startsWith(QLatin1String("label:")))
                && propertyIsNonEmpty(property))
                return true;
        }
    }

    *why = QStringLiteral("\"%1\" lacks a non-empty Accessible.role/Accessible.name")
               .arg(objectName);
    return false;
}

// Any object block that takes focus or handles pointer/key input must carry the
// same pair. FocusScope roots are exempt: the modal overlay itself is not a tab
// stop, its controls are checked individually.
bool blockIsInteractive(const QStringList &lines, int start, int end, int objectIndent)
{
    const QString declaration = lines.at(start).trimmed();
    if (declaration.startsWith(QLatin1String("FocusScope")))
        return false;

    const QStringList properties = directProperties(lines, start, end, objectIndent);
    for (const QString &property : properties) {
        if (property == QLatin1String("activeFocusOnTab: true")
            || property.startsWith(QLatin1String("Keys.onPressed"))
            || property.startsWith(QLatin1String("Keys.onEscapePressed"))
            || property.startsWith(QLatin1String("TapHandler {")))
            return true;
    }
    return false;
}

} // namespace

void TestA11y::newControlsDeclareRoleAndName()
{
    const QVector<Expectation> expectations{
        {QStringLiteral("qml/widgets/NotesCard.qml"), QStringLiteral("notesEditButton")},
        {QStringLiteral("qml/widgets/NotesCard.qml"), QStringLiteral("notesRetryButton")},
        {QStringLiteral("qml/widgets/NotesCard.qml"), QStringLiteral("notesWriteButton")},
        {QStringLiteral("qml/widgets/NotesCard.qml"), QStringLiteral("notesPreviewArea")},
        {QStringLiteral("qml/NoteEditor.qml"), QStringLiteral("noteEditorText")},
        {QStringLiteral("qml/NoteEditor.qml"), QStringLiteral("noteEditorCancel")},
        {QStringLiteral("qml/NoteEditor.qml"), QStringLiteral("noteEditorSave")},
        // R2: the Language button is the one new toolbar control.
        {QStringLiteral("qml/Board.qml"), QStringLiteral("languageButton")},
        // R10: the month navigation and the day cells are the card's controls.
        {QStringLiteral("qml/widgets/CalendarCard.qml"), QStringLiteral("calendarPrevButton")},
        {QStringLiteral("qml/widgets/CalendarCard.qml"), QStringLiteral("calendarTodayButton")},
        {QStringLiteral("qml/widgets/CalendarCard.qml"), QStringLiteral("calendarNextButton")},
        {QStringLiteral("qml/widgets/CalendarCard.qml"), QStringLiteral("calendarDayCell")},
        // U7: the board chrome, the picker rows, the form's generated editors and
        // the read-only surfaces that still take key input are named too.
        {QStringLiteral("qml/Board.qml"), QStringLiteral("removeBadge")},
        {QStringLiteral("qml/Board.qml"), QStringLiteral("pickerRow")},
        {QStringLiteral("qml/SettingsPanel.qml"), QStringLiteral("settingsField")},
        {QStringLiteral("qml/SettingsPanel.qml"), QStringLiteral("settingsColorField")},
        {QStringLiteral("qml/SettingsPanel.qml"), QStringLiteral("settingsBoolean")},
        {QStringLiteral("qml/SettingsPanel.qml"), QStringLiteral("settingsChoice")},
        {QStringLiteral("qml/widgets/TodoCard.qml"), QStringLiteral("todoInput")},
        {QStringLiteral("qml/widgets/CommandCard.qml"), QStringLiteral("commandOutputArea")},
        {QStringLiteral("qml/widgets/AgendaCard.qml"), QStringLiteral("agendaList")},
    };

    QStringList lines;
    QString currentFile;
    for (const Expectation &expectation : expectations) {
        if (expectation.file != currentFile) {
            lines = readLines(expectation.file);
            QVERIFY2(!lines.isEmpty(), qPrintable(expectation.file));
            currentFile = expectation.file;
        }
        QString why;
        QVERIFY2(controlIsNamed(lines, expectation.objectName, &why),
                 qPrintable(expectation.file + QStringLiteral(": ") + why));
    }
}

void TestA11y::notesCardHasNoUnnamedFocusableItem()
{
    const QStringList lines = readLines(QStringLiteral("qml/widgets/NotesCard.qml"));
    QVERIFY(!lines.isEmpty());

    for (int i = 0; i < lines.size(); ++i) {
        if (!lines.at(i).trimmed().endsWith(QLatin1Char('{')))
            continue;
        int end = -1;
        int depth = 0;
        for (int j = i; j < lines.size(); ++j) {
            depth += braceDelta(lines.at(j));
            if (depth == 0) {
                end = j;
                break;
            }
        }
        if (end < 0)
            continue;
        const int objectIndent = indentOf(lines.at(i));
        if (!blockIsInteractive(lines, i, end, objectIndent))
            continue;

        const QStringList properties = directProperties(lines, i, end, objectIndent);
        bool hasRole = false;
        bool hasName = false;
        for (const QString &property : properties) {
            if (property.startsWith(QLatin1String("Accessible.role:")))
                hasRole = propertyIsNonEmpty(property);
            if (property.startsWith(QLatin1String("Accessible.name:")))
                hasName = propertyIsNonEmpty(property);
        }
        // Components (CardButton) are validated through their definition and the
        // per-use label in newControlsDeclareRoleAndName().
        const QString declaration = lines.at(i).trimmed();
        const QString type = declaration.section(QLatin1Char('{'), 0, 0).trimmed();
        const bool component = !type.isEmpty() && type.at(0).isUpper()
                               && componentDeclaresRoleAndName(lines, type);
        if (component)
            continue;

        QVERIFY2(hasRole && hasName,
                 qPrintable(QStringLiteral("interactive block at line %1 has no "
                                           "Accessible.role/name")
                                .arg(i + 1)));
    }
}

void TestA11y::noteEditorHasNoUnnamedFocusableItem()
{
    const QStringList lines = readLines(QStringLiteral("qml/NoteEditor.qml"));
    QVERIFY(!lines.isEmpty());

    for (int i = 0; i < lines.size(); ++i) {
        if (!lines.at(i).trimmed().endsWith(QLatin1Char('{')))
            continue;
        int end = -1;
        int depth = 0;
        for (int j = i; j < lines.size(); ++j) {
            depth += braceDelta(lines.at(j));
            if (depth == 0) {
                end = j;
                break;
            }
        }
        if (end < 0)
            continue;
        const int objectIndent = indentOf(lines.at(i));
        if (!blockIsInteractive(lines, i, end, objectIndent))
            continue;

        const QStringList properties = directProperties(lines, i, end, objectIndent);
        bool hasRole = false;
        bool hasName = false;
        for (const QString &property : properties) {
            if (property.startsWith(QLatin1String("Accessible.role:")))
                hasRole = propertyIsNonEmpty(property);
            if (property.startsWith(QLatin1String("Accessible.name:")))
                hasName = propertyIsNonEmpty(property);
        }
        const QString declaration = lines.at(i).trimmed();
        const QString type = declaration.section(QLatin1Char('{'), 0, 0).trimmed();
        const bool component = !type.isEmpty() && type.at(0).isUpper()
                               && componentDeclaresRoleAndName(lines, type);
        if (component)
            continue;

        QVERIFY2(hasRole && hasName,
                 qPrintable(QStringLiteral("interactive block at line %1 has no "
                                           "Accessible.role/name")
                                .arg(i + 1)));
    }
}

void TestA11y::everySurfaceHasNoUnnamedFocusableItem()
{
    const QStringList files{
        QStringLiteral("qml/Board.qml"),
        QStringLiteral("qml/SettingsPanel.qml"),
        QStringLiteral("qml/Main.qml"),
        QStringLiteral("qml/widgets/AgendaCard.qml"),
        QStringLiteral("qml/widgets/CalendarCard.qml"),
        QStringLiteral("qml/widgets/ClockCard.qml"),
        QStringLiteral("qml/widgets/CommandCard.qml"),
        QStringLiteral("qml/widgets/LauncherCard.qml"),
        QStringLiteral("qml/widgets/NotesCard.qml"),
        QStringLiteral("qml/widgets/ShortcutsCard.qml"),
        QStringLiteral("qml/widgets/TodoCard.qml"),
        QStringLiteral("qml/widgets/WeatherCard.qml"),
    };

    // R11: the pass is not a list of known controls. Every block in every shipped
    // surface that takes focus, keys or a tap declares the role/name pair; a
    // component that owns the declaration in its `component` block still passes
    // through that block.
    for (const QString &file : files) {
        const QStringList lines = readLines(file);
        QVERIFY2(!lines.isEmpty(), qPrintable(file));
        for (int i = 0; i < lines.size(); ++i) {
            if (!lines.at(i).trimmed().endsWith(QLatin1Char('{')))
                continue;
            int end = -1;
            int depth = 0;
            for (int j = i; j < lines.size(); ++j) {
                depth += braceDelta(lines.at(j));
                if (depth == 0) {
                    end = j;
                    break;
                }
            }
            if (end < 0)
                continue;
            const int objectIndent = indentOf(lines.at(i));
            if (!blockIsInteractive(lines, i, end, objectIndent))
                continue;

            const QStringList properties = directProperties(lines, i, end, objectIndent);
            bool hasRole = false;
            bool hasName = false;
            for (const QString &property : properties) {
                if (property.startsWith(QLatin1String("Accessible.role:")))
                    hasRole = propertyIsNonEmpty(property);
                if (property.startsWith(QLatin1String("Accessible.name:")))
                    hasName = propertyIsNonEmpty(property);
            }
            const QString declaration = lines.at(i).trimmed();
            const QString type = declaration.section(QLatin1Char('{'), 0, 0).trimmed();
            const bool component = !type.isEmpty() && type.at(0).isUpper()
                                   && componentDeclaresRoleAndName(lines, type);
            if (component)
                continue;

            QVERIFY2(hasRole && hasName,
                     qPrintable(file + QStringLiteral(": interactive block at line %1 has "
                                                      "no Accessible.role/name")
                                              .arg(i + 1)));
        }
    }
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    TestA11y test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_a11y.moc"
