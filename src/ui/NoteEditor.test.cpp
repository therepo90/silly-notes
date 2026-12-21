#include "core/AttachmentStore.h"
#include "core/NoteDocument.h"
#include "ui/EditorFormatting.h"
#include "ui/NoteEditor.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QMimeData>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextLayout>
#include <QTextList>
#include <QTextTable>
#include <QUrl>
#include <QWheelEvent>

namespace {

QStringList imageNames(const QTextDocument& document) {
    QStringList names;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat format = it.fragment().charFormat();
            if (format.isImageFormat()) {
                names.append(AttachmentStore::nameFromUrl(format.toImageFormat().name()));
            }
        }
    }
    return names;
}

QStringList imageLinks(const QTextDocument& document) {
    QStringList links;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat format = it.fragment().charFormat();
            if (format.isImageFormat() && format.isAnchor()) {
                links.append(AttachmentStore::nameFromUrl(format.anchorHref()));
            }
        }
    }
    return links;
}

// No headings, colours, links, fonts or paragraph looks anywhere (pictures aside).
bool isPlain(const QTextDocument& document) {
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        const QTextBlockFormat paragraph = block.blockFormat();
        if (paragraph.headingLevel() != 0 || paragraph.hasProperty(QTextFormat::BackgroundBrush) ||
            paragraph.topMargin() != 0 || paragraph.alignment().testFlag(Qt::AlignHCenter)) {
            return false;
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat format = it.fragment().charFormat();
            if (!format.isImageFormat() && format.propertyCount() != 0) {
                return false;
            }
        }
    }
    return true;
}

// One-pixel details everywhere: any scaling or shift by a part of a pixel changes it.
QImage finePattern(int width, int height) {
    QImage image(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.setPixel(x, y, qRgb((x * 37 + y * 11) % 256, (x + y) % 2 == 0 ? 0 : 255, (y * 53) % 256));
        }
    }
    return image;
}

QByteArray png(const QImage& image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QString fixture(const QString& name) {
    return QDir(QStringLiteral(SILLYNOTES_FIXTURES_DIR)).filePath(name);
}

} // namespace

class NoteEditorTest final : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<AttachmentStore> m_attachments;
    std::unique_ptr<NoteEditor> m_editor;

    void pasteMime(QMimeData* data) {
        QApplication::clipboard()->setMimeData(data);
        m_editor->setFocus();
        QTest::keyClick(m_editor.get(), Qt::Key_V, Qt::ControlModifier);
    }

    void pasteFiles(const QStringList& paths) {
        auto* data = new QMimeData;
        QList<QUrl> urls;
        for (const QString& path : paths) {
            urls.append(QUrl::fromLocalFile(path));
        }
        data->setUrls(urls);
        pasteMime(data);
    }

    qreal pictureHeight() const {
        const QTextDocument& document = *m_editor->document();
        return document.documentLayout()->blockBoundingRect(document.firstBlock()).height();
    }

    // What the editor paints where the picture in the first paragraph is.
    QImage drawnPicture(const QSize& size) const {
        const QTextDocument& document = *m_editor->document();
        const QPoint corner = document.documentLayout()->blockBoundingRect(document.firstBlock()).topLeft().toPoint();
        return m_editor->viewport()->grab(QRect(corner, size)).toImage().convertToFormat(QImage::Format_RGB32);
    }

