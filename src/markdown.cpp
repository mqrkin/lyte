#include "markdown.hpp"

#include <md4c-html.h>

#include <QByteArray>
#include <QColor>
#include <QFont>
#include <QRegularExpression>
#include <QTextCharFormat>

#include <string>

namespace lyte {

namespace {

QString cssFontList(const QString &family, const QString &genericFallback) {
    if (family.isEmpty()) {
        return genericFallback;
    }
    QString escaped = family;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return QStringLiteral("'%1', %2").arg(escaped, genericFallback);
}

} // namespace

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *parent, const ThemeColors &t)
    : QSyntaxHighlighter(parent), theme(t) {}

void MarkdownHighlighter::setEnabled(bool on) {
    if (enabled == on) return;
    enabled = on;
    rehighlight();
}

void MarkdownHighlighter::setTheme(const ThemeColors &t) {
    theme = t;
    rehighlight();
}

void MarkdownHighlighter::highlightBlock(const QString &text) {
    if (!enabled) return;

    const int prevState = previousBlockState();
    const bool inFence = (prevState == 1);
    static const QRegularExpression fenceRe(QStringLiteral("^\\s*```"));
    if (fenceRe.match(text).hasMatch()) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.mdMetaFg));
        f.setBackground(QColor(theme.codeBg));
        setFormat(0, text.length(), f);
        setCurrentBlockState(inFence ? 0 : 1);
        return;
    }
    if (inFence) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.codeFg));
        f.setBackground(QColor(theme.codeBg));
        setFormat(0, text.length(), f);
        setCurrentBlockState(1);
        return;
    }
    setCurrentBlockState(0);

    static const QRegularExpression headingRe(QStringLiteral("^#{1,6}\\s+.*$"));
    if (headingRe.match(text).hasMatch()) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.headingFg));
        f.setFontWeight(QFont::DemiBold);
        setFormat(0, text.length(), f);
        return;
    }

    static const QRegularExpression quoteRe(QStringLiteral("^\\s*>.*$"));
    if (quoteRe.match(text).hasMatch()) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.muted));
        f.setFontItalic(true);
        setFormat(0, text.length(), f);
        return;
    }

    static const QRegularExpression hrRe(QStringLiteral("^\\s*([-*_]\\s*){3,}$"));
    if (hrRe.match(text).hasMatch()) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.mdMetaFg));
        setFormat(0, text.length(), f);
        return;
    }

    static const QRegularExpression listRe(QStringLiteral("^\\s*([-*+]|\\d+\\.)\\s+(\\[[ xX]\\]\\s+)?"));
    const auto lm = listRe.match(text);
    if (lm.hasMatch()) {
        QTextCharFormat f;
        f.setForeground(QColor(theme.accent));
        f.setFontWeight(QFont::Medium);
        setFormat(lm.capturedStart(), lm.capturedLength(), f);
    }

    static const QRegularExpression boldRe(QStringLiteral("\\*\\*[^*]+\\*\\*|__[^_]+__"));
    auto it = boldRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QTextCharFormat f;
        f.setFontWeight(QFont::Bold);
        setFormat(m.capturedStart(), m.capturedLength(), f);
    }

    static const QRegularExpression italicRe(QStringLiteral("(?<!\\*)\\*[^*\\n]+\\*(?!\\*)"));
    it = italicRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QTextCharFormat f;
        f.setFontItalic(true);
        setFormat(m.capturedStart(), m.capturedLength(), f);
    }

    static const QRegularExpression linkRe(QStringLiteral("\\[([^\\]]+)\\]\\(([^)]+)\\)"));
    it = linkRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QTextCharFormat f;
        f.setForeground(QColor(theme.linkFg));
        setFormat(m.capturedStart(1), m.capturedLength(1), f);
        QTextCharFormat u;
        u.setForeground(QColor(theme.mdMetaFg));
        setFormat(m.capturedStart(2), m.capturedLength(2), u);
    }

    static const QRegularExpression codeRe(QStringLiteral("`[^`\\n]+`"));
    it = codeRe.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        QTextCharFormat f;
        f.setForeground(QColor(theme.codeFg));
        f.setBackground(QColor(theme.codeBg));
        setFormat(m.capturedStart(), m.capturedLength(), f);
    }
}

