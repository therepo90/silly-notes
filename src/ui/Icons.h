#pragma once

#include <QIcon>
#include <QString>

// Lucide icons (assets/icons, ISC licence) by name, e.g. Icons::get("square-pen"). They are monochrome SVGs; the
// Qlementine style tints them to the text colour of the widget that shows them (AutoIconColor::TextColor).
class Icons final {
public:
    static QIcon get(const QString& name);
    static QString path(const QString& name);
};
