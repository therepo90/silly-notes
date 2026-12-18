#pragma once

#include <QString>

class AttachmentStore;

// Writes a note to an A4 PDF with Qt's own PDF writer: text stays text (searchable), pictures are embedded.
class PdfExporter final {
public:
    static bool exportNote(const QString& html, const QString& title, const AttachmentStore& attachments,
                           const QString& pdfPath);
    // "Shopping list.pdf": the title without characters file systems reject; "Note.pdf" when nothing is left.
    static QString fileNameFor(const QString& title);
};
