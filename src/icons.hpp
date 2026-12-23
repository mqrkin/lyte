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
    Close,
    RefreshCw,
};

QIcon makeIcon(IconKind kind, const QColor &color, int sizePx = 15);

} // namespace lyte
