#include "core/TextFileImport.h"

#include "core/NoteDocument.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>

class TextFileImportTest final : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;

    QString write(const QString& name, const QByteArray& bytes) {
        const QString path = m_dir.filePath(name);
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(bytes);
        }
        return path;
    }

private slots:
    void recognisesTextFilesByType_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("text");
        QTest::newRow("txt") << "notes.txt" << true;
        QTest::newRow("shell script") << "deploy.sh" << true;
        QTest::newRow("markdown") << "readme.md" << true;
        QTest::newRow("python") << "tool.py" << true;
        QTest::newRow("json") << "data.json" << true;
        QTest::newRow("no extension") << "Makefile-like" << true;
        QTest::newRow("unknown extension") << "settings.weird" << true;
    }

    void recognisesTextFilesByType() {
        QFETCH(QString, name);
        QFETCH(bool, text);

        QCOMPARE(TextFileImport::isTextFile(write(name, "echo hello\nłódź żółw\n")), text);
    }

    void binaryAndMediaFilesStayAttachments() {
        QVERIFY(!TextFileImport::isTextFile(write(QStringLiteral("blob"), QByteArray("PK\x03\x04\0\0binary", 12))));
        QVERIFY(!TextFileImport::isTextFile(write(QStringLiteral("photo.png"), "\x89PNG\r\n\x1a\n")));
        QVERIFY(!TextFileImport::isTextFile(write(QStringLiteral("empty"), QByteArray())));
    }

    void bigFilesStayAttachments() {
        const QString path = write(QStringLiteral("huge.log"), QByteArray(TextFileImport::kMaxBytes + 1, 'a'));

        QVERIFY(!TextFileImport::isTextFile(path));
    }

    void plainTextBecomesTitledNote() {
        const QString path = write(QStringLiteral("bugspanda.txt"), "first line\nsecond line\n");

        const std::optional<NoteContent> note = TextFileImport::noteFromFile(path);

        QVERIFY(note);
        QCOMPARE(note->title, QStringLiteral("bugspanda.txt"));
        QCOMPARE(note->snippet, QStringLiteral("first line"));
        QVERIFY(note->plainText.contains(QStringLiteral("second line")));
    }

    void codeGoesIntoACodeBlock() {
        const QString path = write(QStringLiteral("deploy.sh"), "#!/bin/sh\necho done\n");

        const std::optional<NoteContent> note = TextFileImport::noteFromFile(path);

        QVERIFY(note);
        QTextDocument document;
        document.setHtml(note->html);
        const QTextBlock code = document.findBlock(document.toPlainText().indexOf(QStringLiteral("echo done")));
        QCOMPARE(code.blockFormat().background().color(), NoteDocument::kCodeBackground);
        QCOMPARE(document.firstBlock().text(), QStringLiteral("deploy.sh"));
    }

    void markdownKeepsItsOwnHeading() {
        const QString path = write(QStringLiteral("plan.md"), "# Plan\n\n- one\n- two\n");

        const std::optional<NoteContent> note = TextFileImport::noteFromFile(path);

        QVERIFY(note);
        QCOMPARE(note->title, QStringLiteral("Plan"));
        QVERIFY(note->plainText.contains(QStringLiteral("two")));
    }

    void decodesUtf8WithBomAndWindowsLineEnds() {
        QCOMPARE(TextFileImport::decode("\xEF\xBB\xBFzażółć\r\nline"), QStringLiteral("zażółć\nline"));
    }
};

QTEST_MAIN(TextFileImportTest)
#include "TextFileImport.test.moc"
