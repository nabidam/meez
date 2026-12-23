#include "services/MarkdownRenderer.h"

#include <QTextDocument>

MarkdownRenderer::MarkdownRenderer(QObject *parent)
    : QObject(parent)
{
}

QString MarkdownRenderer::escapedText(const QString &text)
{
    QString escaped = text.toHtmlEscaped();
    // Preserve the author's line breaks: this path is a fallback, not Markdown.
    escaped.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    return QStringLiteral("<p>%1</p>").arg(escaped);
}

QString MarkdownRenderer::toHtml(const QString &markdown) const
{
    if (markdown.isEmpty())
        return {};

    QTextDocument document;
    // GitHub dialect: tables may render as plain text, but headings, lists,
    // emphasis, links and code are what the Notes card promises (DESIGN).
    document.setMarkdown(markdown, QTextDocument::MarkdownDialectGitHub);
    const QString html = document.toHtml();
    if (html.trimmed().isEmpty())
        return escapedText(markdown);
    return html;
}
