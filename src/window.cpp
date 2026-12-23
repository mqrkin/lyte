#include "window.hpp"
#include "icons.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QDBusConnection>
#include <QDBusVariant>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStringConverter>
#include <QStyle>
#include <QStyleHints>
#include <QTabBar>
#include <QTextCursor>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace lyte {

namespace {

QString cssFontStack(const QString &family, const QString &genericFallback) {
    if (family.isEmpty()) {
        return genericFallback;
    }
    QString escaped = family;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return QStringLiteral("'%1', %2").arg(escaped, genericFallback);
}

} // namespace

LyteWindow::LyteWindow(QWidget *parent) : QMainWindow(parent) {
    QSettings settings(QStringLiteral("lyte"), QStringLiteral("lyte"));
    fontPt = qBound(8, settings.value(QStringLiteral("fontPt"), 11).toInt(), 24);
    showLineNumbers = settings.value(QStringLiteral("lineNumbers"), true).toBool();
    themePref = parseThemePreference(settings.value(QStringLiteral("themeMode"), QStringLiteral("system")).toString());

    uiFontFamily = resolveUiFontFamily();
    monoFontFamily = resolveMonoFontFamily();

    bool initialDark = false;
    switch (themePref) {
    case ThemePreference::Dark:
        initialDark = true;
        break;
    case ThemePreference::Light:
        initialDark = false;
        break;
    case ThemePreference::System:
        initialDark = detectSystemDark();
        break;
    }
    theme = makeTheme(initialDark);

    setAcceptDrops(true);
    resize(980, 740);
    setMinimumSize(480, 320);

    auto *root = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Clean top header strip (36px): QTabBar left + action buttons right.
    headerBar = new QWidget(root);
    headerBar->setObjectName(QStringLiteral("headerBar"));
    headerBar->setFixedHeight(36);
    auto *headerLayout = new QHBoxLayout(headerBar);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(0);

    tabBar = new QTabBar(headerBar);
    tabBar->setDocumentMode(true);
    tabBar->setMovable(true);
    tabBar->setExpanding(false);
    tabBar->setDrawBase(false);
    tabBar->setElideMode(Qt::ElideMiddle);
    tabBar->setUsesScrollButtons(true);
    tabBar->setFixedHeight(36);
    headerLayout->addWidget(tabBar, 1);

    cornerBar = new QWidget(headerBar);
    cornerBar->setObjectName(QStringLiteral("cornerBar"));
    cornerBar->setFixedHeight(36);
    auto *cornerLayout = new QHBoxLayout(cornerBar);
    cornerLayout->setContentsMargins(6, 0, 6, 0);
    cornerLayout->setSpacing(3);

    btnNewTab = makeBarBtn(QString(), cornerBar);
    btnNewTab->setObjectName(QStringLiteral("iconOnlyBtn"));
    btnNewTab->setIconSize(QSize(14, 14));
    btnNewTab->setFixedSize(26, 26);
    btnNewTab->setToolTip(QStringLiteral("New tab (Ctrl+N)"));

    btnPreview = makeBarBtn(QStringLiteral("Preview"), cornerBar);
    btnPreview->setIconSize(QSize(14, 14));
    btnPreview->setToolTip(QStringLiteral("Open Markdown preview in new tab (Ctrl+Shift+V)"));
    btnSearch = makeBarBtn(QStringLiteral("Find"), cornerBar);
    btnSearch->setIconSize(QSize(14, 14));
    btnSearch->setToolTip(QStringLiteral("Find (Ctrl+F)"));
    btnTheme = makeBarBtn(QString(), cornerBar);
    btnTheme->setObjectName(QStringLiteral("iconOnlyBtn"));
    btnTheme->setIconSize(QSize(15, 15));
    btnTheme->setFixedSize(28, 26);
    btnTheme->setToolTip(theme.dark ? QStringLiteral("Switch to Light theme (Ctrl+Shift+T)")
                                    : QStringLiteral("Switch to Dark theme (Ctrl+Shift+T)"));

    cornerLayout->addWidget(btnNewTab);
    cornerLayout->addWidget(btnPreview);
    cornerLayout->addWidget(btnSearch);
    cornerLayout->addWidget(btnTheme);
    headerLayout->addWidget(cornerBar);

    rootLayout->addWidget(headerBar);

    // Non-intrusive inline banner for external on-disk modifications.
    externalBanner = new QWidget(root);
    externalBanner->setObjectName(QStringLiteral("externalBanner"));
    externalBanner->setVisible(false);
    auto *extLayout = new QHBoxLayout(externalBanner);
    extLayout->setContentsMargins(14, 5, 12, 5);
    extLayout->setSpacing(8);
    externalBannerLabel = new QLabel(QStringLiteral("File changed on disk"), externalBanner);
    btnExternalReload = makeBarBtn(QStringLiteral("Reload"), externalBanner);
    btnExternalReload->setIconSize(QSize(13, 13));
    btnExternalDismiss = makeBarBtn(QStringLiteral("Dismiss"), externalBanner);
    extLayout->addWidget(externalBannerLabel);
    extLayout->addStretch();
    extLayout->addWidget(btnExternalReload);
    extLayout->addWidget(btnExternalDismiss);
    rootLayout->addWidget(externalBanner);

    stack = new QStackedWidget(root);
    rootLayout->addWidget(stack, 1);

    // Compact bottom find/replace bar.
    findBar = new QWidget(root);
    findBar->setObjectName(QStringLiteral("findBar"));
    findBar->setVisible(false);
    auto *findLayout = new QHBoxLayout(findBar);
    findLayout->setContentsMargins(12, 6, 12, 6);
    findLayout->setSpacing(6);

    findInput = new QLineEdit(findBar);
    findInput->setPlaceholderText(QStringLiteral("Find..."));
    findStatusLabel = new QLabel(findBar);
    findStatusLabel->setObjectName(QStringLiteral("findStatusLabel"));
    findStatusLabel->setMinimumWidth(68);
    findStatusLabel->setAlignment(Qt::AlignCenter);
    replaceInput = new QLineEdit(findBar);
    replaceInput->setPlaceholderText(QStringLiteral("Replace..."));
    replaceInput->setVisible(false);

    btnFindPrev = makeBarBtn(QString(), findBar);
    btnFindPrev->setObjectName(QStringLiteral("iconOnlyBtn"));
    btnFindPrev->setIconSize(QSize(14, 14));
    btnFindPrev->setFixedSize(26, 26);
    btnFindPrev->setToolTip(QStringLiteral("Previous match"));
    btnFindNext = makeBarBtn(QString(), findBar);
    btnFindNext->setObjectName(QStringLiteral("iconOnlyBtn"));
    btnFindNext->setIconSize(QSize(14, 14));
    btnFindNext->setFixedSize(26, 26);
    btnFindNext->setToolTip(QStringLiteral("Next match"));
    btnReplace = makeBarBtn(QStringLiteral("Replace"), findBar);
    btnReplace->setVisible(false);
    btnReplaceAll = makeBarBtn(QStringLiteral("All"), findBar);
    btnReplaceAll->setVisible(false);
    btnFindClose = makeBarBtn(QString(), findBar);
    btnFindClose->setObjectName(QStringLiteral("iconOnlyBtn"));
    btnFindClose->setIconSize(QSize(13, 13));
    btnFindClose->setFixedSize(26, 26);
    btnFindClose->setToolTip(QStringLiteral("Close find bar (Esc)"));

    findLayout->addWidget(findInput, 2);
    findLayout->addWidget(findStatusLabel);
    findLayout->addWidget(replaceInput, 2);
    findLayout->addWidget(btnFindPrev);
    findLayout->addWidget(btnFindNext);
    findLayout->addWidget(btnReplace);
    findLayout->addWidget(btnReplaceAll);
    findLayout->addWidget(btnFindClose);
    rootLayout->addWidget(findBar);

    // Minimal status bar (24px).
    statusBarWidget = new QWidget(root);
    statusBarWidget->setObjectName(QStringLiteral("statusBarWidget"));
    statusBarWidget->setFixedHeight(24);
    auto *stLayout = new QHBoxLayout(statusBarWidget);
    stLayout->setContentsMargins(14, 0, 14, 0);
    stLeft = new QLabel(statusBarWidget);
    stRight = new QLabel(statusBarWidget);
    stLayout->addWidget(stLeft);
    stLayout->addStretch();
    stLayout->addWidget(stRight);
    rootLayout->addWidget(statusBarWidget);

    setCentralWidget(root);

    tabBar->installEventFilter(this);

    connect(tabBar, &QTabBar::currentChanged, this, [this](int idx) {
        if (idx >= 0 && idx < stack->count()) {
            stack->setCurrentIndex(idx);
        }
        updateWindowTitle();
        updateStatus();
        updateExternalBanner();
        if (findBar && findBar->isVisible()) {
            if (!currentEditor()) {
                replaceInput->setVisible(false);
                btnReplace->setVisible(false);
                btnReplaceAll->setVisible(false);
            }
            updateFindStatus();
        }
        if (auto *p = currentPreview()) {
            p->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
        }
    });
    connect(tabBar, &QTabBar::tabMoved, this, [this](int from, int to) {
        QWidget *w = stack->widget(from);
        if (!w) return;
        stack->removeWidget(w);
        stack->insertWidget(to, w);
        stack->setCurrentIndex(tabBar->currentIndex());
    });

    connect(btnNewTab, &QPushButton::clicked, this, [this]() { newEditorTab(); });
    connect(btnPreview, &QPushButton::clicked, this, &LyteWindow::openOrTogglePreviewTab);
    connect(btnSearch, &QPushButton::clicked, this, [this]() { openFind(false); });
    connect(btnTheme, &QPushButton::clicked, this, &LyteWindow::toggleTheme);

    connect(findInput, &QLineEdit::textChanged, this, [this]() { updateFindStatus(); });
    connect(findInput, &QLineEdit::returnPressed, this, [this]() { findNext(false); });
    connect(btnFindNext, &QPushButton::clicked, this, [this]() { findNext(false); });
    connect(btnFindPrev, &QPushButton::clicked, this, [this]() { findNext(true); });
    connect(btnReplace, &QPushButton::clicked, this, &LyteWindow::replaceCurrent);
    connect(btnReplaceAll, &QPushButton::clicked, this, &LyteWindow::replaceAll);
    connect(btnFindClose, &QPushButton::clicked, this, &LyteWindow::closeFind);
    connect(btnExternalReload, &QPushButton::clicked, this, [this]() { reloadCurrentFromDisk(); });
    connect(btnExternalDismiss, &QPushButton::clicked, this, &LyteWindow::dismissExternalBanner);

    fileWatcher = new QFileSystemWatcher(this);
    connect(fileWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        handleExternalPathEvent(path, false);
    });
    connect(fileWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &dirPath) {
        handleExternalPathEvent(dirPath, true);
    });

    setupShortcuts();
    setupSystemThemeSync();
    qApp->installEventFilter(this);
    applyTheme();
}

