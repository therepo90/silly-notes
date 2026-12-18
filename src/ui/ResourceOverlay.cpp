#include "ui/ResourceOverlay.h"

#include <QEvent>
#include <QFontDatabase>
#include <QPainter>

namespace {

constexpr int kMargin = 10;
constexpr int kPadding = 8;

QString megabytes(qint64 bytes) {
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" MB");
}

} // namespace

ResourceOverlay::ResourceOverlay(QWidget* window, QWidget* above) : QWidget(window), m_above(above) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSizeF(8.5);
    setFont(mono);
    window->installEventFilter(this);
    if (m_above) {
        m_above->installEventFilter(this); // it moves when the window lays out
    }
    hide();
}

QStringList ResourceOverlay::linesFor(const ResourceSample& sample, const QStringList& appLines) {
    QStringList lines{
        QStringLiteral("memory   %1").arg(megabytes(sample.workingSetBytes)),
        QStringLiteral("private  %1").arg(megabytes(sample.privateBytes)),
        QStringLiteral("peak     %1").arg(megabytes(sample.peakBytes)),
        QStringLiteral("CPU      %1%").arg(sample.cpuPercent, 0, 'f', 1),
        QStringLiteral("threads  %1").arg(sample.threads),
        QStringLiteral("handles  %1").arg(sample.handles),
        QStringLiteral("uptime   %1 s").arg(std::chrono::duration_cast<std::chrono::seconds>(sample.uptime).count()),
    };
    lines.append(appLines);
    return lines;
}

void ResourceOverlay::showSample(const ResourceSample& sample, const QStringList& appLines) {
    m_lines = linesFor(sample, appLines);
    const QFontMetrics metrics(font());
    int width = 0;
    for (const QString& line : std::as_const(m_lines)) {
        width = qMax(width, metrics.horizontalAdvance(line));
    }
    resize(width + 2 * kPadding, static_cast<int>(m_lines.size()) * metrics.lineSpacing() + 2 * kPadding);
    place();
    raise();
    update();
}

void ResourceOverlay::place() {
    if (!parentWidget()) {
        return;
    }
    const int top = m_above ? m_above->mapTo(parentWidget(), QPoint(0, m_above->height())).y() : 0;
    move(parentWidget()->width() - width() - kMargin, top + kMargin);
}

bool ResourceOverlay::eventFilter(QObject* watched, QEvent* event) {
    if ((watched == parentWidget() || watched == m_above) &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        place();
    }
    return QWidget::eventFilter(watched, event);
}

void ResourceOverlay::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(20, 20, 24, 170));
    painter.drawRoundedRect(QRectF(rect()), 8, 8);
    painter.setPen(QColor(235, 235, 240));
    const QFontMetrics metrics(font());
    int y = kPadding + metrics.ascent();
    for (const QString& line : std::as_const(m_lines)) {
        painter.drawText(kPadding, y, line);
        y += metrics.lineSpacing();
    }
}
