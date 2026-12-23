#include "editor.hpp"
#include "window.hpp"

#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QSaveFile>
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
};

QTEST_MAIN(TestLyteWindow)
#include "test_lyte_window.moc"
