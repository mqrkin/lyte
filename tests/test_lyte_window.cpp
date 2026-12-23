#include "editor.hpp"
#include "window.hpp"

#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QSettings>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest/QtTest>

#include <memory>

namespace {

bool atomicWriteUtf8(const QString &path, const QString &text) {
    QSaveFile sf(path);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    const QByteArray bytes = text.toUtf8();
    if (sf.write(bytes) != bytes.size()) {
        sf.cancelWriting();
        return false;
    }
    return sf.commit();
}

QString readUtf8(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(f.readAll());
}

} // namespace

class TestLyteWindow : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> configDir;
    QByteArray prevXdgConfig;
    bool hadXdgConfig = false;

private slots:
    void init() {
        hadXdgConfig = qEnvironmentVariableIsSet("XDG_CONFIG_HOME");
        prevXdgConfig = qgetenv("XDG_CONFIG_HOME");
        configDir = std::make_unique<QTemporaryDir>();
        QVERIFY(configDir->isValid());
        qputenv("XDG_CONFIG_HOME", configDir->path().toUtf8());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, configDir->path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, configDir->path());
    }

    void cleanup() {
        if (hadXdgConfig) {
            qputenv("XDG_CONFIG_HOME", prevXdgConfig);
        } else {
            qunsetenv("XDG_CONFIG_HOME");
        }
        configDir.reset();
    }

    void open_edit_atomic_save_and_readonly_error_path() {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const QString filePath = work.filePath(QStringLiteral("note.md"));
        QVERIFY(atomicWriteUtf8(filePath, QStringLiteral("# Initial\n")));

        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        QVERIFY(w.openFile(filePath));

        lyte::EditorTab *ed = w.currentEditor();
        QVERIFY(ed != nullptr);
        QVERIFY(!ed->hasUnsavedChanges());
        QCOMPARE(ed->toPlainText(), QStringLiteral("# Initial\n"));

        ed->setPlainText(QStringLiteral("# Updated\nПривет!\n"));
        QVERIFY(ed->hasUnsavedChanges());

        QString err;
        QVERIFY(w.saveEditorToPath(ed, filePath, &err));
        QVERIFY(err.isEmpty());
        QVERIFY(!ed->hasUnsavedChanges());
        QCOMPARE(readUtf8(filePath), QStringLiteral("# Updated\nПривет!\n"));

        // Negative path: unwritable non-existent directory must fail and leave existing file intact.
        QString badErr;
        QVERIFY(!w.saveEditorToPath(ed, QStringLiteral("/nonexistent_lyte_dir_xyz/file.md"), &badErr));
        QVERIFY(!badErr.isEmpty());
        QCOMPARE(readUtf8(filePath), QStringLiteral("# Updated\nПривет!\n"));
    }

    void preview_tab_toggle_refresh_and_cascade_close() {
        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        lyte::EditorTab *ed = w.newEditorTab();
        QVERIFY(ed != nullptr);
        ed->setPlainText(QStringLiteral("# First Heading\n"));
        QCOMPARE(w.tabCount(), 1);

        w.openOrTogglePreviewTab();
        QCOMPARE(w.tabCount(), 2);
        lyte::PreviewTab *prev = w.currentPreview();
        QVERIFY(prev != nullptr);
        QVERIFY(prev->toHtml().contains(QStringLiteral("First Heading")));

        // Second toggle jumps back to source editor.
        w.openOrTogglePreviewTab();
        QCOMPARE(w.currentEditor(), ed);
        QCOMPARE(w.tabCount(), 2);

        // Editing refreshes preview HTML when switched back.
        ed->setPlainText(QStringLiteral("# Second Heading\n"));
        w.openOrTogglePreviewTab();
        QCOMPARE(w.currentPreview(), prev);
        QVERIFY(prev->toHtml().contains(QStringLiteral("Second Heading")));

        // Closing editor tab cascades and closes its linked preview tab too.
        w.closeTabAt(0);
        QCOMPARE(w.tabCount(), 0);
    }

    void find_replace_and_zoom_clamping() {
        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        lyte::EditorTab *ed = w.newEditorTab();
        ed->setPlainText(QStringLiteral("alpha beta alpha gamma"));

        w.openFindBar(true);
        w.setFindText(QStringLiteral("alpha"));
        w.setReplaceText(QStringLiteral("omega"));
        w.triggerReplaceAll();
        QCOMPARE(ed->toPlainText(), QStringLiteral("omega beta omega gamma"));

        w.adjustZoom(50);
        QCOMPARE(w.fontSizePt(), 24);
        w.adjustZoom(-50);
        QCOMPARE(w.fontSizePt(), 8);
    }

    void self_save_suppressed_and_double_external_atomic_rename_triggers_reload() {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const QString filePath = work.filePath(QStringLiteral("watched.md"));
        QVERIFY(atomicWriteUtf8(filePath, QStringLiteral("v0\n")));

        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        w.show();
        QVERIFY(w.openFile(filePath));
        lyte::EditorTab *ed = w.currentEditor();
        QVERIFY(ed != nullptr);

        // Self-save via QSaveFile must NOT trigger the external modification banner.
        ed->setPlainText(QStringLiteral("self-saved v1\n"));
        QString err;
        QVERIFY(w.saveEditorToPath(ed, filePath, &err));
        QTest::qWait(250);
        QVERIFY(!w.isExternalBannerVisible());

        // External atomic save #1 (rename(2) inode replacement).
        QVERIFY(atomicWriteUtf8(filePath, QStringLiteral("external v2\n")));
        QTRY_VERIFY_WITH_TIMEOUT(w.isExternalBannerVisible(), 2000);

        QVERIFY(w.reloadCurrentFromDisk());
        QCOMPARE(ed->toPlainText(), QStringLiteral("external v2\n"));
        QVERIFY(!ed->hasUnsavedChanges());
        QVERIFY(!w.isExternalBannerVisible());

        // External atomic save #2 proves post-rename inotify re-watch stays alive.
        QVERIFY(atomicWriteUtf8(filePath, QStringLiteral("external v3\n")));
        QTRY_VERIFY_WITH_TIMEOUT(w.isExternalBannerVisible(), 2000);

        w.dismissExternalBanner();
        QVERIFY(!w.isExternalBannerVisible());
    }

    void theme_toggle_persists_across_window_instances() {
        bool targetDark = false;
        {
            lyte::LyteWindow w1;
            w1.setSuppressDialogsForTesting(true);
            const bool initial = w1.isDarkMode();
            w1.toggleTheme();
            targetDark = !initial;
            QCOMPARE(w1.isDarkMode(), targetDark);
        }

        {
            lyte::LyteWindow w2;
            w2.setSuppressDialogsForTesting(true);
            QCOMPARE(w2.isDarkMode(), targetDark);
            w2.toggleTheme();
            QCOMPARE(w2.isDarkMode(), !targetDark);
        }

        {
            lyte::LyteWindow w3;
            w3.setSuppressDialogsForTesting(true);
            QCOMPARE(w3.isDarkMode(), !targetDark);
        }
    }

    void tab_scrollers_and_find_status_render_cleanly_with_six_long_tabs() {
        QTemporaryDir work;
        QVERIFY(work.isValid());

        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        w.resize(860, 560);
        w.show();

        const QStringList names = {
            QStringLiteral("2026-12-23-architecture-notes-long-title.md"),
            QStringLiteral("2026-12-23-design-review-checklist-text.md"),
            QStringLiteral("pipewire-routing-and-latency-benchmarks.md"),
            QStringLiteral("wayland-protocols-xdg-portal-theme-sync.md"),
            QStringLiteral("qt6-lucide-vector-icons-design-spec.md"),
            QStringLiteral("release-checklist-ubuntu-fedora-arch.md"),
        };
        for (const QString &name : names) {
            const QString p = work.filePath(name);
            QVERIFY(atomicWriteUtf8(
                p,
                QStringLiteral("# %1\n\nLyte native C++20/Qt6 editor.\nLyte matches count test.\nLyte third line.\n")
                    .arg(name)));
            QVERIFY(w.openFile(p));
        }

        auto *bar = w.findChild<QTabBar *>();
        QVERIFY(bar != nullptr);
        QCOMPARE(bar->elideMode(), Qt::ElideMiddle);
        const auto scrollers = bar->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(scrollers.size() >= 2);
        for (QToolButton *tb : scrollers) {
            QVERIFY(tb->property("lyteStyledScroller").toBool());
            QVERIFY(!tb->property("lyteScrollDir").toString().isEmpty());
        }

        w.openFindBar(false);
        w.setFindText(QStringLiteral("Lyte"));
        w.triggerFindNext(false);
        auto *statusLbl = w.findChild<QLabel *>(QStringLiteral("findStatusLabel"));
        QVERIFY(statusLbl != nullptr);
        QCOMPARE(statusLbl->text(), QStringLiteral("1 / 3"));

        w.setFindText(QStringLiteral("definitely_no_such_token_xyz"));
        QCOMPARE(statusLbl->text(), QStringLiteral("No results"));

        const QString shotDir = qEnvironmentVariable("LYTE_SHOT_6TABS_DIR");
        if (!shotDir.isEmpty()) {
            QDir().mkpath(shotDir);
            w.setFindText(QStringLiteral("Lyte"));
            w.triggerFindNext(false);

            w.setDarkMode(false, false);
            QCoreApplication::processEvents();
            QVERIFY(w.grab().save(shotDir + QStringLiteral("/six-tabs-light.png")));

            w.setDarkMode(true, false);
            QCoreApplication::processEvents();
            QVERIFY(w.grab().save(shotDir + QStringLiteral("/six-tabs-dark.png")));
        }
    }

    void real_user_drag_select_across_codeblock_clickable_links_and_live_find_refresh() {
        QTemporaryDir work;
        QVERIFY(work.isValid());

        const QString docPath = work.filePath(QStringLiteral("real-doc.md"));
        const QString secondPath = work.filePath(QStringLiteral("second.md"));
        const QString docContent = QStringLiteral(
            "# Real Document\n\n"
            "> Note: read this carefully.\n\n"
            "## Links & Code\n\n"
            "- Repo: [github.com/mqrkin/voxlink](https://github.com/mqrkin/voxlink)\n\n"
            "```text\n"
            "Line one inside code block\n"
            "Line two inside code block\n"
            "Line three inside code block\n"
            "```\n\n"
            "Alpha beta Alpha gamma Alpha.\n"
        );
        QVERIFY(atomicWriteUtf8(docPath, docContent));
        QVERIFY(atomicWriteUtf8(secondPath, QStringLiteral("Only one Alpha here.\n")));

        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        w.resize(860, 640);
        w.show();
        QVERIFY(w.openFile(docPath));
        QVERIFY(w.openFile(secondPath));

        // 1. Verify live Find counter refreshes on edit, tab switch, and unselected caret.
        w.openFindBar(false);
        w.setFindText(QStringLiteral("Alpha"));
        auto *statusLbl = w.findChild<QLabel *>(QStringLiteral("findStatusLabel"));
        QVERIFY(statusLbl != nullptr);
        QCOMPARE(statusLbl->text(), QStringLiteral("1 found"));

        // Place unselected caret right at "Alpha" start -> must stay "1 found", NOT "1 / 1".
        auto *ed2 = w.currentEditor();
        QVERIFY(ed2 != nullptr);
        QTextCursor c = ed2->textCursor();
        c.setPosition(ed2->toPlainText().indexOf(QStringLiteral("Alpha")));
        ed2->setTextCursor(c);
        w.setFindText(QStringLiteral("Alpha"));
        QCOMPARE(statusLbl->text(), QStringLiteral("1 found"));

        // Switch back to Tab 0 -> Find counter must refresh from 1 to 3 automatically!
        auto *bar = w.findChild<QTabBar *>();
        QVERIFY(bar != nullptr);
        bar->setCurrentIndex(0);
        QCoreApplication::processEvents();
        QCOMPARE(statusLbl->text(), QStringLiteral("3 found"));

        // Edit Tab 0 -> Find counter must refresh live to 4 found!
        auto *ed1 = w.currentEditor();
        QVERIFY(ed1 != nullptr);
        ed1->appendPlainText(QStringLiteral("Fourth Alpha\n"));
        QCOMPARE(statusLbl->text(), QStringLiteral("4 found"));

        // 2. Open PreviewTab and test REAL mouse drag-selection across heading/list -> <pre> code block.
        w.openOrTogglePreviewTab();
        auto *preview = w.currentPreview();
        QVERIFY(preview != nullptr);
        QVERIFY(preview->openExternalLinks());
        QCoreApplication::processEvents();

        // Find exact viewport coordinates of the link and of text inside <pre>.
        QTextCursor linkCur = preview->document()->find(QStringLiteral("github.com/mqrkin/voxlink"));
        QVERIFY(!linkCur.isNull());
        QTextCursor linkMid = linkCur;
        linkMid.setPosition(linkCur.selectionStart() + 4);
        const QPoint linkPt = preview->cursorRect(linkMid).center();
        QCOMPARE(preview->anchorAt(linkPt), QStringLiteral("https://github.com/mqrkin/voxlink"));

        QTextCursor headCur = preview->document()->find(QStringLiteral("Links & Code"));
        QTextCursor codeCur = preview->document()->find(QStringLiteral("Line two inside code block"));
        QVERIFY(!headCur.isNull());
        QVERIFY(!codeCur.isNull());
        QTextCursor startC = headCur;
        startC.setPosition(headCur.selectionStart());
        QTextCursor endC = codeCur;
        endC.setPosition(codeCur.selectionStart() + 10);

        const QPoint pStart = preview->cursorRect(startC).center();
        const QPoint pEnd = preview->cursorRect(endC).center();
        QTest::mousePress(preview->viewport(), Qt::LeftButton, Qt::NoModifier, pStart);
        QTest::mouseMove(preview->viewport(), pEnd);
        QTest::mouseRelease(preview->viewport(), Qt::LeftButton, Qt::NoModifier, pEnd);
        QCoreApplication::processEvents();

        const QString dragged = preview->textCursor().selectedText();
        QVERIFY2(dragged.contains(QStringLiteral("Links & Code")),
                 qPrintable(QStringLiteral("selection lost heading before <pre>: ") + dragged));
        QVERIFY2(dragged.contains(QStringLiteral("Line one inside code block")),
                 qPrintable(QStringLiteral("selection failed to enter <pre>: ") + dragged));
        QVERIFY2(!dragged.contains(QStringLiteral("Line three inside code block")),
                 qPrintable(QStringLiteral("selection snapped to whole block instead of partial: ") + dragged));

        // 3. Find works directly INSIDE PreviewTab without switching away from Preview.
        w.openFindBar(false);
        QVERIFY(w.currentPreview() != nullptr);
        w.setFindText(QStringLiteral("Alpha"));
        w.triggerFindNext(false);
        QCOMPARE(statusLbl->text(), QStringLiteral("1 / 4"));
        w.triggerFindNext(false);
        QCOMPARE(statusLbl->text(), QStringLiteral("2 / 4"));

        // Replace mode cleanly switches back to source EditorTab.
        w.openFindBar(true);
        QVERIFY(w.currentEditor() != nullptr);

        // Optional visual render of real multi-section launch-kit.md in Light + Dark.
        const QString realShotDir = qEnvironmentVariable("LYTE_REAL_DOC_SHOT_DIR");
        const QString launchKit = QStringLiteral("/home/mqq/Загрузки/launch-kit.md");
        if (!realShotDir.isEmpty() && QFile::exists(launchKit)) {
            QDir().mkpath(realShotDir);
            QVERIFY(w.openFile(launchKit));
            w.openOrTogglePreviewTab();
            w.setDarkMode(false, false);
            QCoreApplication::processEvents();
            QVERIFY(w.grab().save(realShotDir + QStringLiteral("/launch-kit-preview-light.png")));
            w.setDarkMode(true, false);
            QCoreApplication::processEvents();
            QVERIFY(w.grab().save(realShotDir + QStringLiteral("/launch-kit-preview-dark.png")));
        }
    }

    void full_real_user_interaction_matrix() {
        QTemporaryDir work;
        QVERIFY(work.isValid());

        lyte::LyteWindow w;
        w.setSuppressDialogsForTesting(true);
        w.resize(480, 360); // Test at exact minimum window size!
        w.show();

        // 1. Open 8 long-named files at min width 480px and click scroller buttons.
        for (int i = 0; i < 8; ++i) {
            const QString p = work.filePath(
                QStringLiteral("2026-12-24-very-long-filename-stress-test-document-%1.md").arg(i));
            QString body = QStringLiteral("# Doc %1\n\n> Quote block line\n\n").arg(i);
            for (int ln = 1; ln <= 80; ++ln) {
                body += QStringLiteral("Line %1 content token_%2\n").arg(ln).arg(i);
            }
            QVERIFY(atomicWriteUtf8(p, body));
            QVERIFY(w.openFile(p));
        }
        QCOMPARE(w.tabCount(), 8);

        auto *bar = w.findChild<QTabBar *>();
        QVERIFY(bar != nullptr);
        const auto scrollers = bar->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(scrollers.size() >= 2);
        for (QToolButton *tb : scrollers) {
            if (tb->isEnabled()) {
                tb->click();
                QCoreApplication::processEvents();
            }
        }

        // 2. Click '+' new tab button -> adds Untitled tab & focuses it.
        const auto headerBtns = w.findChildren<QPushButton *>(QStringLiteral("iconOnlyBtn"));
        QPushButton *plusBtn = nullptr;
        for (QPushButton *b : headerBtns) {
            if (b->toolTip().contains(QStringLiteral("New tab"))) {
                plusBtn = b;
                break;
            }
        }
        QVERIFY(plusBtn != nullptr);
        plusBtn->click();
        QCOMPARE(w.tabCount(), 9);
        QVERIFY(w.currentEditor() != nullptr);
        QCOMPARE(w.currentEditor()->displayName(), QStringLiteral("Untitled"));

        // 3. Typing + Tab inserts 2 spaces.
        auto *ed = w.currentEditor();
        QTest::keyClick(ed, Qt::Key_Tab);
        QCOMPARE(ed->toPlainText(), QStringLiteral("  "));

        // 4. Reorder tab 0 -> 2 and verify QStackedWidget stays synced with QTabBar.
        const QString tab0Title = bar->tabText(0);
        bar->moveTab(0, 2);
        bar->setCurrentIndex(2);
        QCoreApplication::processEvents();
        QCOMPARE(bar->tabText(2), tab0Title);
        QVERIFY(w.currentEditor() != nullptr);
        QVERIFY(w.currentEditor()->displayName().startsWith(QStringLiteral("2026-12-24-very-long")));

        // 5. Middle-click closes exact tab under cursor.
        const int countBefore = w.tabCount();
        const QPoint tabRectCenter = bar->tabRect(bar->currentIndex()).center();
        QTest::mouseRelease(bar, Qt::MiddleButton, Qt::NoModifier, tabRectCenter);
        QCOMPARE(w.tabCount(), countBefore - 1);

        // 6. Scroll 80-line editor + Preview scroll preservation across tab switch.
        bar->setCurrentIndex(0);
        QCoreApplication::processEvents();
        w.openOrTogglePreviewTab();
        auto *preview = w.currentPreview();
        QVERIFY(preview != nullptr);
        preview->verticalScrollBar()->setValue(200);
        const int savedScroll = preview->verticalScrollBar()->value();
        QVERIFY(savedScroll > 0);
        const int prevIdx = bar->currentIndex();
        bar->setCurrentIndex(0);
        QCoreApplication::processEvents();
        bar->setCurrentIndex(prevIdx);
        QCoreApplication::processEvents();
        QCOMPARE(preview->verticalScrollBar()->value(), savedScroll);
    }
};

QTEST_MAIN(TestLyteWindow)
#include "test_lyte_window.moc"