void LyteWindow::setDarkMode(bool dark, bool persist) {
    if (persist) {
        themePref = dark ? ThemePreference::Dark : ThemePreference::Light;
        cliThemeOverride = false;
        QSettings(QStringLiteral("lyte"), QStringLiteral("lyte"))
            .setValue(QStringLiteral("themeMode"), themePreferenceToString(themePref));
    } else {
        cliThemeOverride = true;
    }

    if (theme.dark == dark) return;
    theme = makeTheme(dark);
    applyTheme();
}

void LyteWindow::toggleTheme() {
    setDarkMode(!theme.dark, true);
}

EditorTab *LyteWindow::newEditorTab(const QString &path) {
    auto *ed = new EditorTab(theme, fontPt, stack);
    ed->setShowLineNumbers(showLineNumbers);
    ed->filePath = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
    ed->syncHighlighter();

    const int idx = stack->addWidget(ed);
    tabBar->addTab(ed->displayName());
    attachTabCloseButton(idx, ed);
    tabBar->setTabToolTip(idx, ed->filePath);
    tabBar->setCurrentIndex(idx);
    stack->setCurrentIndex(idx);

    connect(ed, &QPlainTextEdit::textChanged, this, [this, ed]() {
        if (ed->linkedPreview && stack->indexOf(ed->linkedPreview) != -1 &&
            stack->currentWidget() == ed->linkedPreview) {
            ed->linkedPreview->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
        }
        updateTabTitle(ed);
        if (ed == currentEditor()) {
            updateWindowTitle();
            updateStatus();
            if (findBar && findBar->isVisible()) {
                updateFindStatus();
            }
        }
    });
    connect(ed, &QPlainTextEdit::cursorPositionChanged, this, [this, ed]() {
        if (ed == currentEditor()) updateStatus();
    });

    updateWindowTitle();
    updateStatus();
    ed->setFocus();
    return ed;
}

bool LyteWindow::openFile(const QString &path) {
    const QString abs = QFileInfo(path).absoluteFilePath();
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) {
            if (ed->filePath == abs) {
                tabBar->setCurrentIndex(i);
                return true;
            }
        }
    }

    // Reuse single unmodified Untitled tab if present.
    EditorTab *ed = nullptr;
    if (stack->count() == 1) {
        if (auto *only = qobject_cast<EditorTab *>(stack->widget(0))) {
            if (only->filePath.isEmpty() && !only->document()->isModified() && only->toPlainText().isEmpty()) {
                ed = only;
            }
        }
    }
    if (!ed) ed = newEditorTab(abs);
    else ed->filePath = abs;

    QFile f(abs);
    if (f.exists()) {
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (!suppressDialogs) {
                QMessageBox::warning(this, QStringLiteral("lyte"),
                                     QStringLiteral("Cannot open %1: %2").arg(abs, f.errorString()));
            }
            return false;
        }
        QTextStream in(&f);
        in.setEncoding(QStringConverter::Utf8);
        const QString content = in.readAll();
        ed->savedText = content;
        ed->setPlainText(content);
    } else {
        ed->savedText.clear();
        ed->clear();
    }
    ed->externallyModified = false;
    ed->document()->setModified(false);
    ed->syncHighlighter();
    syncFileWatcher();
    updateTabTitle(ed);
    tabBar->setCurrentIndex(stack->indexOf(ed));
    updateWindowTitle();
    updateStatus();
    updateExternalBanner();
    return true;
}

