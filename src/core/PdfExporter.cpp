#include "core/PdfExporter.h"

#include "core/NoteDocument.h"

#include <QFileInfo>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>

namespace {

constexpr qreal kMarginMm = 15.0;
constexpr int kMaxFileNameLength = 80;

} // namespace

bool PdfExporter::exportNote(const QString& html, const QString& title, const AttachmentStore& attachments,
                             const QString& pdfPath, qreal bodyPointSize) {
    NoteDocument document(attachments);
    QFont body = NoteDocument::bodyFont();
    body.setPointSizeF(bodyPointSize);
    document.setDefaultFont(body);
    document.setNoteHtml(html);
    {
        QPdfWriter writer(pdfPath);
        writer.setTitle(title);
        writer.setCreator(QStringLiteral("SillyNotes"));
        writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait,
                                         QMarginsF(kMarginMm, kMarginMm, kMarginMm, kMarginMm),
                                         QPageLayout::Millimeter));
        document.print(&writer);
    } // the writer finishes the file when it goes away
    const QFileInfo written(pdfPath);
    return written.exists() && written.size() > 0;
}

QString PdfExporter::fileNameFor(const QString& title) {
    QString name;
    for (const QChar c : title) {
        // Characters Windows forbids in file names (and control characters); macOS accepts this subset too.
        if (c.unicode() < 32 || QStringLiteral(R"(<>:"/\|?*)").contains(c)) {
            name.append(u' ');
        } else {
            name.append(c);
        }
    }
    name = name.simplified().left(kMaxFileNameLength).trimmed();
    while (name.endsWith(u'.')) {
        name.chop(1);
    }
    return (name.isEmpty() ? QStringLiteral("Note") : name) + QStringLiteral(".pdf");
}
