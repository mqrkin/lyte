#include "theme.hpp"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPalette>
#include <QStringList>
#include <QStyleHints>

#include <unistd.h>

namespace lyte {

namespace {

QString pickFirstAvailableFont(const QStringList &candidates, QFontDatabase::SystemFont fallbackRole) {
    const QStringList installed = QFontDatabase::families();
    for (const QString &candidate : candidates) {
        for (const QString &family : installed) {
            if (family.compare(candidate, Qt::CaseInsensitive) == 0) {
                return family;
            }
        }
    }
    return QFontDatabase::systemFont(fallbackRole).family();
}

void applyRegularStyleIfAvailable(QFont &font, const QString &family) {
    if (!family.isEmpty() && QFontDatabase::styles(family).contains(QStringLiteral("Regular"))) {
        font.setStyleName(QStringLiteral("Regular"));
    }
}

} // namespace

ThemeColors makeTheme(bool dark) {
    if (dark) {
        return {
            true,
            QStringLiteral("#111113"), QStringLiteral("#18181B"), QStringLiteral("#141417"),
            QStringLiteral("#27272A"), QStringLiteral("#E4E4E7"), QStringLiteral("#8E8E98"),
            QStringLiteral("#60A5FA"), QStringLiteral("#19191E"), QStringLiteral("#111113"),
            QStringLiteral("#52525B"), QStringLiteral("#1C1C21"), QStringLiteral("#E2E8F0"),
            QStringLiteral("#1E1E24"), QStringLiteral("#17171C"), QStringLiteral("#3B82F6"),
            QStringLiteral("#232329"), QStringLiteral("#93C5FD"), QStringLiteral("#60A5FA"),
            QStringLiteral("#71717A")
        };
    }
    return {
        false,
        QStringLiteral("#FFFFFF"), QStringLiteral("#F4F4F6"), QStringLiteral("#ECECEF"),
        QStringLiteral("#E4E4E7"), QStringLiteral("#18181B"), QStringLiteral("#71717A"),
        QStringLiteral("#2563EB"), QStringLiteral("#F7F8FA"), QStringLiteral("#FFFFFF"),
        QStringLiteral("#B0B0B8"), QStringLiteral("#F4F4F6"), QStringLiteral("#1F2937"),
        QStringLiteral("#F3F4F6"), QStringLiteral("#F8FAFC"), QStringLiteral("#3B82F6"),
        QStringLiteral("#E6E6EB"), QStringLiteral("#1E3A8A"), QStringLiteral("#2563EB"),
        QStringLiteral("#9CA3AF")
    };
}

std::optional<bool> extractPortalColorScheme(const QVariant &raw) {
    QVariant v = raw;
    // Unwrap nested QDBusVariant (Read returns v(v(u)), ReadOne/SettingChanged return v(u)).
    for (int depth = 0; depth < 3 && v.userType() == qMetaTypeId<QDBusVariant>(); ++depth) {
        v = v.value<QDBusVariant>().variant();
    }
    bool ok = false;
    const uint scheme = v.toUInt(&ok);
    if (!ok) return std::nullopt;
    if (scheme == 1) return true;   // Prefer Dark
    if (scheme == 2) return false;  // Prefer Light
    return std::nullopt;
}

std::optional<bool> detectPortalDark() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return std::nullopt;

    auto callMethod = [&](const QString &method) -> QDBusMessage {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.portal.Desktop"),
            QStringLiteral("/org/freedesktop/portal/desktop"),
            QStringLiteral("org.freedesktop.portal.Settings"),
            method);
        msg << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("color-scheme");
        return bus.call(msg, QDBus::Block, 200);
    };

    QDBusMessage reply = callMethod(QStringLiteral("ReadOne"));
    if (reply.type() == QDBusMessage::ErrorMessage) {
        reply = callMethod(QStringLiteral("Read"));
    }
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        return std::nullopt;
    }
    return extractPortalColorScheme(reply.arguments().constFirst());
}