void LyteWindow::openOrTogglePreviewTab() {
    if (auto *prev = currentPreview()) {
        if (prev->sourceEditor) {
            const int srcIdx = stack->indexOf(prev->sourceEditor);
            if (srcIdx != -1) {
                tabBar->setCurrentIndex(srcIdx);
                prev->sourceEditor->setFocus();
                return;
            }
        }
        return;
    }

    EditorTab *ed = currentEditor();
    if (!ed) return;

    if (ed->linkedPreview) {
        const int pIdx = stack->indexOf(ed->linkedPreview);
        if (pIdx != -1) {
            ed->linkedPreview->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
            tabBar->setCurrentIndex(pIdx);
            ed->linkedPreview->setFocus();
            return;
        }
    }

    auto *prev = new PreviewTab(ed, stack);
    ed->linkedPreview = prev;
    prev->refresh(theme, fontPt, uiFontFamily, monoFontFamily);

    const int edIdx = stack->indexOf(ed);
    const QString label = QStringLiteral("Preview ") + ed->displayName();
    const int pIdx = stack->insertWidget(edIdx + 1, prev);
    tabBar->insertTab(pIdx, label);
    attachTabCloseButton(pIdx, prev);
    tabBar->setTabToolTip(pIdx, QStringLiteral("Markdown Preview — ") + ed->filePath);
    tabBar->setCurrentIndex(pIdx);
    stack->setCurrentIndex(pIdx);
    prev->setFocus();
    updateWindowTitle();
    updateStatus();
}

bool LyteWindow::saveCurrent(bool saveAs) {
    EditorTab *ed = currentEditor();
    if (!ed && currentPreview()) ed = currentPreview()->sourceEditor;
    if (!ed) return false;
    return saveEditor(ed, saveAs);
}

bool LyteWindow::saveEditorToPath(EditorTab *ed, const QString &path, QString *errOut) {
    if (!ed || path.isEmpty()) {
        if (errOut) *errOut = QStringLiteral("Invalid save target");
        return false;
    }

    const QString absTarget = QFileInfo(path).absoluteFilePath();
    auto decrementSelfSave = [this, absTarget]() {
        auto it = selfSavingCounts.find(absTarget);
        if (it != selfSavingCounts.end()) {
            if (--(*it) <= 0) {
                selfSavingCounts.erase(it);
            }
        }
    };

    selfSavingCounts[absTarget] += 1;

    QSaveFile f(absTarget);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        decrementSelfSave();
        const QString err = f.errorString();
        if (errOut) *errOut = err;
        if (!suppressDialogs) {
            QMessageBox::warning(this, QStringLiteral("lyte"),
                                 QStringLiteral("Cannot save %1: %2").arg(absTarget, err));
        }
        return false;
    }

    const QString content = ed->toPlainText();
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << content;
    out.flush();
    if (out.status() != QTextStream::Ok) {
        f.cancelWriting();
        decrementSelfSave();
        const QString err = f.errorString().isEmpty() ? QStringLiteral("Write failed") : f.errorString();
        if (errOut) *errOut = err;
        if (!suppressDialogs) {
            QMessageBox::warning(this, QStringLiteral("lyte"),
                                 QStringLiteral("Cannot save %1: %2").arg(absTarget, err));
        }
        return false;
    }

    if (!f.commit()) {
        decrementSelfSave();
        const QString err = f.errorString().isEmpty() ? QStringLiteral("Commit failed") : f.errorString();
        if (errOut) *errOut = err;
        if (!suppressDialogs) {
            QMessageBox::warning(this, QStringLiteral("lyte"),
                                 QStringLiteral("Cannot save %1: %2").arg(absTarget, err));
        }
        return false;
    }

    ed->filePath = absTarget;
    ed->savedText = content;
    ed->externallyModified = false;
    ed->document()->setModified(false);
    ed->syncHighlighter();

    // Re-attach the inotify watch onto the newly renamed inode immediately.
    if (fileWatcher) {
        if (fileWatcher->files().contains(absTarget)) {
            fileWatcher->removePath(absTarget);
        }
        syncFileWatcher();
    }

    QTimer::singleShot(150, this, [this, absTarget]() {
        auto it = selfSavingCounts.find(absTarget);
        if (it != selfSavingCounts.end()) {
            if (--(*it) <= 0) {
                selfSavingCounts.erase(it);
            }
        }
        syncFileWatcher();
    });

    updateTabTitle(ed);
    updateWindowTitle();
    updateStatus();
    updateExternalBanner();
    return true;
}

int LyteWindow::tabCount() const {
    return stack->count();
}

EditorTab *LyteWindow::currentEditor() const {
    return qobject_cast<EditorTab *>(stack->currentWidget());
}

PreviewTab *LyteWindow::currentPreview() const {
    return qobject_cast<PreviewTab *>(stack->currentWidget());
}

bool LyteWindow::isDarkMode() const {
    return theme.dark;
}

int LyteWindow::fontSizePt() const {
    return fontPt;
}

void LyteWindow::closeTabAt(int idx) {
    closeTab(idx);
}

void LyteWindow::openFindBar(bool withReplace) {
    openFind(withReplace);
}

void LyteWindow::setFindText(const QString &text) {
    findInput->setText(text);
}

void LyteWindow::setReplaceText(const QString &text) {
    replaceInput->setText(text);
}

void LyteWindow::triggerFindNext(bool backwards) {
    findNext(backwards);
}

void LyteWindow::triggerReplaceAll() {
    replaceAll();
}

void LyteWindow::adjustZoom(int delta) {
    setZoom(qBound(8, fontPt + delta, 24));
}

void LyteWindow::setSuppressDialogsForTesting(bool suppress) {
    suppressDialogs = suppress;
}

bool LyteWindow::isExternalBannerVisible() const {
    return externalBanner && externalBanner->isVisibleTo(this);
}

bool LyteWindow::reloadCurrentFromDisk() {
    auto *ed = currentEditor();
    if (!ed || ed->filePath.isEmpty()) return false;

    QFile f(ed->filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (!suppressDialogs) {
            QMessageBox::warning(this, QStringLiteral("lyte"),
                                 QStringLiteral("Cannot reload %1: %2").arg(ed->filePath, f.errorString()));
        }
        return false;
    }

    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    const QString content = in.readAll();

    ed->savedText = content;
    ed->setPlainText(content);
    ed->document()->setModified(false);
    ed->externallyModified = false;
    if (ed->linkedPreview && stack->indexOf(ed->linkedPreview) != -1) {
        ed->linkedPreview->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
    }
    syncFileWatcher();
    updateTabTitle(ed);
    updateWindowTitle();
    updateStatus();
    updateExternalBanner();
    if (findBar && findBar->isVisible()) {
        updateFindStatus();
    }
    return true;
}

void LyteWindow::dismissExternalBanner() {
    if (auto *ed = currentEditor()) {
        ed->externallyModified = false;
    }
    updateExternalBanner();
}

