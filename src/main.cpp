#include "theme.hpp"
#include "window.hpp"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTimer>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char *argv[]) {
    // Isolate lyte from qt6ct global QSS overrides while preserving native KDE/GNOME/LXQt platform themes.
    if (const char *pt = std::getenv("QT_QPA_PLATFORMTHEME")) {
        std::string value(pt);
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (value.find("qt6ct") != std::string::npos) {
            setenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal", 1);
        }
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("lyte"));
    QApplication::setApplicationVersion(QStringLiteral(LYTE_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("lyte"));
    app.setFont(lyte::makeUiFont(10));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Lightweight native text and Markdown editor."));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption darkOpt(
        QStringLiteral("dark"),
        QStringLiteral("Force dark theme for this session."));
    const QCommandLineOption lightOpt(
        QStringLiteral("light"),
        QStringLiteral("Force light theme for this session."));
    const QCommandLineOption previewOpt(
        QStringLiteral("preview"),
        QStringLiteral("Open initial file in Markdown preview tab."));
    const QCommandLineOption shotEditOpt(
        QStringLiteral("screenshot-edit"),
        QStringLiteral("Save an editor screenshot to <path> and exit."),
        QStringLiteral("path"));
    const QCommandLineOption shotPreviewOpt(
        QStringLiteral("screenshot-preview"),
        QStringLiteral("Save a Markdown preview screenshot to <path> and exit."),
        QStringLiteral("path"));

    parser.addOption(darkOpt);
    parser.addOption(lightOpt);
    parser.addOption(previewOpt);
    parser.addOption(shotEditOpt);
    parser.addOption(shotPreviewOpt);
    parser.addPositionalArgument(QStringLiteral("files"),
                                 QStringLiteral("Files to open."),
                                 QStringLiteral("[files...]"));

    parser.process(app);

    if (parser.isSet(darkOpt) && parser.isSet(lightOpt)) {
        std::fprintf(stderr, "lyte: --dark and --light cannot be combined\n");
        return 2;
    }

    lyte::LyteWindow w;
    if (parser.isSet(darkOpt)) {
        w.setDarkMode(true, false);
    } else if (parser.isSet(lightOpt)) {
        w.setDarkMode(false, false);
    }

    const QStringList files = parser.positionalArguments();
    if (files.isEmpty()) {
        w.newEditorTab();
    } else {
        for (const QString &f : files) {
            w.openFile(f);
        }
    }

    if (parser.isSet(previewOpt)) {
        w.openOrTogglePreviewTab();
    }
    w.show();

    const QString shotEdit = parser.value(shotEditOpt);
    const QString shotPreview = parser.value(shotPreviewOpt);
    if (!shotEdit.isEmpty() || !shotPreview.isEmpty()) {
        QTimer::singleShot(150, [&]() {
            int exitCode = 0;
            if (!shotEdit.isEmpty()) {
                app.processEvents();
                if (!w.grab().save(shotEdit)) {
                    std::fprintf(stderr, "lyte: failed to save editor screenshot to %s\n",
                                 qPrintable(shotEdit));
                    exitCode = 1;
                }
            }
            if (!shotPreview.isEmpty()) {
                if (!w.currentPreview()) {
                    w.openOrTogglePreviewTab();
                }
                app.processEvents();
                if (!w.grab().save(shotPreview)) {
                    std::fprintf(stderr, "lyte: failed to save preview screenshot to %s\n",
                                 qPrintable(shotPreview));
                    exitCode = 1;
                }
            }
            app.exit(exitCode);
        });
    }

    return app.exec();
}
