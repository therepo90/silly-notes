#include "ui/AppIcon.h"

#include "ui/Theme.h"

#include <QBuffer>
#include <QDataStream>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

namespace {

// A handwritten face where the system has one (Windows: Segoe Script, macOS: Snell Roundhand); the bold italic
// fallback keeps the slanted look anywhere else.
QFont lettering(qreal pixelSize) {
    QFont font;
    font.setFamilies({QStringLiteral("Segoe Script"), QStringLiteral("Snell Roundhand"),
                      QStringLiteral("Brush Script MT")});
    font.setPixelSize(qMax(1, qRound(pixelSize)));
    font.setBold(true);
    font.setItalic(true);
    return font;
}

} // namespace

QImage AppIcon::image(int size) {
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    const qreal s = size / 64.0;

    // A note sheet: rounded square, yellow header strip, a few ruled lines.
    const QRectF sheet(4 * s, 4 * s, 56 * s, 56 * s);
    QPainterPath shape;
    shape.addRoundedRect(sheet, 13 * s, 13 * s);
    painter.fillPath(shape, Qt::white);
    painter.save();
    painter.setClipPath(shape);
    painter.fillRect(QRectF(sheet.left(), sheet.top(), sheet.width(), 12 * s), Theme::kAccent);
    painter.setPen(QPen(QColor(0xE2, 0xE2, 0xE6), 1.4 * s));
    for (int line = 0; line < 4; ++line) {
        const qreal y = (25 + line * 9) * s;
        painter.drawLine(QPointF(10 * s, y), QPointF(54 * s, y));
    }
    painter.restore();
    painter.setPen(QPen(QColor(0xCF, 0xCF, 0xD4), 1.0 * s));
    painter.drawPath(shape);

    // "silly", written across the sheet at a slant.
    painter.save();
    painter.translate(32 * s, 38 * s);
    painter.rotate(-20);
    const QFont font = lettering(21 * s);
    painter.setFont(font);
    painter.setPen(Theme::kText);
    const QString word = QStringLiteral("silly");
    const QRectF bounds = QFontMetricsF(font).boundingRect(word);
    painter.drawText(QPointF(-bounds.width() / 2, bounds.height() / 2 - QFontMetricsF(font).descent()), word);
    painter.restore();
    return image;
}

QIcon AppIcon::icon() {
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
        icon.addPixmap(QPixmap::fromImage(image(size)));
    }
    return icon;
}

QByteArray AppIcon::icoData(const QList<int>& sizes) {
    QList<QByteArray> pngs;
    for (const int size : sizes) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image(size).save(&buffer, "PNG");
        pngs.append(png);
    }
    // ICONDIR (6 bytes), one ICONDIRENTRY (16 bytes) per image, then the images; all little-endian.
    QByteArray ico;
    QDataStream out(&ico, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out << quint16(0) << quint16(1) << quint16(sizes.size());
    quint32 offset = 6 + 16 * static_cast<quint32>(sizes.size());
    for (qsizetype i = 0; i < sizes.size(); ++i) {
        const int size = sizes.at(i);
        const quint8 side = size >= 256 ? 0 : static_cast<quint8>(size); // 0 means 256
        out << side << side << quint8(0) << quint8(0) << quint16(1) << quint16(32)
            << quint32(pngs.at(i).size()) << offset;
        offset += static_cast<quint32>(pngs.at(i).size());
    }
    for (const QByteArray& png : std::as_const(pngs)) {
        out.writeRawData(png.constData(), static_cast<int>(png.size()));
    }
    return ico;
}
