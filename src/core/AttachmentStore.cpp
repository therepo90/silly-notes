#include "core/AttachmentStore.h"

#include "core/LogCategories.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUrl>

namespace {

// 32 hex digits (128 bits of the SHA-256) keep names short and still never collide in practice.
constexpr int kNameHashLength = 32;

QString cleanSuffix(const QString& suffix) {
    QString clean;
    for (const QChar c : suffix.toLower()) {
        if (c.isLetterOrNumber() && c.unicode() < 128) {
            clean.append(c);
        }
    }
    return clean.left(10);
}

} // namespace

AttachmentStore::AttachmentStore(QString folder) : m_folder(std::move(folder)) {}

bool AttachmentStore::ensureFolder() const {
    return QDir().mkpath(m_folder);
}

QString AttachmentStore::nameFor(const QByteArray& hash, const QString& suffix) {
    const QString base = QString::fromLatin1(hash.toHex().left(kNameHashLength));
    const QString clean = cleanSuffix(suffix);
    return clean.isEmpty() ? base : base + u'.' + clean;
}

QString AttachmentStore::pathOf(const QString& name) const {
    return QDir(m_folder).filePath(name);
}

bool AttachmentStore::contains(const QString& name) const {
    return !name.isEmpty() && QFileInfo::exists(pathOf(name));
}

QString AttachmentStore::addData(const QByteArray& data, const QString& suffix) const {
    if (!ensureFolder()) {
        return {};
    }
    const QString name = nameFor(QCryptographicHash::hash(data, QCryptographicHash::Sha256), suffix);
    if (contains(name)) {
        return name;
    }
    QSaveFile file(pathOf(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        qCWarning(lcFiles).noquote() << "cannot store attachment" << name << ":" << file.errorString();
        return {};
    }
    qCInfo(lcFiles).noquote() << "stored attachment" << name << data.size() << "bytes";
    return name;
}

QString AttachmentStore::addFile(const QString& path) const {
    QElapsedTimer timer;
    timer.start();
    QFile source(path);
    if (!ensureFolder() || !source.open(QIODevice::ReadOnly)) {
        qCWarning(lcFiles).noquote() << "cannot read file to attach:" << source.errorString();
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&source)) {
        return {};
    }
    source.close();
    const QString name = nameFor(hash.result(), QFileInfo(path).suffix());
    if (contains(name)) {
        return name;
    }
    // Copy under a temporary name first, so another window never sees half a file under the final name.
    const QString partial = pathOf(name) + QStringLiteral(".part");
    QFile::remove(partial);
    if (!QFile::copy(path, partial)) {
        qCWarning(lcFiles).noquote() << "cannot copy attachment" << name;
        return {};
    }
    if (!QFile::rename(partial, pathOf(name))) {
        QFile::remove(partial);
        return contains(name) ? name : QString(); // another process stored the same file meanwhile
    }
    qCInfo(lcFiles).noquote() << "stored attachment" << name << QFileInfo(path).size() << "bytes in" << timer.elapsed()
                              << "ms";
    return name;
}

QString AttachmentStore::urlFor(const QString& name) {
    return QString::fromLatin1(kScheme) + u':' + name;
}

QString AttachmentStore::nameFromUrl(const QString& url) {
    const QUrl parsed(url);
    if (parsed.scheme() != QLatin1StringView(kScheme)) {
        return {};
    }
    const QString name = parsed.path();
    if (name.isEmpty() || name.contains(u'/') || name.contains(u'\\') || name.startsWith(u'.')) {
        return {};
    }
    return name;
}
