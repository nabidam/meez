#include "services/MarkdownRenderer.h"

#include <QRegularExpression>
#include <QStringList>
#include <QTextDocument>

#include <exception>

namespace {

// Code is literal. A fenced block or an inline span may hold anything, including
// something that looks like a tag, and must keep rendering as code.
QString withoutCode(const QString &markdown)
{
    QString masked;
    bool fenced = false;
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QStringLiteral("```"))
            || trimmed.startsWith(QStringLiteral("~~~"))) {
            fenced = !fenced;
            masked += QLatin1Char('\n');
            continue;
        }
        if (fenced) {
            masked += QLatin1Char('\n');
            continue;
        }
        masked += line;
        masked += QLatin1Char('\n');
    }

    static const QRegularExpression codeSpan(QStringLiteral("`[^`\\n]*`"));
    masked.remove(codeSpan);
    return masked;
}

// Qt's HTML exporter stamps a link colour into the anchor markup
// (<span style="color:#......">). That value is the exporter's, not the
// board's: on a card it lands near 1.3:1, and the QML Text's linkColor never
// gets to override it. Only the colour declaration is dropped; href and the
// anchor survive, so links stay clickable and render in the theme accent
// (R6; DESIGN contrast table).
QString withoutLinkColours(const QString &html)
{
    static const QRegularExpression link(
        QStringLiteral("<a\\s[^>]*>.*?</a>"),
        QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression style(QStringLiteral("style=\"([^\"]*)\""));
    static const QRegularExpression colour(
        QStringLiteral("\\s*color:\\s*#[0-9A-Fa-f]{3,8};?"));

    // Only style attributes are rewritten; the anchor's text is never edited, so
    // a note that literally contains "color:#..." keeps its words.
    const auto withoutColour = [](const QString &markup) {
        QString stripped;
        int position = 0;
        QRegularExpressionMatchIterator styles = style.globalMatch(markup);
        while (styles.hasNext()) {
            const QRegularExpressionMatch match = styles.next();
            stripped += markup.mid(position, match.capturedStart() - position);
            QString declarations = match.captured(1);
            declarations.remove(colour);
            declarations = declarations.trimmed();
            if (!declarations.isEmpty())
                stripped += QStringLiteral(" style=\"%1\"").arg(declarations);
            position = match.capturedEnd();
        }
        stripped += markup.mid(position);
        return stripped;
    };

    QString result;
    result.reserve(html.size());
    int position = 0;
    QRegularExpressionMatchIterator matches = link.globalMatch(html);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        result += html.mid(position, match.capturedStart() - position);
        result += withoutColour(match.captured(0));
        position = match.capturedEnd();
    }
    result += html.mid(position);
    return result;
}

} // namespace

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

bool MarkdownRenderer::hasRawHtml(const QString &markdown)
{
    // "<3" and "x < y" are text; "<text>", "</b>" and "<!-- -->" are tags. Qt's
    // Markdown importer strips or applies the second kind, and drops whatever
    // follows a stray tag, which is exactly the loss this guard prevents.
    //
    // A GFM autolink ( <https://example.com>, <mailto:a@b.c>, <user@example.com> )
    // is link syntax that lands in the documented subset, not a tag: it is
    // removed from the candidate text before the tag check.
    static const QRegularExpression autolink(
        QStringLiteral("<(?:[A-Za-z][A-Za-z0-9+.\\-]*:[^<>\\s]*|[^<>\\s@]+@[^<>\\s@]+)>"));
    static const QRegularExpression tag(QStringLiteral("<[A-Za-z/!?][^>]*>"));
    QString text = withoutCode(markdown);
    text.remove(autolink);
    return tag.match(text).hasMatch();
}

QString MarkdownRenderer::toHtml(const QString &markdown) const
{
    if (markdown.isEmpty())
        return {};

    if (hasRawHtml(markdown))
        return escapedText(markdown);

    try {
        QTextDocument document;
        // GitHub dialect: tables may render as plain text, but headings, lists,
        // emphasis, links and code are what the Notes card promises (DESIGN).
        document.setMarkdown(markdown, QTextDocument::MarkdownDialectGitHub);
        const QString html = document.toHtml();
        if (html.trimmed().isEmpty())
            return escapedText(markdown);
        return withoutLinkColours(html);
    } catch (const std::exception &) {
        // A document that cannot be rendered shows its text literally: a broken
        // preview is never a blank card (R6).
        return escapedText(markdown);
    }
}