bool LyteWindow::eventFilter(QObject *obj, QEvent *event) {
    if (obj == tabBar && event->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::MiddleButton) {
            const int idx = tabBar->tabAt(me->pos());
            if (idx >= 0) {
                closeTab(idx);
                return true;
            }
        }
    }
    if (event->type() == QEvent::Paint) {
        if (auto *tb = qobject_cast<QToolButton *>(obj);
            tb && tb->parentWidget() == tabBar && tb->property("lyteStyledScroller").toBool()) {
            QPainter p(tb);
            const QRect r = tb->rect();
            const bool enabled = tb->isEnabled();
            const bool hovered = enabled && tb->underMouse();
            p.fillRect(r, QColor(hovered ? theme.hoverBg : theme.barBg));
            p.setPen(QColor(theme.border));
            p.drawLine(r.topLeft(), r.bottomLeft());
            p.drawLine(r.bottomLeft(), r.bottomRight());

            const bool isLeft = (tb->arrowType() == Qt::LeftArrow) ||
                                (tb->property("lyteScrollDir").toString() == QStringLiteral("left"));
            QColor iconCol(hovered ? theme.fg : theme.muted);
            if (!enabled) {
                iconCol.setAlphaF(0.32);
            }
            const QIcon ic = makeIcon(isLeft ? IconKind::ChevronLeft : IconKind::ChevronRight, iconCol, 14);
            const QRect iconRect(r.center().x() - 7, r.center().y() - 7, 14, 14);
            ic.paint(&p, iconRect);
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress) {
        auto *w = qobject_cast<QWidget *>(obj);
        if (obj != this && (!w || w->window() != this)) {
            return QMainWindow::eventFilter(obj, event);
        }

        auto *ke = static_cast<QKeyEvent *>(event);
        const auto mods = ke->modifiers();

        // Handle Ctrl+Shift+V reliably even on non-Latin keyboard layouts (Cyrillic М = 0x041C/0x043C, XKB scan 55).
        const bool isVKey = (ke->key() == Qt::Key_V || ke->key() == 0x041C || ke->key() == 0x043C ||
                             ke->nativeScanCode() == 55);
        if (isVKey && (mods & Qt::ControlModifier) && (mods & Qt::ShiftModifier) &&
            !(mods & Qt::AltModifier)) {
            openOrTogglePreviewTab();
            return true;
        }

        // Non-ASCII ControlModifier fallback using XKB (evdev + 8) scan codes.
        const bool isNonAscii = ((ke->key() > 0x7f && ke->key() < 0x01000000) ||
                                 ke->key() == 0 || ke->key() == Qt::Key_unknown);
        if (isNonAscii && (mods & Qt::ControlModifier) && !(mods & Qt::AltModifier)) {
            const quint32 scan = ke->nativeScanCode();
            if (scan == 39) { // S
                saveCurrent((mods & Qt::ShiftModifier) != 0);
                return true;
            }
            if (!(mods & Qt::ShiftModifier)) {
                switch (scan) {
                case 41: // F
                    openFind(false);
                    return true;
                case 43: // H
                    openFind(true);
                    return true;
                case 25: // W
                    if (const int idx = tabBar->currentIndex(); idx >= 0) closeTab(idx);
                    return true;
                case 32: // O
                    openFileDialog();
                    return true;
                case 57: // N
                    newEditorTab();
                    return true;
                case 46: // L
                    toggleLineNumbers();
                    return true;
                case 56: // B
                    wrapSelection(QStringLiteral("**"), QStringLiteral("**"));
                    return true;
                case 31: // I
                    wrapSelection(QStringLiteral("*"), QStringLiteral("*"));
                    return true;
                case 45: // K
                    wrapSelection(QStringLiteral("`"), QStringLiteral("`"));
                    return true;
                default:
                    break;
                }
            }
        }

        if (ke->key() == Qt::Key_Escape && findBar->isVisible()) {
            closeFind();
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void LyteWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void LyteWindow::dropEvent(QDropEvent *e) {
    for (const auto &url : e->mimeData()->urls()) {
        if (url.isLocalFile()) openFile(url.toLocalFile());
    }
}

void LyteWindow::closeEvent(QCloseEvent *e) {
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) {
            if (!maybeSave(ed)) {
                e->ignore();
                return;
            }
        }
    }
    e->accept();
}

void LyteWindow::changeEvent(QEvent *e) {
    QMainWindow::changeEvent(e);
    // Re-assert our explicit theme if the platform palette changes.
    if (e->type() == QEvent::ApplicationPaletteChange && !applyingTheme && stack) {
        applyTheme();
    }
}

void LyteWindow::onPortalSettingChanged(const QString &ns, const QString &key, const QDBusVariant &value) {
    if (ns != QStringLiteral("org.freedesktop.appearance") ||
        key != QStringLiteral("color-scheme")) {
        return;
    }
    if (auto dark = extractPortalColorScheme(value.variant())) {
        applySystemDark(*dark);
    }
}

QPushButton *LyteWindow::makeBarBtn(const QString &text, QWidget *parent) {
    auto *b = new QPushButton(text, parent);
    b->setCursor(Qt::PointingHandCursor);
    b->setFlat(true);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}

void LyteWindow::attachTabCloseButton(int idx, QWidget *tabWidget) {
    auto *btn = new QPushButton(tabBar);
    btn->setFixedSize(18, 18);
    btn->setIconSize(QSize(11, 11));
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFlat(true);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setProperty("tabCloseBtn", true);
    styleCloseBtn(btn);
    connect(btn, &QPushButton::clicked, this, [this, tabWidget]() {
        const int cur = stack->indexOf(tabWidget);
        if (cur >= 0) closeTab(cur);
    });
    tabBar->setTabButton(idx, QTabBar::RightSide, btn);
}

void LyteWindow::styleCloseBtn(QPushButton *btn) const {
    btn->setIcon(makeHoverIcon(IconKind::Close, QColor(theme.muted), QColor(theme.fg), 11));
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { border: none; border-radius: 4px; background: transparent; padding: 0; }"
        "QPushButton:hover { background: %1; }"
    ).arg(theme.hoverBg));
}

void LyteWindow::setupShortcuts() {
    auto bind = [this](const QKeySequence &seq, auto fn) {
        auto *sc = new QShortcut(seq, this);
        sc->setContext(Qt::WindowShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    bind(QKeySequence::Save, [this]() { saveCurrent(false); });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), [this]() { saveCurrent(true); });
    bind(QKeySequence::Open, [this]() { openFileDialog(); });
    bind(QKeySequence::New, [this]() { newEditorTab(); });
    bind(QKeySequence::Find, [this]() { openFind(false); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_H), [this]() { openFind(true); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_W), [this]() {
        const int idx = tabBar->currentIndex();
        if (idx >= 0) closeTab(idx);
    });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Q), [this]() { close(); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Tab), [this]() {
        if (tabBar->count() > 1) tabBar->setCurrentIndex((tabBar->currentIndex() + 1) % tabBar->count());
    });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab), [this]() {
        if (tabBar->count() > 1) tabBar->setCurrentIndex((tabBar->currentIndex() - 1 + tabBar->count()) % tabBar->count());
    });
    bind(QKeySequence(Qt::CTRL | Qt::Key_L), [this]() { toggleLineNumbers(); });
    bind(QKeySequence(Qt::ALT | Qt::Key_Z), [this]() {
        if (auto *ed = currentEditor()) {
            const bool wrapped = ed->wordWrapMode() != QTextOption::NoWrap;
            ed->setWordWrapMode(wrapped ? QTextOption::NoWrap : QTextOption::WrapAtWordBoundaryOrAnywhere);
        }
    });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), [this]() { toggleTheme(); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Equal), [this]() { adjustZoom(1); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Plus), [this]() { adjustZoom(1); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_Minus), [this]() { adjustZoom(-1); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_0), [this]() { setZoom(11); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_B), [this]() { wrapSelection(QStringLiteral("**"), QStringLiteral("**")); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_I), [this]() { wrapSelection(QStringLiteral("*"), QStringLiteral("*")); });
    bind(QKeySequence(Qt::CTRL | Qt::Key_K), [this]() { wrapSelection(QStringLiteral("`"), QStringLiteral("`")); });
}

