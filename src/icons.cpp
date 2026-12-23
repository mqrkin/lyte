#include "icons.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QRectF>

namespace lyte {

namespace {

QPixmap renderIconPixmap(IconKind kind, const QColor &color, int sizePx) {
    const int px = qMax(10, sizePx);
    QPixmap pm(px * 2, px * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal scale = static_cast<qreal>(px) / 24.0;
    p.scale(scale, scale);

    QPen pen(color, 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (kind) {
    case IconKind::Eye: {
        QPainterPath eye;
        eye.moveTo(2.0, 12.0);
        eye.cubicTo(5.2, 6.2, 8.8, 5.0, 12.0, 5.0);
        eye.cubicTo(15.2, 5.0, 18.8, 6.2, 22.0, 12.0);
        eye.cubicTo(18.8, 17.8, 15.2, 19.0, 12.0, 19.0);
        eye.cubicTo(8.8, 19.0, 5.2, 17.8, 2.0, 12.0);
        eye.closeSubpath();
        p.drawPath(eye);
        p.drawEllipse(QPointF(12.0, 12.0), 3.0, 3.0);
        break;
    }
    case IconKind::Code: {
        QPainterPath left;
        left.moveTo(8.0, 7.0);
        left.lineTo(2.5, 12.0);
        left.lineTo(8.0, 17.0);
        p.drawPath(left);

        QPainterPath right;
        right.moveTo(16.0, 7.0);
        right.lineTo(21.5, 12.0);
        right.lineTo(16.0, 17.0);
        p.drawPath(right);

        p.drawLine(QPointF(14.0, 5.0), QPointF(10.0, 19.0));
        break;
    }
    case IconKind::Search: {
        p.drawEllipse(QPointF(10.8, 10.8), 6.8, 6.8);
        p.drawLine(QPointF(20.5, 20.5), QPointF(15.8, 15.8));
        break;
    }
    case IconKind::Sun: {
        p.drawEllipse(QPointF(12.0, 12.0), 4.0, 4.0);
        p.drawLine(QPointF(12.0, 2.5), QPointF(12.0, 4.5));
        p.drawLine(QPointF(12.0, 19.5), QPointF(12.0, 21.5));
        p.drawLine(QPointF(2.5, 12.0), QPointF(4.5, 12.0));
        p.drawLine(QPointF(19.5, 12.0), QPointF(21.5, 12.0));
        p.drawLine(QPointF(5.3, 5.3), QPointF(6.7, 6.7));
        p.drawLine(QPointF(17.3, 17.3), QPointF(18.7, 18.7));
        p.drawLine(QPointF(18.7, 5.3), QPointF(17.3, 6.7));
        p.drawLine(QPointF(6.7, 17.3), QPointF(5.3, 18.7));
        break;
    }
    case IconKind::Moon: {
        QPainterPath moon;
        moon.moveTo(20.6, 13.8);
        moon.cubicTo(19.6, 18.0, 15.8, 21.0, 11.4, 20.8);
        moon.cubicTo(6.3, 20.6, 2.5, 16.3, 3.0, 11.2);
        moon.cubicTo(3.4, 7.2, 6.4, 4.0, 10.3, 3.2);
        moon.cubicTo(8.3, 6.8, 9.6, 11.4, 13.2, 13.4);
        moon.cubicTo(15.5, 14.7, 18.3, 14.8, 20.6, 13.8);
        moon.closeSubpath();
        p.drawPath(moon);
        break;
    }
    case IconKind::ChevronUp: {
        QPainterPath chev;
        chev.moveTo(6.0, 15.0);
        chev.lineTo(12.0, 9.0);
        chev.lineTo(18.0, 15.0);
        p.drawPath(chev);
        break;
    }
    case IconKind::ChevronDown: {
        QPainterPath chev;
        chev.moveTo(6.0, 9.0);
        chev.lineTo(12.0, 15.0);
        chev.lineTo(18.0, 9.0);
        p.drawPath(chev);
        break;
    }
    case IconKind::ChevronLeft: {
        QPainterPath chev;
        chev.moveTo(15.0, 6.0);
        chev.lineTo(9.0, 12.0);
        chev.lineTo(15.0, 18.0);
        p.drawPath(chev);
        break;
    }
    case IconKind::ChevronRight: {
        QPainterPath chev;
        chev.moveTo(9.0, 6.0);
        chev.lineTo(15.0, 12.0);
        chev.lineTo(9.0, 18.0);
        p.drawPath(chev);
        break;
    }
    case IconKind::Plus: {
        p.drawLine(QPointF(12.0, 5.0), QPointF(12.0, 19.0));
        p.drawLine(QPointF(5.0, 12.0), QPointF(19.0, 12.0));
        break;
    }
    case IconKind::Close: {
        p.drawLine(QPointF(6.5, 6.5), QPointF(17.5, 17.5));
        p.drawLine(QPointF(17.5, 6.5), QPointF(6.5, 17.5));
        break;
    }
    case IconKind::RefreshCw: {
        QPainterPath arc;
        arc.arcMoveTo(QRectF(4.0, 4.0, 16.0, 16.0), 40.0);
        arc.arcTo(QRectF(4.0, 4.0, 16.0, 16.0), 40.0, 290.0);
        p.drawPath(arc);

        QPainterPath head;
        head.moveTo(16.0, 4.5);
        head.lineTo(20.0, 6.5);
        head.lineTo(18.2, 10.5);
        p.drawPath(head);
        break;
    }
    }

    p.end();
    return pm;
}

} // namespace

// Renders minimalist Lucide-style 24x24 stroke icons at 2x HiDPI with zero external SVG deps.
QIcon makeIcon(IconKind kind, const QColor &color, int sizePx) {
    QIcon icon;
    icon.addPixmap(renderIconPixmap(kind, color, sizePx), QIcon::Normal, QIcon::Off);
    return icon;
}

QIcon makeHoverIcon(IconKind kind, const QColor &normalColor, const QColor &hoverColor, int sizePx) {
    QIcon icon;
    icon.addPixmap(renderIconPixmap(kind, normalColor, sizePx), QIcon::Normal, QIcon::Off);
    icon.addPixmap(renderIconPixmap(kind, hoverColor, sizePx), QIcon::Active, QIcon::Off);
    QColor disabledColor = normalColor;
    disabledColor.setAlphaF(0.35);
    icon.addPixmap(renderIconPixmap(kind, disabledColor, sizePx), QIcon::Disabled, QIcon::Off);
    return icon;
}

} // namespace lyte
