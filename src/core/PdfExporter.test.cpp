#include "core/AttachmentStore.h"
#include "core/PdfExporter.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

class PdfExporterTest final : public QObject {
    Q_OBJECT

private slots:
    void writesPdfWithPicture() {
        QTemporaryDir dir;
        const AttachmentStore attachments(dir.filePath(QStringLiteral("attachments")));
        QImage picture(200, 120, QImage::Format_RGB32);
        picture.fill(QColor(0x33, 0x99, 0xFF));
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        picture.save(&buffer, "PNG");
        const QString name = attachments.addData(png, QStringLiteral("png"));
        const QString html = QStringLiteral("<h1>Trip</h1><p>Zażółć gęślą jaźń</p><img src=\"%1\" width=\"200\" />")
                                 .arg(AttachmentStore::urlFor(name));
        const QString pdf = dir.filePath(QStringLiteral("trip.pdf"));

        QVERIFY(PdfExporter::exportNote(html, QStringLiteral("Trip"), attachments, pdf));

        QFile file(pdf);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        QVERIFY(bytes.startsWith("%PDF-"));
        QVERIFY(bytes.contains("/Subtype /Image")); // the picture is embedded
    }

    void reportsUnwritableTarget() {
        QTemporaryDir dir;
        const AttachmentStore attachments(dir.filePath(QStringLiteral("attachments")));

        QVERIFY(!PdfExporter::exportNote(QStringLiteral("<p>x</p>"), QStringLiteral("x"), attachments,
                                         dir.filePath(QStringLiteral("no/such/folder/x.pdf"))));
    }

    void makesSafeFileNames() {
        QCOMPARE(PdfExporter::fileNameFor(QStringLiteral("Plan: Q1/Q2?")), QStringLiteral("Plan Q1 Q2.pdf"));
        QCOMPARE(PdfExporter::fileNameFor(QStringLiteral("  ")), QStringLiteral("Note.pdf"));
        QCOMPARE(PdfExporter::fileNameFor(QStringLiteral("Dots...")), QStringLiteral("Dots.pdf"));
    }
};

QTEST_MAIN(PdfExporterTest)
#include "PdfExporter.test.moc"
