#include "ui/Theme.h"

#include <oclero/qlementine/resources/ResourceInitialization.hpp>
#include <oclero/qlementine/style/QlementineStyle.hpp>
#include <oclero/qlementine/style/Theme.hpp>

#include <QApplication>
#include <QFontDatabase>

namespace {

// The system's own UI font (Segoe UI on Windows, San Francisco on macOS; ADR 0008): standard and sharp, as it is
// hinted for the screen. Qlementine would use its bundled Inter.
void useSystemFamily(QFont& font) {
    font.setFamilies(QFontDatabase::systemFont(QFontDatabase::GeneralFont).families());
}

} // namespace

oclero::qlementine::Theme Theme::install(QApplication& app) {
    // Qlementine is a static library: its themes and icons need an explicit resource init.
    oclero::qlementine::resources::initializeResources();
    auto* style = new oclero::qlementine::QlementineStyle(&app);
    // Monochrome Lucide icons take the text colour of the widget showing them.
    style->setAutoIconColor(oclero::qlementine::AutoIconColor::TextColor);
    oclero::qlementine::Theme theme = oclero::qlementine::Theme::makeLight().withAccentColor(kAccent);
    for (QFont* font : {&theme.fontRegular, &theme.fontBold, &theme.fontH1, &theme.fontH2, &theme.fontH3,
                        &theme.fontH4, &theme.fontH5, &theme.fontCaption}) {
        useSystemFamily(*font);
    }
    style->setTheme(theme);
    QApplication::setStyle(style);
    QFont appFont = QApplication::font();
    useSystemFamily(appFont);
    QApplication::setFont(appFont);
    return theme;
}