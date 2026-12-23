#pragma once

#include <QObject>
#include <QString>

// Markdown to rich text, for the Notes preview. QML holds no parser: the card
// asks for HTML and renders it with Text { textFormat: Text.RichText }. A
// document that cannot be rendered comes back as escaped plain text instead of an
// empty card (R6).
class MarkdownRenderer : public QObject
{
    Q_OBJECT

public:
    explicit MarkdownRenderer(QObject *parent = nullptr);

    Q_INVOKABLE QString toHtml(const QString &markdown) const;

    // Exposed for tests and for the failure path: HTML that shows `text` literally.
    static QString escapedText(const QString &text);
};
