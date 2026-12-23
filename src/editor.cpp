#include "editor.hpp"

#include <QColor>
#include <QFileInfo>
#include <QKeyEvent>
#include <QPainter>
#include <QPalette>
#include <QScrollBar>
#include <QTextBlock>
#include <QWidget>

namespace lyte {

class EditorTab::Gutter : public QWidget {
public:
    explicit Gutter(EditorTab *ed) : QWidget(ed), editor(ed) {}
    QSize sizeHint() const override { return QSize(editor->gutterWidth(), 0); }

protected:
    void paintEvent(QPaintEvent *e) override { editor->paintGutter(e); }

private:
    EditorTab *editor;
};

EditorTab::EditorTab(const ThemeColors &t, int fontPt, QWidget *parent)
    : QPlainTextEdit(parent), theme(t) {
    gutter = new Gutter(this);
    highlighter = new MarkdownHighlighter(document(), t);
    setFrameShape(QFrame::NoFrame);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    applyFont(fontPt);
    connect(this, &QPlainTextEdit::blockCountChanged, this, &EditorTab::updateGutterWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &EditorTab::updateGutter);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &EditorTab::highlightCurrentLine);
    setTheme(t);
    updateGutterWidth(0);
}

bool EditorTab::hasUnsavedChanges() const {
    return toPlainText() != savedText;
}

QString EditorTab::displayName() const {
    return filePath.isEmpty() ? QStringLiteral("Untitled") : QFileInfo(filePath).fileName();
}

bool EditorTab::isMarkdown() const {
    if (filePath.isEmpty()) return true;
    const QString ext = QFileInfo(filePath).suffix().toLower();
    return ext == QStringLiteral("md") || ext == QStringLiteral("markdown") ||
           ext == QStringLiteral("mdx") || ext == QStringLiteral("mkd");
}

void EditorTab::syncHighlighter() {
    highlighter->setEnabled(isMarkdown());
}

void EditorTab::setTheme(const ThemeColors &t) {
    const bool modeChanged = (theme.dark != t.dark);
    theme = t;
    QPalette pal = palette();
    pal.setColor(QPalette::Base, QColor(t.bg));
    pal.setColor(QPalette::Window, QColor(t.bg));
    pal.setColor(QPalette::Text, QColor(t.fg));
    pal.setColor(QPalette::WindowText, QColor(t.fg));
    setPalette(pal);
    viewport()->setPalette(pal);
    viewport()->setAutoFillBackground(true);
    setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background-color: %1; color: %2; selection-background-color: %3; selection-color: #FFFFFF; border: none; }"
    ).arg(t.bg, t.fg, t.accent));
    if (modeChanged) highlighter->setTheme(t);
    highlightCurrentLine();
    gutter->update();
}

void EditorTab::applyFont(int pt) {
    setFont(makeMonoFont(pt));
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    updateGutterWidth(0);
}

void EditorTab::setShowLineNumbers(bool on) {
    showNumbers = on;
    gutter->setVisible(on);
    updateGutterWidth(0);
}

bool EditorTab::lineNumbersVisible() const {
    return showNumbers;
}

int EditorTab::gutterWidth() const {
    if (!showNumbers) return 0;
    int digits = 2;
    int max = qMax(1, blockCount());
    while (max >= 100) {
        max /= 10;
        ++digits;
    }
    return 18 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void EditorTab::paintGutter(QPaintEvent *event) {
    if (!showNumbers) return;
    QPainter painter(gutter);
    painter.fillRect(event->rect(), QColor(theme.gutterBg));

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    const int curBlock = textCursor().blockNumber();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(QColor(blockNumber == curBlock ? theme.muted : theme.gutterFg));
            painter.drawText(0, top, gutter->width() - 10, fontMetrics().height(),
                             Qt::AlignRight | Qt::AlignVCenter, QString::number(blockNumber + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

void EditorTab::resizeEvent(QResizeEvent *e) {
    QPlainTextEdit::resizeEvent(e);
    const QRect cr = contentsRect();
    const int topMargin = 16;
    gutter->setGeometry(QRect(cr.left(), cr.top() + topMargin, gutterWidth(), qMax(0, cr.height() - topMargin * 2)));
}

void EditorTab::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Tab && e->modifiers() == Qt::NoModifier) {
        insertPlainText(QStringLiteral("  "));
        return;
    }
    QPlainTextEdit::keyPressEvent(e);
}

void EditorTab::updateGutterWidth(int) {
    setViewportMargins(gutterWidth() + 14, 16, 20, 16);
}

void EditorTab::updateGutter(const QRect &rect, int dy) {
    if (dy) gutter->scroll(0, dy);
    else gutter->update(0, rect.y(), gutter->width(), rect.height());
    if (rect.contains(viewport()->rect())) updateGutterWidth(0);
}

void EditorTab::highlightCurrentLine() {
    QList<QTextEdit::ExtraSelection> extra;
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(QColor(theme.lineHighlight));
        sel.format.setProperty(QTextFormat::FullWidthSelection, true);
        sel.cursor = textCursor();
        sel.cursor.clearSelection();
        extra.append(sel);
    }
    setExtraSelections(extra);
    gutter->update();
}

PreviewTab::PreviewTab(EditorTab *src, QWidget *parent)
    : QTextBrowser(parent), sourceEditor(src) {
    setFrameShape(QFrame::NoFrame);
    setOpenExternalLinks(true);
    document()->setDocumentMargin(28);
}

void PreviewTab::refresh(const ThemeColors &t,
                         int fontPt,
                         const QString &uiFontFamily,
                         const QString &monoFontFamily) {
    if (!sourceEditor) return;
    auto *sb = verticalScrollBar();
    const int oldScroll = sb->value();
    if (!sourceEditor->filePath.isEmpty()) {
        setSearchPaths({QFileInfo(sourceEditor->filePath).absolutePath()});
    }
    setHtml(renderMarkdownToHtml(sourceEditor->toPlainText(), t, fontPt, uiFontFamily, monoFontFamily));
    sb->setValue(qMin(oldScroll, sb->maximum()));
}

} // namespace lyte
