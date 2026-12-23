#pragma once

#include "editor.hpp"
#include "theme.hpp"

#include <QHash>
#include <QMainWindow>
#include <QString>

class QCloseEvent;
class QDBusVariant;
class QDragEnterEvent;
class QDropEvent;
class QEvent;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QWidget;

namespace lyte {

class LyteWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit LyteWindow(QWidget *parent = nullptr);

    void setDarkMode(bool dark, bool persist = false);
    void toggleTheme();

    EditorTab *newEditorTab(const QString &path = QString());
    bool openFile(const QString &path);
    void openOrTogglePreviewTab();

    bool saveCurrent(bool saveAs = false);
    bool saveEditorToPath(EditorTab *ed, const QString &path, QString *errOut = nullptr);

    int tabCount() const;
    EditorTab *currentEditor() const;
    PreviewTab *currentPreview() const;
    bool isDarkMode() const;
    int fontSizePt() const;

    void closeTabAt(int idx);
    void openFindBar(bool withReplace = false);
    void setFindText(const QString &text);
    void setReplaceText(const QString &text);
    void triggerFindNext(bool backwards = false);
    void triggerReplaceAll();
    void adjustZoom(int delta);
    void setSuppressDialogsForTesting(bool suppress);

    bool isExternalBannerVisible() const;
    bool reloadCurrentFromDisk();
    void dismissExternalBanner();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;

private slots:
    void onPortalSettingChanged(const QString &ns, const QString &key, const QDBusVariant &value);

private:
    static QPushButton *makeBarBtn(const QString &text, QWidget *parent);

    void attachTabCloseButton(int idx, QWidget *tabWidget);
    void styleCloseBtn(QPushButton *btn) const;

    void setupShortcuts();
    void openFileDialog();
    void toggleLineNumbers();
    void closeTab(int idx);
    void wrapSelection(const QString &left, const QString &right);
    QString currentDir() const;
    bool saveEditor(EditorTab *ed, bool saveAs);
    bool maybeSave(EditorTab *ed);

    void openFind(bool withReplace);
    void closeFind();
    void findNext(bool backwards);
    void updateFindStatus();
    void replaceCurrent();
    void replaceAll();
    void setZoom(int pt);

    void setupSystemThemeSync();
    void applySystemDark(bool dark);
    void applyTheme();
    void updateIcons();
    void styleTabScrollButtons();

    void updateTabTitle(EditorTab *ed);
    void updateWindowTitle();
    void updateStatus();
    void syncFileWatcher();
    void handleExternalPathEvent(const QString &changedPath, bool isDirectory);
    void updateExternalBanner();

    ThemeColors theme;
    ThemePreference themePref = ThemePreference::System;
    bool cliThemeOverride = false;
    QString uiFontFamily;
    QString monoFontFamily;
    int fontPt = 11;
    bool showLineNumbers = true;
    bool suppressDialogs = false;

    QWidget *headerBar = nullptr;
    QTabBar *tabBar = nullptr;
    QStackedWidget *stack = nullptr;
    QWidget *cornerBar = nullptr;
    QPushButton *btnNewTab = nullptr;
    QPushButton *btnPreview = nullptr;
    QPushButton *btnSearch = nullptr;
    QPushButton *btnTheme = nullptr;

    QWidget *findBar = nullptr;
    QLineEdit *findInput = nullptr;
    QLabel *findStatusLabel = nullptr;
    QLineEdit *replaceInput = nullptr;
    QPushButton *btnFindPrev = nullptr;
    QPushButton *btnFindNext = nullptr;
    QPushButton *btnReplace = nullptr;
    QPushButton *btnReplaceAll = nullptr;
    QPushButton *btnFindClose = nullptr;

    QWidget *statusBarWidget = nullptr;
    QLabel *stLeft = nullptr;
    QLabel *stRight = nullptr;

    QWidget *externalBanner = nullptr;
    QLabel *externalBannerLabel = nullptr;
    QPushButton *btnExternalReload = nullptr;
    QPushButton *btnExternalDismiss = nullptr;

    QFileSystemWatcher *fileWatcher = nullptr;
    QHash<QString, int> selfSavingCounts;
    QFileSystemWatcher *runtimeWatcher = nullptr;
    QFileSystemWatcher *gtkWatcher = nullptr;
    bool applyingTheme = false;
};

} // namespace lyte
