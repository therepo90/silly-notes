#pragma once

#include <oclero/qlementine/style/Theme.hpp>

#include <QColor>

class QApplication;

// The Notes-like look (ADR 0006): Qlementine's light theme with a yellow accent, the system font, and the few colours SillyNotes
// paints itself (the note tree).
class Theme final {
public:
    static inline const QColor kAccent{0xE5, 0xA5, 0x0A};
    static inline const QColor kText{0x1D, 0x1D, 0x1F};
    static inline const QColor kSecondaryText{0x86, 0x86, 0x8B};

    // Installs the Qlementine style on the application and returns its theme (the base for InterfaceZoom). Tests leave
    // it out and run with Qt's default style.
    static oclero::qlementine::Theme install(QApplication& app);
};