private slots:
    void init() {
        m_attachments = std::make_unique<AttachmentStore>(
            m_dir.filePath(QStringLiteral("attachments-%1").arg(QDateTime::currentMSecsSinceEpoch())));
        MainWindowOptions options;
        options.videoThumbnailTimeoutMs = 10000;
        m_editor = std::make_unique<NoteEditor>(*m_attachments, options);
        m_editor->resize(700, 500);
        m_editor->show();
    }

    void cleanup() {
        m_editor.reset();
        m_attachments.reset();
    }

    void pastedPictureBecomesAttachment() {
        QImage picture(320, 200, QImage::Format_RGB32);
        picture.fill(Qt::darkGreen);
        auto* data = new QMimeData;
        data->setImageData(picture);

        pasteMime(data);

        const QStringList names = imageNames(*m_editor->document());
        QCOMPARE(names.size(), 1);
        QVERIFY(m_attachments->contains(names.first()));
        QVERIFY(m_editor->document()->toHtml().contains(AttachmentStore::urlFor(names.first())));
    }

    void pastedWidePictureIsScaledToFit() {
        QImage wide(2000, 1000, QImage::Format_RGB32);
        wide.fill(Qt::blue);
        auto* data = new QMimeData;
        data->setImageData(wide);

        pasteMime(data);

        for (QTextBlock block = m_editor->document()->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat format = it.fragment().charFormat();
                if (format.isImageFormat()) {
                    QCOMPARE(format.toImageFormat().width(), qreal(NoteEditor::kMaxImageWidth));
                    QCOMPARE(format.toImageFormat().height(), qreal(NoteEditor::kMaxImageWidth) / 2);
                }
            }
        }
    }

    void widePictureKeepsOnlyTheOriginal() {
        m_editor->insertImageData(finePattern(2000, 1000));

        const QString shown = imageNames(*m_editor->document()).first();
        QCOMPARE(imageLinks(*m_editor->document()).first(), shown); // no shrunken copy is stored
        QCOMPARE(QImage(m_attachments->pathOf(shown)).width(), 2000);
    }

    void pictureThatFitsTheNoteIsDrawnPixelForPixel() {
        const QImage picture = finePattern(640, 200); // wider than kMaxImageWidth, narrower than the note

        m_editor->insertImageData(picture);

        QCOMPARE(drawnPicture(picture.size()), picture);
    }

    void oldNoteWithShrunkenCopyShowsTheOriginal() {
        const QImage picture = finePattern(640, 200);
        const QString original = m_attachments->addData(png(picture), QStringLiteral("png"));
        const QString copy = m_attachments->addData(
            png(picture.scaledToWidth(NoteEditor::kMaxImageWidth, Qt::SmoothTransformation)), QStringLiteral("png"));

        m_editor->loadHtml(QStringLiteral("<p><a href=\"%1\"><img src=\"%2\" width=\"560\" height=\"175\" /></a></p>")
                               .arg(AttachmentStore::urlFor(original), AttachmentStore::urlFor(copy)));

        QCOMPARE(drawnPicture(picture.size()), picture);
    }

    void widePictureFollowsTheWidthOfTheNote() {
        m_editor->insertImageData(finePattern(2000, 1000));
        const QString html = m_editor->document()->toHtml();

        for (const int width : {900, 400}) {
            m_editor->resize(width, 500);
            QCoreApplication::processEvents();

            const qreal room = m_editor->document()->textWidth() - 2 * m_editor->document()->documentMargin();
            QVERIFY(qAbs(pictureHeight() - room / 2) < 8); // 2:1 picture; the line adds a few pixels under it
            QVERIFY(m_editor->document()->idealWidth() <= m_editor->document()->textWidth());
        }
        QCOMPARE(m_editor->document()->toHtml(), html); // only the view changes, not the note
    }

    void pictureGrowsWithTheZoom() {
        m_editor->insertImageData(finePattern(200, 100));

        m_editor->setZoom(2.0);

        QVERIFY(qAbs(pictureHeight() - 200) < 16);
    }

    void smallPictureShowsOnePixelPerScreenPixel() {
        QImage small(300, 100, QImage::Format_RGB32);
        small.fill(Qt::darkMagenta);
        auto* data = new QMimeData;
        data->setImageData(small);

        pasteMime(data);

        QCOMPARE(imageNames(*m_editor->document()).first(), imageLinks(*m_editor->document()).first());
        for (QTextBlock block = m_editor->document()->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat format = it.fragment().charFormat();
                if (format.isImageFormat()) {
                    QCOMPARE(format.toImageFormat().width(), 300.0 / m_editor->devicePixelRatioF());
                }
            }
        }
    }

    void pastedTextFileBecomesNoteRequest() {
        const QString path = m_dir.filePath(QStringLiteral("todo.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("buy milk\n");
        file.close();
        QSignalSpy textFiles(m_editor.get(), &NoteEditor::textFilesDropped);

        pasteFiles({path});

        QCOMPARE(textFiles.count(), 1);
        QCOMPARE(textFiles.first().first().toStringList(), QStringList({path}));
        QVERIFY(imageNames(*m_editor->document()).isEmpty()); // no file card for it
    }

    void pastedImageFileIsInlinePicture() {
        pasteFiles({fixture(QStringLiteral("still-320x180.jpg"))});

        const QStringList names = imageNames(*m_editor->document());
        QCOMPARE(names.size(), 1);
        QVERIFY(names.first().endsWith(QStringLiteral(".jpg")));
    }

    void pastedVideoBecomesCardWithFrame() {
        QSignalSpy thumbnail(m_editor.get(), &NoteEditor::videoThumbnailReady);

        pasteFiles({fixture(QStringLiteral("testsrc-2s-320x240.mp4"))});

        const QStringList links = imageLinks(*m_editor->document());
        QCOMPARE(links.size(), 1);
        QVERIFY(links.first().endsWith(QStringLiteral(".mp4")));
        QVERIFY(m_attachments->contains(links.first()));
        const QString placeholder = imageNames(*m_editor->document()).first();
        QVERIFY(thumbnail.wait(15000));
        const QString card = imageNames(*m_editor->document()).first();
        QVERIFY2(card != placeholder, "the card should now show a frame of the video");
    }

    void pastedBrokenVideoKeepsPlaceholder() {
        const QString broken = m_dir.filePath(QStringLiteral("broken.mp4"));
        QFile file(broken);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("this is not a video");
        file.close();
        QSignalSpy thumbnail(m_editor.get(), &NoteEditor::videoThumbnailReady);

        pasteFiles({broken});

        QCOMPARE(imageLinks(*m_editor->document()).size(), 1);
        QVERIFY(thumbnail.wait(15000));
        QCOMPARE(imageNames(*m_editor->document()).size(), 1);
    }

    void pastedOtherFileBecomesFileCard() {
        const QString path = m_dir.filePath(QStringLiteral("budget.xyz"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray("\0\x01\x02numbers", 10)); // binary: stays an attachment
        file.close();

        pasteFiles({path});

        const QStringList links = imageLinks(*m_editor->document());
        QCOMPARE(links.size(), 1);
        QVERIFY(links.first().endsWith(QStringLiteral(".xyz")));
    }

    void pastedWebLinkStaysText() {
        auto* data = new QMimeData;
        data->setUrls({QUrl(QStringLiteral("https://example.com/page"))});
        data->setText(QStringLiteral("https://example.com/page"));

        pasteMime(data);

        QVERIFY(imageNames(*m_editor->document()).isEmpty());
        QVERIFY(m_editor->toPlainText().contains(QStringLiteral("example.com")));
    }

    void pastedTextWithPictureStaysText() {
        QImage picture(50, 20, QImage::Format_RGB32);
        picture.fill(Qt::white);
        auto* data = new QMimeData;
        data->setImageData(picture);
        data->setText(QStringLiteral("copied from Word"));

        pasteMime(data);

        QVERIFY(imageNames(*m_editor->document()).isEmpty());
        QCOMPARE(m_editor->toPlainText(), QStringLiteral("copied from Word"));
    }

    void pastedRichTextLosesItsFormatting() {
        auto* data = new QMimeData;
        data->setHtml(QStringLiteral("<h1><a href=\"https://example.com\" style=\"color:#1155cc\">NYSE-ETD</a></h1>"
                                     "<p style=\"background:#ffff00\"><b>second</b></p>"));
        data->setText(QStringLiteral("NYSE-ETD\nsecond"));

        pasteMime(data);

        QCOMPARE(m_editor->toPlainText(), QStringLiteral("NYSE-ETD\nsecond"));
        QVERIFY(isPlain(*m_editor->document()));
    }

    void pastedHtmlWithoutTextIsPlainToo() {
        auto* data = new QMimeData;
        data->setHtml(QStringLiteral("<p><b>only html</b></p>"));

        pasteMime(data);

        QCOMPARE(m_editor->toPlainText(), QStringLiteral("only html"));
        QVERIFY(isPlain(*m_editor->document()));
    }

    void cutAndPastedPictureSurvivesWithPlainText() {
        QTest::keyClicks(m_editor.get(), QStringLiteral("before"));
        QImage picture(40, 20, QImage::Format_RGB32);
        picture.fill(Qt::red);
        m_editor->insertImageData(picture);
        m_editor->setFontWeight(QFont::Bold);
        QTest::keyClicks(m_editor.get(), QStringLiteral("after"));
        const QStringList names = imageNames(*m_editor->document());
        m_editor->selectAll();
        m_editor->cut();
        QVERIFY(imageNames(*m_editor->document()).isEmpty());
        m_editor->setCurrentCharFormat(QTextCharFormat());

        m_editor->paste();

        QCOMPARE(imageNames(*m_editor->document()), names);
        QVERIFY(m_editor->toPlainText().contains(QStringLiteral("after")));
        QVERIFY(isPlain(*m_editor->document()));
    }

    void clearFormattingCleansWholeNoteInOneUndoStep() {
        m_editor->loadHtml(QStringLiteral("<h1 style=\"font-size:22pt\"><a href=\"https://example.com\">Title</a></h1>"
                                          "<p align=\"center\" style=\"color:#ff0000\"><b>body</b></p>"));
        const QString html = m_editor->document()->toHtml();

        EditorFormatting::clearFormatting(*m_editor);

        QCOMPARE(m_editor->toPlainText(), QStringLiteral("Title\nbody"));
        QVERIFY(isPlain(*m_editor->document()));
        m_editor->undo();
        QCOMPARE(m_editor->document()->toHtml(), html);
    }

    void clearFormattingCleansOnlySelection() {
        m_editor->loadHtml(QStringLiteral("<p><b>one two</b></p>"));
        QTextCursor cursor = m_editor->textCursor();
        cursor.setPosition(0);
        cursor.setPosition(3, QTextCursor::KeepAnchor);
        m_editor->setTextCursor(cursor);

        EditorFormatting::clearFormatting(*m_editor);

        cursor.setPosition(2);
        QVERIFY(cursor.charFormat().fontWeight() < QFont::Bold);
        cursor.setPosition(6);
        QVERIFY(cursor.charFormat().fontWeight() >= QFont::Bold);
    }

    void clearFormattingKeepsListsPicturesAndTables() {
        QTest::keyClicks(m_editor.get(), QStringLiteral("milk"));
        EditorFormatting::toggleList(*m_editor, ListKind::Checklist);
        EditorFormatting::toggleChecked(m_editor->textCursor());
        m_editor->moveCursor(QTextCursor::End);
        QImage picture(40, 20, QImage::Format_RGB32);
        picture.fill(Qt::red);
        m_editor->insertImageData(picture);
        EditorFormatting::insertTable(*m_editor);
        QTextTable* table = m_editor->textCursor().currentTable();
        QVERIFY(table);
        table->mergeCells(0, 0, 1, 2);
        const QStringList names = imageNames(*m_editor->document());
        m_editor->selectAll();

        EditorFormatting::clearFormatting(*m_editor);

        const QTextBlock first = m_editor->document()->firstBlock();
        QVERIFY(first.textList());
        QCOMPARE(first.blockFormat().marker(), QTextBlockFormat::MarkerType::Checked);
        QCOMPARE(imageNames(*m_editor->document()), names);
        QCOMPARE(table->cellAt(0, 0).columnSpan(), 2);
        QCOMPARE(table->rows(), EditorFormatting::kTableRows);
    }

    void clickOnCheckboxTicksItOnce() {
        QTest::keyClicks(m_editor.get(), QStringLiteral("milk"));
        EditorFormatting::toggleList(*m_editor, ListKind::Checklist);
        const QTextBlock block = m_editor->document()->firstBlock();
        QCOMPARE(block.blockFormat().marker(), QTextBlockFormat::MarkerType::Unchecked);
        QAbstractTextDocumentLayout* layout = m_editor->document()->documentLayout();
        const QRectF rect = layout->blockBoundingRect(block);
        QPoint markerPoint(-1, -1);
        for (int x = 0; x < rect.right(); ++x) {
            const QPointF point(x, rect.center().y());
            if (layout->blockWithMarkerAt(point).isValid()) {
                markerPoint = point.toPoint();
                break;
            }
        }
        QVERIFY(markerPoint.x() >= 0);

        QTest::mouseClick(m_editor->viewport(), Qt::LeftButton, {}, markerPoint);

        QCOMPARE(m_editor->document()->firstBlock().blockFormat().marker(), QTextBlockFormat::MarkerType::Checked);
    }

    void newChecklistItemStartsUnticked() {
        QTest::keyClicks(m_editor.get(), QStringLiteral("eggs"));
        EditorFormatting::toggleList(*m_editor, ListKind::Checklist);
        EditorFormatting::toggleChecked(m_editor->textCursor());

        QTest::keyClick(m_editor.get(), Qt::Key_Return);

        const QTextBlock second = m_editor->document()->firstBlock().next();
        QCOMPARE(second.blockFormat().marker(), QTextBlockFormat::MarkerType::Unchecked);
    }

    void enterAfterTitleContinuesAsBody() {
        EditorFormatting::applyParagraphStyle(*m_editor, ParagraphStyle::Title);
        QTest::keyClicks(m_editor.get(), QStringLiteral("Title"));

        QTest::keyClick(m_editor.get(), Qt::Key_Return);
        QTest::keyClicks(m_editor.get(), QStringLiteral("body"));

        const QTextBlock second = m_editor->document()->firstBlock().next();
        QCOMPARE(second.blockFormat().headingLevel(), 0);
        QCOMPARE(EditorFormatting::paragraphStyleAt(QTextCursor(second)), ParagraphStyle::Body);
        QCOMPARE(m_editor->document()->firstBlock().blockFormat().headingLevel(), 1);
    }

    void codeBlockIsHighlighted() {
        QTest::keyClicks(m_editor.get(), QStringLiteral("return 42; // answer"));
        EditorFormatting::applyParagraphStyle(*m_editor, ParagraphStyle::Monospaced);
        QCoreApplication::processEvents();

        const QTextBlock block = m_editor->document()->firstBlock();

        QVERIFY(!block.layout()->formats().isEmpty());
    }

    void loadingIsNotAnEdit() {
        QSignalSpy edited(m_editor.get(), &NoteEditor::edited);

        m_editor->loadHtml(QStringLiteral("<pre>int main() { return 0; }</pre><p>text</p>"));
        QCoreApplication::processEvents();

        QCOMPARE(edited.count(), 0);
    }

    void typingIsAnEdit() {
        QSignalSpy edited(m_editor.get(), &NoteEditor::edited);

        QTest::keyClicks(m_editor.get(), QStringLiteral("x"));

        QVERIFY(edited.count() >= 1);
    }

    void zoomScalesEveryTextSizeTogether() {
        m_editor->loadHtml(QStringLiteral("<h1 style=\"font-size:22pt\">Title</h1><p>body text</p>"));
        QAbstractTextDocumentLayout* layout = m_editor->document()->documentLayout();
        const qreal titleHeight = layout->blockBoundingRect(m_editor->document()->firstBlock()).height();
        const qreal bodyHeight = layout->blockBoundingRect(m_editor->document()->lastBlock()).height();
        const QString html = m_editor->document()->toHtml();

        m_editor->setZoom(2.0);

        const qreal zoomedTitle = layout->blockBoundingRect(m_editor->document()->firstBlock()).height();
        const qreal zoomedBody = layout->blockBoundingRect(m_editor->document()->lastBlock()).height();
        QVERIFY2(zoomedTitle > titleHeight * 1.7, qPrintable(QStringLiteral("%1 -> %2").arg(titleHeight).arg(zoomedTitle)));
        QVERIFY2(zoomedBody > bodyHeight * 1.7, qPrintable(QStringLiteral("%1 -> %2").arg(bodyHeight).arg(zoomedBody)));
        QCOMPARE(m_editor->document()->toHtml(), html); // the note itself is unchanged
    }

    void ctrlWheelZoomsAndClamps() {
        QSignalSpy zoomed(m_editor.get(), &NoteEditor::zoomChanged);
        const QPoint center = m_editor->viewport()->rect().center();
        QWheelEvent wheel(center, m_editor->viewport()->mapToGlobal(center), QPoint(), QPoint(0, 120), Qt::NoButton,
                          Qt::ControlModifier, Qt::NoScrollPhase, false);

        QApplication::sendEvent(m_editor->viewport(), &wheel);

        QCOMPARE(zoomed.count(), 1);
        QCOMPARE(m_editor->zoom(), 1.1);
        m_editor->setZoom(99);
        QCOMPARE(m_editor->zoom(), NoteEditor::kMaxZoom);
        m_editor->setZoom(0);
        QCOMPARE(m_editor->zoom(), NoteEditor::kMinZoom);
    }

    void tableGetsRowsAndColumns() {
        EditorFormatting::insertTable(*m_editor);
        EditorFormatting::insertTableRow(*m_editor, true);
        EditorFormatting::insertTableColumn(*m_editor, true);

        const QTextTable* table = m_editor->textCursor().currentTable();
        QVERIFY(table);
        QCOMPARE(table->rows(), EditorFormatting::kTableRows + 1);
        QCOMPARE(table->columns(), EditorFormatting::kTableColumns + 1);
    }

    void findsAttachmentUnderPicture() {
        QImage picture(200, 100, QImage::Format_RGB32);
        picture.fill(Qt::red);
        m_editor->insertImageData(picture);
        const QString name = imageNames(*m_editor->document()).first();
        QAbstractTextDocumentLayout* layout = m_editor->document()->documentLayout();
        const QRectF rect = layout->blockBoundingRect(m_editor->document()->firstBlock());

        QCOMPARE(m_editor->attachmentAt(QPoint(int(rect.left()) + 50, int(rect.top()) + 50)), name);
    }
};

QTEST_MAIN(NoteEditorTest)
#include "NoteEditor.test.moc"
