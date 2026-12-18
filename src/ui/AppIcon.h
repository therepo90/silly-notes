#pragma once

#include <QIcon>
#include <QImage>

// SillyNotes' icon, drawn in code: a yellow-topped note sheet with ruled lines and a grin.
class AppIcon final {
public:
    static QImage image(int size);
    static QIcon icon();
};
