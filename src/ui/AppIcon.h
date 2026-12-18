#pragma once

#include <QByteArray>
#include <QIcon>
#include <QImage>
#include <QList>

// SillyNotes' icon, drawn in code: a yellow-topped note sheet with "silly" written across it at a slant.
class AppIcon final {
public:
    // The sizes Windows asks an .exe icon for (Explorer views, taskbar, title bar, high-DPI).
    static inline const QList<int> kIcoSizes{16, 20, 24, 32, 40, 48, 64, 96, 128, 256};

    static QImage image(int size);
    static QIcon icon();
    // A Windows .ico file with one PNG-compressed image per size (the format Windows reads since Vista).
    static QByteArray icoData(const QList<int>& sizes = kIcoSizes);
};