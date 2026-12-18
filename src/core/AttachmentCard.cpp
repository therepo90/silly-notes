#include "core/AttachmentCard.h"

#include <QFileInfo>
#include <QFontMetrics>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace {

constexpr int kRadius = 10;

void drawPlayButton(QPainter& painter, const QPointF& center) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 140));
    painter.drawEllipse(center, 30, 30);
    painter.setBrush(Qt::white);
    const QPolygonF triangle({center + QPointF(-9, -14), center + QPointF(-9, 14), center + QPointF(15, 0)});
    painter.drawPolygon(triangle);
}

} // namespace

QImage AttachmentCard::video(const QImage& frame, const QString& fileName, qreal pixelRatio) {
    QImage card = canvas(QSize(kVideoWidth, kVideoHeight), pixelRatio);
    const QRect area(0, 0, kVideoWidth, kVideoHeight); // logical pixels; the painter maps them to the device ratio
    QPainter painter(&card);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    QPainterPath clip;
    clip.addRoundedRect(QRectF(area), kRadius, kRadius);
    painter.setClipPath(clip);
    painter.fillRect(area, QColor(0x2B, 0x2B, 0x2E));
    if (!frame.isNull()) {
        // Fill the card, cropping what does not fit (like a video thumbnail in Notes), scaled once to the device
        // pixels so it stays sharp.
        QImage scaled = frame.scaled(card.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        scaled.setDevicePixelRatio(pixelRatio);
        const QSizeF logical = scaled.deviceIndependentSize();
        painter.drawImage(QPointF((area.width() - logical.width()) / 2, (area.height() - logical.height()) / 2), scaled);
    }
    drawPlayButton(painter, QPointF(area.width() / 2.0, area.height() / 2.0 - 10));

    const QRect bar(0, area.height() - 36, area.width(), 36);
    painter.fillRect(bar, QColor(0, 0, 0, 150));
    QFont font = painter.font();
    font.setPointSizeF(10);
    painter.setFont(font);
    painter.setPen(Qt::white);
    const QString name = QFontMetrics(font).elidedText(fileName, Qt::ElideMiddle, bar.width() - 24);
    painter.drawText(bar.adjusted(12, 0, -12, 0), Qt::AlignVCenter | Qt::AlignLeft, name);
    return card;
}

QImage AttachmentCard::file(const QString& fileName, qint64 sizeBytes, qreal pixelRatio) {
    QImage card = canvas(QSize(kFileWidth, kFileHeight), pixelRatio);
    const QRect area(0, 0, kFileWidth, kFileHeight);
    QPainter painter(&card);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(0xD0, 0xD0, 0xD0));
    painter.setBrush(QColor(0xF6, 0xF6, 0xF6));
    painter.drawRoundedRect(QRectF(area).adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);

    // A sheet with a folded corner and the extension on it.
    const QRectF sheet(14, 10, 34, 44);
    QPainterPath page;
    page.moveTo(sheet.topLeft());
    page.lineTo(sheet.right() - 10, sheet.top());
    page.lineTo(sheet.right(), sheet.top() + 10);
    page.lineTo(sheet.bottomRight());
    page.lineTo(sheet.bottomLeft());
    page.closeSubpath();
    painter.setPen(QColor(0x9A, 0x9A, 0x9A));
    painter.setBrush(Qt::white);
    painter.drawPath(page);
    QFont small = painter.font();
    small.setPointSizeF(6.5);
    small.setBold(true);
    painter.setFont(small);
    painter.setPen(QColor(0xE5, 0xA5, 0x0A));
    painter.drawText(sheet.adjusted(0, 16, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
                     QFileInfo(fileName).suffix().toUpper().left(4));

    QFont font = painter.font();
    font.setPointSizeF(10);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(0x1D, 0x1D, 0x1F));
    const QRect text(60, 10, area.width() - 72, 22);
    painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(font).elidedText(fileName, Qt::ElideMiddle, text.width()));
    font.setBold(false);
    font.setPointSizeF(9);
    painter.setFont(font);
    painter.setPen(QColor(0x8A, 0x8A, 0x8E));
    painter.drawText(QRect(60, 32, area.width() - 72, 20), Qt::AlignLeft | Qt::AlignVCenter, sizeText(sizeBytes));
    return card;
}

QImage AttachmentCard::canvas(const QSize& logicalSize, qreal pixelRatio) {
    const qreal ratio = pixelRatio > 0 ? pixelRatio : 1.0;
    QImage image(qCeil(logicalSize.width() * ratio), qCeil(logicalSize.height() * ratio),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);
    return image;
}

QString AttachmentCard::sizeText(qint64 sizeBytes) {
    return QLocale(QLocale::English).formattedDataSize(sizeBytes, 1, QLocale::DataSizeTraditionalFormat);
}
