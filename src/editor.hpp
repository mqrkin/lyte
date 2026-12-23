#pragma once

#include "markdown.hpp"
#include "theme.hpp"

#include <QPlainTextEdit>
#include <QPointer>
#include <QString>
#include <QTextBrowser>

class QKeyEvent;
class QPaintEvent;
class QRect;
class QResizeEvent;

namespace lyte {

class PreviewTab;

class EditorTab : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit EditorTab(const ThemeColors &t, int fontPt, QWidget *parent = nullptr);

    QString filePath;
    QString savedText;
    bool externallyModified = false;
    QPointer<PreviewTab> linkedPreview;

    bool hasUnsavedChanges() const;
    QString displayName() const;
    bool isMarkdown() const;

    void syncHighlighter();
    void setTheme(const ThemeColors &t);
    void applyFont(int pt);
    void setShowLineNumbers(bool on);
    bool lineNumbersVisible() const;
    int gutterWidth() const;
    void paintGutter(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void updateGutterWidth(int);
    void updateGutter(const QRect &rect, int dy);
    void highlightCurrentLine();

private:
    class Gutter;

    Gutter *gutter = nullptr;
    MarkdownHighlighter *highlighter = nullptr;
    ThemeColors theme;
    bool showNumbers = true;
};

class PreviewTab : public QTextBrowser {
    Q_OBJECT
public:
    explicit PreviewTab(EditorTab *src, QWidget *parent = nullptr);

    QPointer<EditorTab> sourceEditor;

    void refresh(const ThemeColors &t,
                 int fontPt,
                 const QString &uiFontFamily = {},
                 const QString &monoFontFamily = {});
};

} // namespace lyte