void LyteWindow::openFileDialog() {
    if (suppressDialogs) return;
    const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Open file"), currentDir());
    if (!p.isEmpty()) openFile(p);
}

void LyteWindow::toggleLineNumbers() {
    showLineNumbers = !showLineNumbers;
    QSettings(QStringLiteral("lyte"), QStringLiteral("lyte")).setValue(QStringLiteral("lineNumbers"), showLineNumbers);
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) {
            ed->setShowLineNumbers(showLineNumbers);
        }
    }
}

void LyteWindow::closeTab(int idx) {
    QWidget *w = stack->widget(idx);
    if (!w) return;
    if (auto *ed = qobject_cast<EditorTab *>(w)) {
        if (!maybeSave(ed)) return;
        if (ed->linkedPreview) {
            const int pIdx = stack->indexOf(ed->linkedPreview);
            if (pIdx != -1) {
                QWidget *pw = stack->widget(pIdx);
                tabBar->removeTab(pIdx);
                stack->removeWidget(pw);
                delete pw;
                idx = stack->indexOf(ed);
            }
        }
    }
    tabBar->removeTab(idx);
    stack->removeWidget(w);
    delete w;
    syncFileWatcher();
    if (stack->count() == 0) {
        updateExternalBanner();
        close();
    } else {
        stack->setCurrentIndex(tabBar->currentIndex());
        updateExternalBanner();
    }
}

void LyteWindow::wrapSelection(const QString &left, const QString &right) {
    auto *ed = currentEditor();
    if (!ed) return;
    QTextCursor c = ed->textCursor();
    const QString sel = c.selectedText();
    c.insertText(left + sel + right);
    if (sel.isEmpty()) {
        c.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, right.length());
        ed->setTextCursor(c);
    }
}

QString LyteWindow::currentDir() const {
    if (auto *ed = currentEditor(); ed && !ed->filePath.isEmpty()) {
        return QFileInfo(ed->filePath).absolutePath();
    }
    return QDir::homePath();
}

bool LyteWindow::saveEditor(EditorTab *ed, bool saveAs) {
    QString target = ed->filePath;
    if (saveAs || target.isEmpty()) {
        if (suppressDialogs) return false;
        target = QFileDialog::getSaveFileName(
            this, QStringLiteral("Save file"),
            target.isEmpty() ? currentDir() + QStringLiteral("/untitled.md") : target);
        if (target.isEmpty()) return false;
    }
    return saveEditorToPath(ed, target);
}

bool LyteWindow::maybeSave(EditorTab *ed) {
    if (!ed || !ed->hasUnsavedChanges()) return true;
    if (suppressDialogs) return true;

    const QString uiCss = cssFontStack(uiFontFamily, QStringLiteral("sans-serif"));
    QMessageBox box(this);
    box.setIcon(QMessageBox::NoIcon);
    box.setWindowTitle(QStringLiteral("Unsaved changes"));
    box.setText(QStringLiteral("Save changes to %1 before closing?").arg(ed->displayName()));
    auto *btnSave = box.addButton(QStringLiteral("Save"), QMessageBox::AcceptRole);
    auto *btnDiscard = box.addButton(QStringLiteral("Discard"), QMessageBox::DestructiveRole);
    box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(btnSave);
    box.setStyleSheet(QStringLiteral(
        "QMessageBox { background: %1; color: %2; font-family: %6; font-size: 10pt; font-weight: 400; }"
        "QLabel { color: %2; font-family: %6; font-size: 10pt; font-weight: 400; }"
        "QPushButton { background: %3; color: %2; border: 1px solid %4; border-radius: 5px; padding: 5px 14px; font-family: %6; font-size: 10pt; font-weight: 400; }"
        "QPushButton:hover { background: %5; }"
    ).arg(theme.bg, theme.fg, theme.barBg, theme.border, theme.hoverBg, uiCss));
    box.exec();
    if (box.clickedButton() == btnSave) return saveEditor(ed, false);
    return box.clickedButton() == btnDiscard;
}

void LyteWindow::openFind(bool withReplace) {
    if (withReplace && !currentEditor()) {
        if (auto *p = currentPreview(); p && p->sourceEditor) {
            const int idx = stack->indexOf(p->sourceEditor);
            if (idx >= 0) tabBar->setCurrentIndex(idx);
        } else {
            return;
        }
    }
    if (!currentEditor() && !currentPreview()) {
        return;
    }
    findBar->setVisible(true);
    const bool allowReplace = withReplace && (currentEditor() != nullptr);
    replaceInput->setVisible(allowReplace);
    btnReplace->setVisible(allowReplace);
    btnReplaceAll->setVisible(allowReplace);
    const QString sel = currentEditor()
        ? currentEditor()->textCursor().selectedText()
        : currentPreview()->textCursor().selectedText();
    if (!sel.isEmpty() && !sel.contains(QChar(0x2029))) findInput->setText(sel);
    updateFindStatus();
    findInput->setFocus();
    findInput->selectAll();
}

void LyteWindow::closeFind() {
    findBar->setVisible(false);
    if (auto *w = stack->currentWidget()) w->setFocus();
}

void LyteWindow::findNext(bool backwards) {
    const QString q = findInput->text();
    if (q.isEmpty()) {
        updateFindStatus();
        return;
    }
    const QTextDocument::FindFlags flags = backwards ? QTextDocument::FindBackward : QTextDocument::FindFlags();
    if (auto *ed = currentEditor()) {
        if (!ed->find(q, flags)) {
            QTextCursor c = ed->textCursor();
            c.movePosition(backwards ? QTextCursor::End : QTextCursor::Start);
            ed->setTextCursor(c);
            ed->find(q, flags);
        }
    } else if (auto *p = currentPreview()) {
        if (!p->find(q, flags)) {
            QTextCursor c = p->textCursor();
            c.movePosition(backwards ? QTextCursor::End : QTextCursor::Start);
            p->setTextCursor(c);
            p->find(q, flags);
        }
    }
    updateFindStatus();
}

