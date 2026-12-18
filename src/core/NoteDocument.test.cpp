#include "core/AttachmentStore.h"
#include "core/CodeHighlighter.h"
#include "core/NoteDocument.h"

#include <QBuffer>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextList>

// The note's HTML is its storage format (ADR 0003): whatever the editor can make must come back from it.
class NoteDocumentTest final : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    AttachmentStore attachments() const { return AttachmentStore(m_dir.filePath(QStringLiteral("attachments"))); }

private slots:
    void checklistMarkersSurviveHtml() {
        const AttachmentStore store = attachments();
        NoteDocument document(store);
        QTextCursor cursor(&document);
        QTextListFormat list;
        list.setStyle(QTextListFormat::ListDisc);
        cursor.createList(list);
        cursor.insertText(QStringLiteral("done"));
        QTextBlockFormat checked = cursor.blockFormat();
        checked.setMarker(QTextBlockFormat::MarkerType::Checked);
        cursor.setBlockFormat(checked);
        cursor.insertBlock();
        QTextBlockFormat unchecked = cursor.blockFormat();
        unchecked.setMarker(QTextBlockFormat::MarkerType::Unchecked);
        cursor.setBlockFormat(unchecked);
        cursor.insertText(QStringLiteral("todo"));

        NoteDocument reloaded(store);
        reloaded.setHtml(document.toHtml());

        QCOMPARE(reloaded.firstBlock().blockFormat().marker(), QTextBlockFormat::MarkerType::Checked);
        QCOMPARE(reloaded.firstBlock().next().blockFormat().marker(), QTextBlockFormat::MarkerType::Unchecked);
        QVERIFY(reloaded.firstBlock().textList());
    }

    void headingsAndCodeBlocksSurviveHtml() {
        const AttachmentStore store = attachments();
        NoteDocument document(store);
        QTextCursor cursor(&document);
        QTextBlockFormat heading;
        heading.setHeadingLevel(2);
        cursor.setBlockFormat(heading);
        cursor.insertText(QStringLiteral("Heading"));
        QTextBlockFormat code;
        code.setNonBreakableLines(true);
        code.setBackground(NoteDocument::kCodeBackground);
        cursor.insertBlock(code);
        cursor.insertText(QStringLiteral("int x = 1;"));

        NoteDocument reloaded(store);
        reloaded.setNoteHtml(document.toHtml());

        QCOMPARE(reloaded.firstBlock().blockFormat().headingLevel(), 2);
        const QTextBlock codeBlock = reloaded.findBlock(reloaded.toPlainText().indexOf(QStringLiteral("int x")));
        QCOMPARE(codeBlock.text(), QStringLiteral("int x = 1;"));
        QVERIFY(CodeHighlighter::isCodeBlock(codeBlock));
        QVERIFY(codeBlock.blockFormat().nonBreakableLines());
        QVERIFY(!CodeHighlighter::isCodeBlock(reloaded.firstBlock()));
    }

    void loadsAttachmentImages() {
        const AttachmentStore store = attachments();
        QImage red(8, 6, QImage::Format_RGB32);
        red.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        red.save(&buffer, "PNG");
        const QString name = store.addData(png, QStringLiteral("png"));
        NoteDocument document(store);

        const QVariant image =
            document.resource(QTextDocument::ImageResource, QUrl(AttachmentStore::urlFor(name)));

        QCOMPARE(qvariant_cast<QImage>(image).size(), QSize(8, 6));
    }

    void leavesUnknownImagesUnresolved() {
        const AttachmentStore store = attachments();
        NoteDocument document(store);

        QVERIFY(qvariant_cast<QImage>(document.resource(QTextDocument::ImageResource,
                                                        QUrl(QStringLiteral("attachment:missing.png"))))
                    .isNull());
    }
};

QTEST_MAIN(NoteDocumentTest)
#include "NoteDocument.test.moc"
