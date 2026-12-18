// PrivateFolder for macOS and Linux: chmod 700.

#include "platform/PrivateFolder.h"

#include <QDir>
#include <QFile>

QString PrivateFolder::ensure(const QString& path) {
    if (!QDir().mkpath(path)) {
        return QStringLiteral("Cannot create %1").arg(path);
    }
    if (!QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        return QStringLiteral("Cannot restrict %1 to its owner").arg(path);
    }
    return {};
}

QStringList PrivateFolder::grantedSids(const QString&) {
    return {};
}

QString PrivateFolder::currentUserSid() {
    return {};
}