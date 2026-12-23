#pragma once

#include <QFont>
#include <QString>
#include <QVariant>

#include <optional>

namespace lyte {

enum class ThemePreference {
    System,
    Dark,
    Light
};

struct ThemeColors {
    bool dark = false;
    QString bg;
    QString barBg;
    QString tabInactiveBg;
    QString border;
    QString fg;
    QString muted;
    QString accent;
    QString lineHighlight;
    QString gutterBg;
    QString gutterFg;
    QString codeBg;
    QString codeFg;
    QString tableHeaderBg;
    QString quoteBg;
    QString quoteBorder;
    QString hoverBg;
    QString headingFg;
    QString linkFg;
    QString mdMetaFg;
};

ThemeColors makeTheme(bool dark);

std::optional<bool> extractPortalColorScheme(const QVariant &raw);
std::optional<bool> detectPortalDark();

QString runtimeThemeModePath();
std::optional<bool> readRuntimeThemeMode(const QString &overridePath = {});
std::optional<bool> detectGtkDark(const QString &overridePath = {});

bool isQt6ctPlatformTheme();
bool detectSystemDark();

QString themePreferenceToString(ThemePreference pref);
ThemePreference parseThemePreference(const QString &value);

QString resolveUiFontFamily();
QString resolveMonoFontFamily();
QFont makeUiFont(int pt = 10);
QFont makeMonoFont(int pt = 11);

} // namespace lyte
