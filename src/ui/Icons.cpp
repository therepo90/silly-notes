#include "ui/Icons.h"

QString Icons::path(const QString& name) {
    return QStringLiteral(":/assets/icons/%1.svg").arg(name);
}

QIcon Icons::get(const QString& name) {
    return QIcon(path(name));
}