QString renderMarkdownToHtml(const QString &markdown,
                             const ThemeColors &t,
                             int baseFontPt,
                             const QString &uiFontFamily,
                             const QString &monoFontFamily) {
    const QByteArray utf8 = markdown.toUtf8();
    std::string body;
    body.reserve(static_cast<size_t>(utf8.size()) * 2 + 256);

    auto callback = [](const MD_CHAR *chunk, MD_SIZE size, void *userdata) {
        auto *out = static_cast<std::string *>(userdata);
        out->append(chunk, size);
    };

    const unsigned flags = MD_DIALECT_GITHUB | MD_FLAG_TASKLISTS | MD_FLAG_TABLES |
                           MD_FLAG_STRIKETHROUGH | MD_FLAG_PERMISSIVEAUTOLINKS;
    md_html(utf8.constData(), static_cast<MD_SIZE>(utf8.size()), callback, &body, flags, 0);

    QString html = QString::fromUtf8(body.data(), static_cast<qsizetype>(body.size()));

    html.replace(QRegularExpression(QStringLiteral("<input[^>]*type=\"checkbox\"[^>]*checked[^>]*>")),
                 QStringLiteral("<span class=\"chk-on\">&#9745;</span> "));
    html.replace(QRegularExpression(QStringLiteral("<input[^>]*type=\"checkbox\"[^>]*>")),
                 QStringLiteral("<span class=\"chk-off\">&#9744;</span> "));
    html.replace(QStringLiteral("<ul class=\"task-list\">"),
                 QStringLiteral("<ul class=\"task-list\" style=\"list-style-type: none; margin-left: -18px;\">"));
    html.replace(QStringLiteral("<li class=\"task-list-item\">"),
                 QStringLiteral("<li style=\"list-style-type: none;\">"));

    static const QRegularExpression preRe(QStringLiteral("<pre>(.*?)</pre>"),
                                          QRegularExpression::DotMatchesEverythingOption);
    html.replace(preRe,
                 QStringLiteral("<table class=\"codeblock\" width=\"100%\" cellspacing=\"0\" cellpadding=\"10\">"
                                "<tr><td><pre>\\1</pre></td></tr></table>"));

    html.replace(QStringLiteral("<table>"),
                 QStringLiteral("<table class=\"mdtable\" cellspacing=\"0\" cellpadding=\"7\">"));

    static const QRegularExpression bqRe(QStringLiteral("<blockquote>(.*?)</blockquote>"),
                                         QRegularExpression::DotMatchesEverythingOption);
    html.replace(bqRe,
                 QStringLiteral("<table class=\"quote\" width=\"100%\" cellspacing=\"0\" cellpadding=\"0\">"
                                "<tr><td width=\"3\" class=\"qbar\"></td>"
                                "<td class=\"qbody\">\\1</td></tr></table>"));

    static const QRegularExpression hrTagRe(QStringLiteral("<hr\\s*/?>"));
    html.replace(hrTagRe,
                 QStringLiteral("<table class=\"hrbar\" width=\"100%\" cellspacing=\"0\" cellpadding=\"0\">"
                                "<tr><td height=\"1\" bgcolor=\"%1\"></td></tr></table>")
                     .arg(t.border));

    const int h1 = baseFontPt + 9;
    const int h2 = baseFontPt + 5;
    const int h3 = baseFontPt + 2;
    const int codePt = qMax(9, baseFontPt - 1);

    const QString resolvedUi = uiFontFamily.isEmpty() ? resolveUiFontFamily() : uiFontFamily;
    const QString resolvedMono = monoFontFamily.isEmpty() ? resolveMonoFontFamily() : monoFontFamily;
    const QString uiCssFont = cssFontList(resolvedUi, QStringLiteral("sans-serif"));
    const QString monoCssFont = cssFontList(resolvedMono, QStringLiteral("monospace"));

    const QString css = QStringLiteral(
        "body { background-color: %1; color: %2; font-family: %16; "
        "font-weight: normal; font-size: %3pt; line-height: 1.55; margin: 0; }\n"
        "h1 { font-size: %4pt; font-weight: bold; color: %2; margin-top: 14px; margin-bottom: 10px; }\n"
        "h2 { font-size: %5pt; font-weight: bold; color: %2; margin-top: 18px; margin-bottom: 8px; }\n"
        "h3 { font-size: %6pt; font-weight: bold; color: %2; margin-top: 14px; margin-bottom: 6px; }\n"
        "h4, h5, h6 { font-size: %3pt; font-weight: bold; color: %7; margin-top: 12px; margin-bottom: 4px; }\n"
        "strong, b { font-weight: bold; }\n"
        "p { margin-top: 4px; margin-bottom: 10px; font-weight: normal; }\n"
        "a { color: %8; text-decoration: underline; }\n"
        "ul, ol { margin-top: 4px; margin-bottom: 10px; }\n"
        "li { margin-bottom: 5px; font-weight: normal; }\n"
        "table.hrbar { margin-top: 14px; margin-bottom: 14px; }\n"
        "code { font-family: %17; font-weight: normal; font-size: %10pt; background-color: %11; color: %12; }\n"
        "pre { font-family: %17; font-weight: normal; font-size: %10pt; color: %12; margin: 0; white-space: pre-wrap; }\n"
        "pre code { background-color: transparent; }\n"
        "table.codeblock { background-color: %11; border: 1px solid %9; margin-top: 8px; margin-bottom: 12px; }\n"
        "table.mdtable { border-collapse: collapse; margin-top: 10px; margin-bottom: 14px; }\n"
        "table.mdtable th { background-color: %13; color: %2; font-weight: bold; border: 1px solid %9; text-align: left; }\n"
        "table.mdtable td { border: 1px solid %9; }\n"
        "table.quote { margin-top: 8px; margin-bottom: 12px; }\n"
        "td.qbar { background-color: %14; }\n"
        "td.qbody { background-color: %15; color: %7; padding: 8px 12px; }\n"
        ".chk-on { color: %8; font-weight: bold; }\n"
        ".chk-off { color: %7; }\n"
    ).arg(t.bg, t.fg, QString::number(baseFontPt),
          QString::number(h1), QString::number(h2), QString::number(h3),
          t.muted, t.linkFg, t.border, QString::number(codePt),
          t.codeBg, t.codeFg, t.tableHeaderBg, t.quoteBorder, t.quoteBg,
          uiCssFont, monoCssFont);

    return QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><style>%1</style></head>"
                          "<body>%2</body></html>")
        .arg(css, html);
}

} // namespace lyte
