#include "icons.hpp"
#include "markdown.hpp"
#include "theme.hpp"

#include <QDBusVariant>
#include <QFile>
#include <QFont>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest/QtTest>

class TestLyteCore : public QObject {
    Q_OBJECT

private slots:
    void markdown_renders_gfm_tables_tasklists_code_quotes_and_utf8() {
        const QString md = QStringLiteral(
            "# Heading\n\n"
            "Привет, мир! Inline `<script>alert(1)</script>` code.\n\n"
            "- [x] Done item\n"
            "- [ ] Todo item\n\n"
            "> Quoted wisdom\n\n"
            "| Col A | Col B |\n"
            "| --- | --- |\n"
            "| 1 | 2 |\n\n"
            "```cpp\n"
            "int x = 42;\n"
            "```\n");

        const lyte::ThemeColors dark = lyte::makeTheme(true);
        const lyte::ThemeColors light = lyte::makeTheme(false);

        const QString htmlDark = lyte::renderMarkdownToHtml(
            md, dark, 11, QStringLiteral("Test Sans"), QStringLiteral("Test Mono"));
        const QString htmlLight = lyte::renderMarkdownToHtml(
            md, light, 11, QStringLiteral("Test Sans"), QStringLiteral("Test Mono"));

        QVERIFY(htmlDark.contains(QStringLiteral("<table class=\"mdtable\"")));
        QVERIFY(htmlDark.contains(QStringLiteral("chk-on")));
        QVERIFY(htmlDark.contains(QStringLiteral("chk-off")));
        QVERIFY(htmlDark.contains(QStringLiteral("<pre><code")));
        QVERIFY(!htmlDark.contains(QStringLiteral("<table class=\"codeblock\"")));
        QVERIFY(htmlDark.contains(QStringLiteral("<blockquote>")));
        QVERIFY(!htmlDark.contains(QStringLiteral("<table class=\"quote\"")));
        QVERIFY(htmlDark.contains(QStringLiteral("Привет, мир!")));
        QVERIFY(htmlDark.contains(QStringLiteral("&lt;script&gt;alert(1)&lt;/script&gt;")));
        QVERIFY(!htmlDark.contains(QStringLiteral("<script>alert(1)</script>")));
        QVERIFY(htmlDark.contains(QStringLiteral("'Test Sans', sans-serif")));
        QVERIFY(htmlDark.contains(QStringLiteral("'Test Mono', monospace")));

        QVERIFY(htmlDark.contains(dark.bg));
        QVERIFY(htmlLight.contains(light.bg));
        QVERIFY(dark.bg != light.bg);
        QVERIFY(htmlDark != htmlLight);
    }

    void portal_runtime_and_preference_theme_helpers() {
        QCOMPARE(lyte::extractPortalColorScheme(QVariant::fromValue<uint>(1)), std::optional<bool>(true));
        QCOMPARE(lyte::extractPortalColorScheme(QVariant::fromValue<uint>(2)), std::optional<bool>(false));
        QCOMPARE(lyte::extractPortalColorScheme(QVariant::fromValue<uint>(0)), std::optional<bool>(std::nullopt));

        const QDBusVariant level1(QVariant::fromValue<uint>(1));
        QCOMPARE(lyte::extractPortalColorScheme(QVariant::fromValue(level1)), std::optional<bool>(true));

        const QDBusVariant level2(QVariant::fromValue(QDBusVariant(QVariant::fromValue<uint>(2))));
        QCOMPARE(lyte::extractPortalColorScheme(QVariant::fromValue(level2)), std::optional<bool>(false));

        QCOMPARE(lyte::extractPortalColorScheme(QVariant(QStringLiteral("not-a-uint"))),
                 std::optional<bool>(std::nullopt));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        auto writeFile = [&](const QString &name, const QString &text) -> QString {
            const QString p = dir.filePath(name);
            QFile f(p);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                return {};
            }
            f.write(text.toUtf8());
            f.close();
            return p;
        };

