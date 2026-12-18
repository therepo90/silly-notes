#pragma once

#include <QByteArray>
#include <QString>

// Pictures, videos and files of notes, one file each in the attachments folder, named by the SHA-256 of the
// content (the same picture pasted twice is stored once). Notes point at them with `attachment:<name>` URLs.
class AttachmentStore final {
public:
    static constexpr auto kScheme = "attachment";

    explicit AttachmentStore(QString folder);

    QString folder() const { return m_folder; }
    // Stores the bytes; returns the attachment's name, empty on failure.
    QString addData(const QByteArray& data, const QString& suffix) const;
    // Copies the file (keeping its extension); returns the attachment's name, empty on failure.
    QString addFile(const QString& path) const;
    QString pathOf(const QString& name) const;
    bool contains(const QString& name) const;

    static QString urlFor(const QString& name);
    // The attachment name in an `attachment:` URL, empty for any other URL or a name with a path in it.
    static QString nameFromUrl(const QString& url);

private:
    static QString nameFor(const QByteArray& hash, const QString& suffix);
    bool ensureFolder() const;

    QString m_folder;
};