void LyteWindow::updateFindStatus() {
    if (!findStatusLabel) return;
    const QString q = findInput->text();
    QString text;
    QTextCursor cur;
    if (auto *ed = currentEditor()) {
        text = ed->toPlainText();
        cur = ed->textCursor();
    } else if (auto *p = currentPreview()) {
        text = p->toPlainText();
        cur = p->textCursor();
    } else {
        findStatusLabel->clear();
        return;
    }

    if (q.isEmpty()) {
        findStatusLabel->clear();
        findStatusLabel->setProperty("noMatch", false);
        findStatusLabel->style()->unpolish(findStatusLabel);
        findStatusLabel->style()->polish(findStatusLabel);
        return;
    }

    int total = 0;
    int current = 0;
    const bool hasExactSel = cur.hasSelection() && (cur.selectionEnd() - cur.selectionStart() == q.size());
    const int selStart = cur.selectionStart();
    qsizetype pos = 0;
    while ((pos = text.indexOf(q, pos, Qt::CaseInsensitive)) != -1) {
        ++total;
        if (hasExactSel && pos == selStart) {
            current = total;
        }
        pos += q.size();
    }

    const bool noMatch = (total == 0);
    if (noMatch) {
        findStatusLabel->setText(QStringLiteral("No results"));
    } else if (current > 0) {
        findStatusLabel->setText(QStringLiteral("%1 / %2").arg(current).arg(total));
    } else {
        findStatusLabel->setText(QStringLiteral("%1 found").arg(total));
    }
    if (findStatusLabel->property("noMatch").toBool() != noMatch) {
        findStatusLabel->setProperty("noMatch", noMatch);
        findStatusLabel->style()->unpolish(findStatusLabel);
        findStatusLabel->style()->polish(findStatusLabel);
    }
}

void LyteWindow::replaceCurrent() {
    auto *ed = currentEditor();
    const QString q = findInput->text();
    if (!ed || q.isEmpty()) return;
    QTextCursor c = ed->textCursor();
    if (c.hasSelection() && c.selectedText() == q) c.insertText(replaceInput->text());
    findNext(false);
}

void LyteWindow::replaceAll() {
    auto *ed = currentEditor();
    const QString q = findInput->text();
    if (!ed || q.isEmpty()) return;
    QString text = ed->toPlainText();
    text.replace(q, replaceInput->text());
    QTextCursor c = ed->textCursor();
    c.beginEditBlock();
    c.select(QTextCursor::Document);
    c.insertText(text);
    c.endEditBlock();
    updateFindStatus();
}

void LyteWindow::setZoom(int pt) {
    fontPt = pt;
    QSettings(QStringLiteral("lyte"), QStringLiteral("lyte")).setValue(QStringLiteral("fontPt"), fontPt);
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) ed->applyFont(fontPt);
        if (auto *p = qobject_cast<PreviewTab *>(stack->widget(i))) p->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
    }
    applyTheme();
}

void LyteWindow::setupSystemThemeSync() {
    // 1. Direct xdg-desktop-portal DBus signal.
    const bool portalConnected = QDBusConnection::sessionBus().connect(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.Settings"),
        QStringLiteral("SettingChanged"),
        this,
        SLOT(onPortalSettingChanged(QString,QString,QDBusVariant)));

    // 2. Instant watcher on $XDG_RUNTIME_DIR/theme-mode when present.
    const QString modeFile = runtimeThemeModePath();
    const QString modeDir = QFileInfo(modeFile).absolutePath();
    runtimeWatcher = new QFileSystemWatcher(this);
    auto *runtimeRetry = new QTimer(this);
    runtimeRetry->setSingleShot(true);
    runtimeRetry->setInterval(15);

    auto syncRuntimeWatch = [this, modeFile, modeDir]() {
        if (QFileInfo::exists(modeFile)) {
            if (!runtimeWatcher->files().contains(modeFile)) {
                runtimeWatcher->addPath(modeFile);
            }
            if (runtimeWatcher->directories().contains(modeDir)) {
                runtimeWatcher->removePath(modeDir);
            }
        } else if (QFileInfo::exists(modeDir) && !runtimeWatcher->directories().contains(modeDir)) {
            runtimeWatcher->addPath(modeDir);
        }
    };
    auto applyRuntimeMode = [this, runtimeRetry, syncRuntimeWatch]() {
        syncRuntimeWatch();
        if (auto dark = readRuntimeThemeMode()) {
            runtimeRetry->stop();
            applySystemDark(*dark);
        } else if (QFileInfo::exists(runtimeThemeModePath())) {
            // Retry once if we caught the truncate window before write() completed.
            runtimeRetry->start();
        }
    };
    syncRuntimeWatch();
    connect(runtimeWatcher, &QFileSystemWatcher::fileChanged, this, applyRuntimeMode);
    connect(runtimeWatcher, &QFileSystemWatcher::directoryChanged, this, applyRuntimeMode);
    connect(runtimeRetry, &QTimer::timeout, this, [this, syncRuntimeWatch]() {
        syncRuntimeWatch();
        if (auto dark = readRuntimeThemeMode()) {
            applySystemDark(*dark);
        }
    });

    // 3. Fallback when xdg-desktop-portal DBus is unavailable.
    if (!portalConnected) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        if (!isQt6ctPlatformTheme()) {
            if (auto *hints = QGuiApplication::styleHints()) {
                connect(hints, &QStyleHints::colorSchemeChanged, this,
                        [this](Qt::ColorScheme scheme) {
                            if (scheme == Qt::ColorScheme::Dark) applySystemDark(true);
                            else if (scheme == Qt::ColorScheme::Light) applySystemDark(false);
                        });
            }
        }
#endif
        const QString gtkDir = QDir::homePath() + QStringLiteral("/.config/gtk-4.0");
        const QString gtkIni = gtkDir + QStringLiteral("/settings.ini");
        gtkWatcher = new QFileSystemWatcher(this);
        if (QFileInfo::exists(gtkIni)) gtkWatcher->addPath(gtkIni);
        else if (QFileInfo::exists(gtkDir)) gtkWatcher->addPath(gtkDir);
        auto applyGtk = [this, gtkIni]() {
            if (QFileInfo::exists(gtkIni) && !gtkWatcher->files().contains(gtkIni)) {
                gtkWatcher->addPath(gtkIni);
            }
            if (auto dark = detectGtkDark()) applySystemDark(*dark);
        };
        connect(gtkWatcher, &QFileSystemWatcher::fileChanged, this, applyGtk);
        connect(gtkWatcher, &QFileSystemWatcher::directoryChanged, this, applyGtk);
    }
}

void LyteWindow::applySystemDark(bool dark) {
    if (themePref != ThemePreference::System || cliThemeOverride) return;
    if (theme.dark == dark) return;
    theme = makeTheme(dark);
    applyTheme();
}