        const QString rtDark = writeFile(QStringLiteral("rt-dark"), QStringLiteral("dark\n"));
        const QString rtLight = writeFile(QStringLiteral("rt-light"), QStringLiteral("light"));
        const QString rtInvalid = writeFile(QStringLiteral("rt-invalid"), QStringLiteral("solarized"));
        QVERIFY(!rtDark.isEmpty());
        QVERIFY(!rtLight.isEmpty());
        QVERIFY(!rtInvalid.isEmpty());
        QCOMPARE(lyte::readRuntimeThemeMode(rtDark), std::optional<bool>(true));
        QCOMPARE(lyte::readRuntimeThemeMode(rtLight), std::optional<bool>(false));
        QCOMPARE(lyte::readRuntimeThemeMode(rtInvalid), std::optional<bool>(std::nullopt));
        QCOMPARE(lyte::readRuntimeThemeMode(dir.filePath(QStringLiteral("missing-rt"))),
                 std::optional<bool>(std::nullopt));

        const QString gtkDark = writeFile(
            QStringLiteral("gtk-dark.ini"),
            QStringLiteral("[Settings]\ngtk-application-prefer-dark-theme=true\n"));
        const QString gtkLight = writeFile(
            QStringLiteral("gtk-light.ini"),
            QStringLiteral("[Settings]\ngtk-application-prefer-dark-theme=false\n"));
        QVERIFY(!gtkDark.isEmpty());
        QVERIFY(!gtkLight.isEmpty());
        QCOMPARE(lyte::detectGtkDark(gtkDark), std::optional<bool>(true));
        QCOMPARE(lyte::detectGtkDark(gtkLight), std::optional<bool>(false));
        QCOMPARE(lyte::detectGtkDark(dir.filePath(QStringLiteral("missing-gtk.ini"))),
                 std::optional<bool>(std::nullopt));

        QCOMPARE(lyte::parseThemePreference(lyte::themePreferenceToString(lyte::ThemePreference::System)),
                 lyte::ThemePreference::System);
        QCOMPARE(lyte::parseThemePreference(lyte::themePreferenceToString(lyte::ThemePreference::Dark)),
                 lyte::ThemePreference::Dark);
        QCOMPARE(lyte::parseThemePreference(lyte::themePreferenceToString(lyte::ThemePreference::Light)),
                 lyte::ThemePreference::Light);
        QCOMPARE(lyte::parseThemePreference(QStringLiteral("unknown-mode")),
                 lyte::ThemePreference::System);
    }

    void font_resolver_returns_non_empty_regular_fonts() {
        QVERIFY(!lyte::resolveUiFontFamily().isEmpty());
        QVERIFY(!lyte::resolveMonoFontFamily().isEmpty());

        const QFont ui = lyte::makeUiFont(10);
        const QFont mono = lyte::makeMonoFont(11);
        QCOMPARE(ui.weight(), QFont::Normal);
        QCOMPARE(mono.weight(), QFont::Normal);
        QCOMPARE(ui.pointSize(), 10);
        QCOMPARE(mono.pointSize(), 11);
    }

    void lucide_icons_render_non_null_pixmaps() {
        const lyte::IconKind all[] = {
            lyte::IconKind::Eye,
            lyte::IconKind::Code,
            lyte::IconKind::Search,
            lyte::IconKind::Sun,
            lyte::IconKind::Moon,
            lyte::IconKind::ChevronUp,
            lyte::IconKind::ChevronDown,
            lyte::IconKind::Close,
            lyte::IconKind::RefreshCw,
        };
        for (const auto kind : all) {
            const QIcon icon = lyte::makeIcon(kind, QColor(QStringLiteral("#E4E4E7")), 15);
            QVERIFY(!icon.isNull());
            const QPixmap pm = icon.pixmap(15, 15);
            QVERIFY(!pm.isNull());
            QVERIFY(pm.width() >= 15);
            QVERIFY(pm.height() >= 15);
        }
    }
};

QTEST_MAIN(TestLyteCore)
#include "test_lyte_core.moc"
