#pragma once

#include "theme.hpp"

#include <QString>
#include <QSyntaxHighlighter>

class QTextDocument;

namespace lyte {

class MarkdownHighlighter : public QSyntaxHighlighter {
public:
    explicit MarkdownHighlighter(QTextDocument *parent, const ThemeColors &t);

    void setEnabled(bool on);
    void setTheme(const ThemeColors &t);

protected:
    void highlightBlock(const QString &text) override;

private:
    ThemeColors theme;
    bool enabled = true;
};

QString renderMarkdownToHtml(const QString &markdown,
                             const ThemeColors &t,
                             int baseFontPt,
                             const QString &uiFontFamily = {},
                             const QString &monoFontFamily = {});

} // namespace lyte