void LyteWindow::applyTheme() {
    applyingTheme = true;
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) ed->setTheme(theme);
        if (auto *p = qobject_cast<PreviewTab *>(stack->widget(i))) p->refresh(theme, fontPt, uiFontFamily, monoFontFamily);
        if (auto *b = qobject_cast<QPushButton *>(tabBar->tabButton(i, QTabBar::RightSide))) {
            styleCloseBtn(b);
        }
    }

    const QString uiCss = cssFontStack(uiFontFamily, QStringLiteral("sans-serif"));
    const QString monoCss = cssFontStack(monoFontFamily, QStringLiteral("monospace"));
    const QString scrollIdle = theme.dark ? QStringLiteral("#3F3F46") : QStringLiteral("#D4D4D8");
    const QString scrollHover = theme.dark ? QStringLiteral("#71717A") : QStringLiteral("#A1A1AA");
    const QString noMatchColor = theme.dark ? QStringLiteral("#FB7185") : QStringLiteral("#E11D48");

    const QString style = QStringLiteral(
        "QMainWindow, QWidget { background-color: %1; color: %2; }\n"
        "QPlainTextEdit { background-color: %1; color: %2; font-family: %11; font-size: %9pt; font-weight: 400; selection-background-color: %3; selection-color: #FFFFFF; }\n"
        "QTextBrowser { background-color: %1; color: %2; font-family: %10; font-weight: 400; selection-background-color: %3; selection-color: #FFFFFF; }\n"
        "QTabBar { background: %5; border: none; font-family: %10; font-size: 10pt; font-weight: 400; }\n"
        "QTabBar::tear { width: 0px; border: none; image: none; }\n"
        "QTabBar::scroller { width: 52px; }\n"
        "QTabBar QToolButton { background: %5; border: none; border-left: 1px solid %4; border-bottom: 1px solid %4; border-radius: 0px; margin: 0px; padding: 0px; }\n"
        "QTabBar QToolButton:hover { background: %8; }\n"
        "QTabBar QToolButton:disabled { background: %5; }\n"
        "QTabBar QToolButton::left-arrow, QTabBar QToolButton::right-arrow { image: none; width: 0px; height: 0px; }\n"
        "QTabBar::tab { background: %6; color: %7; height: 35px; padding: 0 10px 0 12px; border: none; border-right: 1px solid %4; border-bottom: 1px solid %4; min-width: 96px; max-width: 220px; font-weight: 400; }\n"
        "QTabBar::tab:selected { background: %1; color: %2; font-weight: 400; border-top: 2px solid %3; border-bottom: 1px solid %1; height: 33px; }\n"
        "QTabBar::tab:hover:!selected { background: %8; color: %2; }\n"
        "QLineEdit { background: %1; color: %2; border: 1px solid %4; border-radius: 5px; padding: 3px 8px; font-family: %10; font-size: 10pt; font-weight: 400; }\n"
        "QLineEdit:focus { border-color: %3; }\n"
        "QToolTip { background: %5; color: %2; border: 1px solid %4; border-radius: 5px; padding: 4px 8px; font-family: %10; font-size: 9pt; }\n"
        "QMenu { background: %5; color: %2; border: 1px solid %4; border-radius: 6px; padding: 4px; font-family: %10; font-size: 9.5pt; }\n"
        "QMenu::item { padding: 5px 22px 5px 12px; border-radius: 4px; }\n"
        "QMenu::item:selected { background: %8; color: %2; }\n"
        "QMenu::item:disabled { color: %7; }\n"
        "QMenu::separator { height: 1px; background: %4; margin: 4px 8px; }\n"
        "QScrollBar:vertical { background: transparent; width: 8px; margin: 2px 1px; }\n"
        "QScrollBar::handle:vertical { background: %12; border-radius: 3px; min-height: 28px; }\n"
        "QScrollBar::handle:vertical:hover { background: %13; }\n"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }\n"
        "QScrollBar:horizontal { background: transparent; height: 8px; margin: 1px 2px; }\n"
        "QScrollBar::handle:horizontal { background: %12; border-radius: 3px; min-width: 28px; }\n"
        "QScrollBar::handle:horizontal:hover { background: %13; }\n"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }\n"
    ).arg(theme.bg, theme.fg, theme.accent, theme.border,
          theme.barBg, theme.tabInactiveBg, theme.muted, theme.hoverBg,
          QString::number(fontPt), uiCss, monoCss, scrollIdle, scrollHover);
    setStyleSheet(style);

    headerBar->setStyleSheet(QStringLiteral(
        "QWidget#headerBar { background: %1; border-bottom: 1px solid %2; }"
    ).arg(theme.barBg, theme.border));

    cornerBar->setStyleSheet(QStringLiteral(
        "QWidget#cornerBar { background: %5; border-left: 1px solid %6; border-bottom: 1px solid %6; }"
        "QPushButton { border: none; border-radius: 5px; padding: 4px 8px; color: %1; background: transparent; font-family: %4; font-size: 9.5pt; font-weight: 400; }"
        "QPushButton#iconOnlyBtn { padding: 0px; }"
        "QPushButton:hover { background: %2; color: %3; }"
    ).arg(theme.muted, theme.hoverBg, theme.fg, uiCss, theme.barBg, theme.border));

    findBar->setStyleSheet(QStringLiteral(
        "QWidget#findBar { background: %1; border-top: 1px solid %2; }"
        "QLabel#findStatusLabel { border: none; color: %6; background: transparent; font-family: %5; font-size: 9pt; font-weight: 400; }"
        "QLabel#findStatusLabel[noMatch=\"true\"] { color: %7; }"
        "QPushButton { border: none; border-radius: 5px; padding: 4px 10px; color: %3; background: transparent; font-family: %5; font-size: 10pt; font-weight: 400; }"
        "QPushButton#iconOnlyBtn { padding: 0px; }"
        "QPushButton:hover { background: %4; }"
    ).arg(theme.barBg, theme.border, theme.fg, theme.hoverBg, uiCss, theme.muted, noMatchColor));

    externalBanner->setStyleSheet(QStringLiteral(
        "QWidget#externalBanner { background: %1; border-bottom: 1px solid %2; }"
        "QLabel { border: none; color: %3; background: transparent; font-family: %5; font-size: 9.5pt; font-weight: 500; }"
        "QPushButton { border: 1px solid %2; border-radius: 5px; padding: 3px 10px; color: %3; background: transparent; font-family: %5; font-size: 9.5pt; font-weight: 400; }"
        "QPushButton:hover { background: %4; }"
    ).arg(theme.barBg, theme.border, theme.fg, theme.hoverBg, uiCss));

    statusBarWidget->setStyleSheet(QStringLiteral(
        "QWidget#statusBarWidget { background: %1; border-top: 1px solid %2; }"
        "QLabel { border: none; background: transparent; color: %3; font-family: %4; font-size: 9pt; font-weight: 400; }"
    ).arg(theme.barBg, theme.border, theme.muted, uiCss));
    updateIcons();
    styleTabScrollButtons();
    applyingTheme = false;
}

void LyteWindow::styleTabScrollButtons() {
    const auto buttons = tabBar->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly);
    for (int i = 0; i < buttons.size(); ++i) {
        QToolButton *tb = buttons[i];
        QString dir = tb->property("lyteScrollDir").toString();
        if (dir.isEmpty()) {
            if (tb->arrowType() == Qt::LeftArrow) {
                dir = QStringLiteral("left");
            } else if (tb->arrowType() == Qt::RightArrow) {
                dir = QStringLiteral("right");
            } else {
                dir = (i == 0) ? QStringLiteral("left") : QStringLiteral("right");
            }
            tb->setProperty("lyteScrollDir", dir);
        }
        if (!tb->property("lyteStyledScroller").toBool()) {
            tb->setProperty("lyteStyledScroller", true);
            tb->installEventFilter(this);
        }
        tb->setAutoRaise(true);
        tb->setFocusPolicy(Qt::NoFocus);
        tb->setCursor(Qt::PointingHandCursor);
        tb->update();
    }
}

