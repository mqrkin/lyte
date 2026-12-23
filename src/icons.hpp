#pragma once

#include <QColor>
#include <QIcon>

namespace lyte {

enum class IconKind {
    Eye,
    Code,
    Search,
    Sun,
    Moon,
    ChevronUp,
    ChevronDown,
    ChevronLeft,
    ChevronRight,
    Plus,
    Close,
    RefreshCw,
};

QIcon makeIcon(IconKind kind, const QColor &color, int sizePx = 15);
QIcon makeHoverIcon(IconKind kind, const QColor &normalColor, const QColor &hoverColor, int sizePx = 15);

} // namespace lyte
