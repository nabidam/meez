#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVector>

struct WidgetInstance
{
    QString id;
    QString type;
    int col = 0;
    int row = 0;
    int colSpan = 1;
    int rowSpan = 1;
    QJsonObject settings;
};

// The board's layout model. Cells are integers in a fixed 12x8 logical grid; a
// narrower board uses a 6x8 layout, stored under its own key. All mutations are
// rejected, never reflowed, when they collide (docs/06-architecture.md 6.2).
class BoardModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int columns READ columns NOTIFY columnsChanged)
    Q_PROPERTY(int rows READ rows CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TypeRole,
        ColRole,
        RowRole,
        ColSpanRole,
        RowSpanRole,
        SettingsRole,
    };

    explicit BoardModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int columns() const { return m_columns; }
    int rows() const { return m_rows; }
    int count() const { return m_widgets.size(); }

    void setLayout(const QJsonArray &layout);
    QJsonArray layout() const;

    // All layouts keyed "<columns>x<rows>". The file stores this object, so a
    // hand edit can express both breakpoints.
    void setLayouts(const QJsonObject &layouts);
    QJsonObject layouts() const;

    // Persist the current arrangement under its key and load the target one,
    // deriving a minimal layout when the user has never arranged it.
    Q_INVOKABLE void switchColumns(int columns);

    Q_INVOKABLE bool moveWidget(int index, int col, int row);
    Q_INVOKABLE bool resizeWidget(int index, int colSpan, int rowSpan);
    Q_INVOKABLE bool removeWidget(int index);

    // Copy a card, settings included, into the first free cell of the same size.
    // Returns the new index, or -1 when no room is left.
    Q_INVOKABLE int duplicateWidget(int index);

    // First free cell for a new card. Returns the new index, or -1 when full or
    // the type is unknown.
    Q_INVOKABLE int addWidget(const QString &type);

    // Picker data: [{type, name, colSpan, rowSpan}].
    Q_INVOKABLE QVariantList catalog() const;

    // Keyboard editing: one widget as {id,type,col,row,colSpan,rowSpan,settings}.
    Q_INVOKABLE QVariantMap widgetAt(int index) const;
    Q_INVOKABLE bool stepWidget(int index, int dCol, int dRow, bool resize);

    // Settings forms. `settingsFields` is the generated form's field list,
    // `settingsValues` resolves defaults without writing them, and
    // `settingsErrors` validates a submitted object per key. Save replaces the
    // whole settings object: unknown keys already stored survive, the card's id,
    // type and rect are untouched, and the row change reaches the same 300 ms
    // debounce as a drag (docs/13-plugin-platform.md section 7).
    Q_INVOKABLE QVariantList settingsFields(int index) const;
    Q_INVOKABLE QVariantMap settingsValues(int index) const;
    Q_INVOKABLE QVariantMap settingsErrors(int index, const QVariantMap &values) const;
    Q_INVOKABLE bool setWidgetSettings(int index, const QVariantMap &settings);

    // Exposed for QML previews and tests: would this rectangle fit?
    Q_INVOKABLE bool fits(int index, int col, int row, int colSpan, int rowSpan) const;

signals:
    // Emitted after a successful add or duplicate, once the model holds the new
    // card. `sourceId` is empty for addWidget() and the original card's id for
    // duplicateWidget(). Sidecar files (a note, an event cache) hang off this
    // signal, not off config writes. Board.qml is the single consumer.
    void widgetCreated(const QString &type, const QString &id, const QString &sourceId);

    // Emitted after a successful removal, before the row is destroyed. Board.qml
    // is the single consumer: a Weather card's own cache entry goes with it and
    // nothing else (R12).
    void widgetRemoved(const QString &type, const QString &id);

    void columnsChanged();
    void countChanged();
    void layoutEdited();

private:
    static QString key(int columns, int rows);
    QJsonArray derive(int columns) const;
    bool collides(int index, int col, int row, int colSpan, int rowSpan) const;
    bool firstFreeCell(int colSpan, int rowSpan, int *colOut, int *rowOut) const;
    void resetWidgets(QVector<WidgetInstance> widgets);

    QVector<WidgetInstance> m_widgets;
    QJsonObject m_layouts;
    int m_columns = 12;
    int m_rows = 8;
};