QString runtimeThemeModePath() {
    QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (dir.isEmpty()) {
        dir = QStringLiteral("/run/user/%1").arg(static_cast<qulonglong>(geteuid()));
    }
    return dir + QStringLiteral("/theme-mode");
}

std::optional<bool> readRuntimeThemeMode(const QString &overridePath) {
    const QString path = overridePath.isEmpty() ? runtimeThemeModePath() : overridePath;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return std::nullopt;
    const QString mode = QString::fromUtf8(f.readAll()).trimmed().toLower();
    if (mode == QStringLiteral("dark")) return true;
    if (mode == QStringLiteral("light")) return false;
    return std::nullopt;
}

std::optional<bool> detectGtkDark(const QString &overridePath) {
    const QString path = overridePath.isEmpty()
        ? (QDir::homePath() + QStringLiteral("/.config/gtk-4.0/settings.ini"))
        : overridePath;
    QFile gtk(path);
    if (!gtk.open(QIODevice::ReadOnly | QIODevice::Text)) return std::nullopt;
    const QString content = QString::fromUtf8(gtk.readAll());
    if (content.contains(QStringLiteral("gtk-application-prefer-dark-theme=true"), Qt::CaseInsensitive)) {
        return true;
    }
    if (content.contains(QStringLiteral("gtk-application-prefer-dark-theme=false"), Qt::CaseInsensitive)) {
        return false;
    }
    return std::nullopt;
}

bool isQt6ctPlatformTheme() {
    return qEnvironmentVariable("QT_QPA_PLATFORMTHEME")
        .contains(QStringLiteral("qt6ct"), Qt::CaseInsensitive);
}

bool detectSystemDark() {
    if (auto dark = detectPortalDark()) return *dark;
    if (auto dark = readRuntimeThemeMode()) return *dark;
    if (auto dark = detectGtkDark()) return *dark;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (!isQt6ctPlatformTheme()) {
        if (auto *hints = QGuiApplication::styleHints()) {
            const auto scheme = hints->colorScheme();
            if (scheme == Qt::ColorScheme::Dark) return true;
            if (scheme == Qt::ColorScheme::Light) return false;
        }
    }
#endif
    if (QApplication::instance()) {
        return QApplication::palette().color(QPalette::Window).lightness() < 128;
    }
    return false;
}

QString themePreferenceToString(ThemePreference pref) {
    switch (pref) {
    case ThemePreference::Dark:
        return QStringLiteral("dark");
    case ThemePreference::Light:
        return QStringLiteral("light");
    case ThemePreference::System:
    default:
        return QStringLiteral("system");
    }
}

ThemePreference parseThemePreference(const QString &value) {
    const QString normalized = value.trimmed().toLower();
    if (normalized == QStringLiteral("dark")) return ThemePreference::Dark;
    if (normalized == QStringLiteral("light")) return ThemePreference::Light;
    return ThemePreference::System;
}

QString resolveUiFontFamily() {
    static const QStringList candidates = {
        QStringLiteral("Liberation Sans"),
        QStringLiteral("Inter"),
        QStringLiteral("Noto Sans"),
        QStringLiteral("DejaVu Sans")
    };
    return pickFirstAvailableFont(candidates, QFontDatabase::GeneralFont);
}

QString resolveMonoFontFamily() {
    static const QStringList candidates = {
        QStringLiteral("Adwaita Mono"),
        QStringLiteral("JetBrains Mono"),
        QStringLiteral("DejaVu Sans Mono"),
        QStringLiteral("Liberation Mono")
    };
    return pickFirstAvailableFont(candidates, QFontDatabase::FixedFont);
}

QFont makeUiFont(int pt) {
    const QString family = resolveUiFontFamily();
    QFont font(family, pt, QFont::Normal);
    font.setStyleHint(QFont::SansSerif);
    applyRegularStyleIfAvailable(font, family);
    return font;
}

QFont makeMonoFont(int pt) {
    const QString family = resolveMonoFontFamily();
    QFont font(family, pt, QFont::Normal);
    font.setStyleHint(QFont::Monospace);
    applyRegularStyleIfAvailable(font, family);
    return font;
}

} // namespace lyte
