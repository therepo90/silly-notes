#include "ui/InterfaceZoom.h"

#include "core/LogCategories.h"

#include <oclero/qlementine/style/QlementineStyle.hpp>

#include <QApplication>

#include <algorithm>
#include <cmath>

namespace {

int scaledInt(int value, double factor) {
    return std::max(1, static_cast<int>(std::lround(value * factor)));
}

QSize scaledSize(const QSize& size, double factor) {
    return {scaledInt(size.width(), factor), scaledInt(size.height(), factor)};
}

QFont scaledFont(const QFont& font, double factor) {
    QFont result = font;
    if (font.pixelSize() > 0) {
        result.setPixelSize(scaledInt(font.pixelSize(), factor));
    } else if (font.pointSizeF() > 0) {
        result.setPointSizeF(font.pointSizeF() * factor);
    }
    return result;
}

} // namespace

InterfaceZoom::InterfaceZoom(oclero::qlementine::Theme base, QObject* parent)
    : QObject(parent), m_base(std::move(base)) {}

double InterfaceZoom::clamp(double factor) {
    const double stepped = std::round(factor / kStep) * kStep; // 1.1, not 1.0999999
    return std::clamp(stepped, kMin, kMax);
}

void InterfaceZoom::setFactor(double factor) {
    const double next = clamp(factor);
    if (std::abs(next - m_factor) < 1e-6) {
        return;
    }
    m_factor = next;
    if (auto* style = qobject_cast<oclero::qlementine::QlementineStyle*>(QApplication::style())) {
        style->setTheme(scaled(m_base, m_factor));
    }
    qCInfo(lcUi) << "interface size" << qRound(m_factor * 100) << "%";
    emit changed(m_factor);
}

oclero::qlementine::Theme InterfaceZoom::scaled(const oclero::qlementine::Theme& base, double factor) {
    oclero::qlementine::Theme theme = base;
    for (int* size : {&theme.fontSize, &theme.fontSizeMonospace, &theme.fontSizeH1, &theme.fontSizeH2,
                      &theme.fontSizeH3, &theme.fontSizeH4, &theme.fontSizeH5, &theme.fontSizeS1,
                      &theme.controlHeightLarge, &theme.controlHeightMedium, &theme.controlHeightSmall,
                      &theme.controlDefaultWidth, &theme.spacing, &theme.scrollBarThicknessFull,
                      &theme.scrollBarThicknessSmall, &theme.titleBarHeight, &theme.sliderGrooveHeight,
                      &theme.progressBarGrooveHeight, &theme.tabBarPaddingTop}) {
        *size = scaledInt(*size, factor);
    }
    for (double* radius : {&theme.borderRadius, &theme.checkBoxBorderRadius, &theme.menuItemBorderRadius,
                           &theme.menuBarItemBorderRadius}) {
        *radius *= factor;
    }
    for (QSize* size : {&theme.iconSize, &theme.iconSizeMedium, &theme.iconSizeLarge, &theme.iconSizeExtraSmall}) {
        *size = scaledSize(*size, factor);
    }
    for (QFont* font : {&theme.fontRegular, &theme.fontBold, &theme.fontH1, &theme.fontH2, &theme.fontH3,
                        &theme.fontH4, &theme.fontH5, &theme.fontCaption, &theme.fontMonospace}) {
        *font = scaledFont(*font, factor);
    }
    return theme;
}
