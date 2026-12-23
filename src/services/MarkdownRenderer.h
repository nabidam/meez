#pragma once

#include <QObject>
#include <QString>

// Markdown to rich text, for the Notes preview. QML holds no parser: the card
// asks for HTML and renders it with Text { textFormat: Text.RichText }.
//
// The documented subset is headings, lists, emphasis, links and code. A document
// that Qt would read as raw HTML is not in that subset and would lose its text
// (tags applied or dropped, a <script> body swallowed), so such a document comes
// back as escaped plain text instead: the preview never silently loses a word
// (R6).
class MarkdownRenderer : public QObject
{
    Q_OBJECT

public:
    explicit MarkdownRenderer(QObject *parent = nullptr);

    Q_INVOKABLE QString toHtml(const QString &markdown) const;

    // Exposed for tests and for the failure path: HTML that shows `text` literally.
    static QString escapedText(const QString &text);

private:
    // True when the document contains HTML tag syntax outside code. Code samples
    // are allowed to contain a tag; they are masked before this check.
    static bool hasRawHtml(const QString &markdown);
};