void LyteWindow::updateIcons() {
    const QColor mutedCol(theme.muted);
    const QColor fgCol(theme.fg);
    const bool inPreview = (currentPreview() != nullptr);
    btnNewTab->setIcon(makeHoverIcon(IconKind::Plus, mutedCol, fgCol, 14));
    btnPreview->setIcon(makeHoverIcon(inPreview ? IconKind::Code : IconKind::Eye, mutedCol, fgCol, 14));
    btnSearch->setIcon(makeHoverIcon(IconKind::Search, mutedCol, fgCol, 14));
    btnTheme->setIcon(makeHoverIcon(theme.dark ? IconKind::Sun : IconKind::Moon, mutedCol, fgCol, 15));
    btnTheme->setToolTip(theme.dark ? QStringLiteral("Switch to Light theme (Ctrl+Shift+T)")
                                    : QStringLiteral("Switch to Dark theme (Ctrl+Shift+T)"));
    btnFindPrev->setIcon(makeHoverIcon(IconKind::ChevronUp, mutedCol, fgCol, 14));
    btnFindNext->setIcon(makeHoverIcon(IconKind::ChevronDown, mutedCol, fgCol, 14));
    btnFindClose->setIcon(makeHoverIcon(IconKind::Close, mutedCol, fgCol, 13));
    btnExternalReload->setIcon(makeHoverIcon(IconKind::RefreshCw, fgCol, fgCol, 13));
}

void LyteWindow::updateTabTitle(EditorTab *ed) {
    const int idx = stack->indexOf(ed);
    if (idx == -1) return;
    const QString dirty = ed->hasUnsavedChanges() ? QStringLiteral(" •") : QString();
    tabBar->setTabText(idx, ed->displayName() + dirty);
    tabBar->setTabToolTip(idx, ed->filePath);
    if (ed->linkedPreview) {
        const int pIdx = stack->indexOf(ed->linkedPreview);
        if (pIdx != -1) tabBar->setTabText(pIdx, QStringLiteral("Preview ") + ed->displayName());
    }
}

void LyteWindow::updateWindowTitle() {
    if (auto *ed = currentEditor()) {
        const QString dirty = ed->hasUnsavedChanges() ? QStringLiteral(" •") : QString();
        setWindowTitle(ed->displayName() + dirty + QStringLiteral(" — lyte"));
    } else if (auto *p = currentPreview()) {
        const QString n = p->sourceEditor ? p->sourceEditor->displayName() : QStringLiteral("Markdown");
        setWindowTitle(QStringLiteral("Preview ") + n + QStringLiteral(" — lyte"));
    } else {
        setWindowTitle(QStringLiteral("lyte"));
    }
}

void LyteWindow::updateStatus() {
    if (auto *ed = currentEditor()) {
        const QTextCursor c = ed->textCursor();
        const int line = c.blockNumber() + 1;
        const int col = c.positionInBlock() + 1;
        const int chars = qMax(0, ed->document()->characterCount() - 1);
        const int lines = ed->document()->blockCount();
        stLeft->setText(QStringLiteral("Ln %1, Col %2  ·  %3 lines  ·  %4 chars  ·  UTF-8")
                            .arg(line).arg(col).arg(lines).arg(chars));
        const bool md = ed->isMarkdown();
        btnPreview->setVisible(md);
        btnPreview->setText(QStringLiteral("Preview"));
        btnPreview->setIcon(makeHoverIcon(IconKind::Eye, QColor(theme.muted), QColor(theme.fg), 14));
        stRight->setText(md ? QStringLiteral("Markdown  ·  Ctrl+Shift+V Preview tab")
                            : QStringLiteral("Plain Text"));
    } else if (auto *p = currentPreview()) {
        const QString srcName = p->sourceEditor ? p->sourceEditor->displayName() : QStringLiteral("Markdown");
        stLeft->setText(QStringLiteral("Preview  ·  %1").arg(srcName));
        stRight->setText(QStringLiteral("Markdown Preview  ·  Ctrl+Shift+V Source  ·  Ctrl+W Close tab"));
        btnPreview->setVisible(true);
        btnPreview->setText(QStringLiteral("Source"));
        btnPreview->setIcon(makeHoverIcon(IconKind::Code, QColor(theme.muted), QColor(theme.fg), 14));
    }
}

void LyteWindow::syncFileWatcher() {
    if (!fileWatcher) return;

    QSet<QString> desiredFiles;
    QSet<QString> desiredDirs;
    for (int i = 0; i < stack->count(); ++i) {
        if (auto *ed = qobject_cast<EditorTab *>(stack->widget(i))) {
            if (!ed->filePath.isEmpty()) {
                const QFileInfo fi(ed->filePath);
                const QString absFile = fi.absoluteFilePath();
                const QString absDir = fi.absolutePath();
                if (fi.exists()) {
                    desiredFiles.insert(absFile);
                }
                if (QFileInfo::exists(absDir)) {
                    desiredDirs.insert(absDir);
                }
            }
        }
    }

    QStringList removeFiles;
    for (const QString &f : fileWatcher->files()) {
        if (!desiredFiles.contains(f)) removeFiles.append(f);
    }
    if (!removeFiles.isEmpty()) fileWatcher->removePaths(removeFiles);

    QStringList removeDirs;
    for (const QString &d : fileWatcher->directories()) {
        if (!desiredDirs.contains(d)) removeDirs.append(d);
    }
    if (!removeDirs.isEmpty()) fileWatcher->removePaths(removeDirs);

    const QStringList curFiles = fileWatcher->files();
    for (const QString &f : desiredFiles) {
        if (!curFiles.contains(f)) fileWatcher->addPath(f);
    }
    const QStringList curDirs = fileWatcher->directories();
    for (const QString &d : desiredDirs) {
        if (!curDirs.contains(d)) fileWatcher->addPath(d);
    }
}

void LyteWindow::handleExternalPathEvent(const QString &changedPath, bool isDirectory) {
    const QString absChanged = QFileInfo(changedPath).absoluteFilePath();
    bool bannerNeedsSync = false;

    for (int i = 0; i < stack->count(); ++i) {
        auto *ed = qobject_cast<EditorTab *>(stack->widget(i));
        if (!ed || ed->filePath.isEmpty()) continue;

        const QFileInfo fi(ed->filePath);
        const QString absFile = fi.absoluteFilePath();
        const QString absDir = fi.absolutePath();

        const bool matches = isDirectory ? (absDir == absChanged) : (absFile == absChanged);
        if (!matches) continue;

        if (fi.exists()) {
            if (!isDirectory || !fileWatcher->files().contains(absFile)) {
                if (fileWatcher->files().contains(absFile)) {
                    fileWatcher->removePath(absFile);
                }
                fileWatcher->addPath(absFile);
            }
        }

        if (selfSavingCounts.value(absFile, 0) > 0) {
            continue;
        }

        if (!fi.exists()) continue;

        QFile f(absFile);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        QTextStream in(&f);
        in.setEncoding(QStringConverter::Utf8);
        const QString diskContent = in.readAll();

        const bool modified = (diskContent != ed->savedText);
        if (modified && fileWatcher->files().contains(absFile)) {
            fileWatcher->removePath(absFile);
            fileWatcher->addPath(absFile);
        }
        if (ed->externallyModified != modified) {
            ed->externallyModified = modified;
            bannerNeedsSync = true;
        }
    }

    if (bannerNeedsSync) {
        updateExternalBanner();
    }
}

void LyteWindow::updateExternalBanner() {
    if (!externalBanner) return;
    auto *ed = currentEditor();
    externalBanner->setVisible(ed && ed->externallyModified);
}

} // namespace lyte
