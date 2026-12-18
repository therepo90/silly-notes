#include "core/NoteText.h"

#include <QTest>
#include <QTextCursor>
#include <QTextDocument>

class NoteTextTest final : public QObject {
    Q_OBJECT

private slots:
    void titleIsFirstNonEmptyLine() {
        QCOMPARE(NoteText::titleOf(QStringLiteral("\n\n  Shopping  \nmilk")), QStringLiteral("Shopping"));
        QCOMPARE(NoteText::titleOf(QStringLiteral("   ")), QString());
    }

    void snippetIsSecondNonEmptyLine() {
        QCOMPARE(NoteText::snippetOf(QStringLiteral("Shopping\n\nmilk\nbread")), QStringLiteral("milk"));
        QCOMPARE(NoteText::snippetOf(QStringLiteral("Only title")), QString());
    }

    void findsHashtagsInAnyScript() {
        const QStringList tags =
            NoteText::hashtags(QStringLiteral("#Zakupy na #żółw-park, again #zakupy\n#work_2026"));

        QCOMPARE(tags, QStringList({QStringLiteral("zakupy"), QStringLiteral("żółw-park"), QStringLiteral("work_2026")}));
    }

    void ignoresHashInsideWordsAndAlone() {
        QVERIFY(NoteText::hashtags(QStringLiteral("C# a#b # and https://x.org/#anchor")).isEmpty());
    }

    void plainTextDropsImagePlaceholders() {
        QTextDocument document;
        QTextCursor cursor(&document);
        cursor.insertText(QStringLiteral("Photo "));
        QTextImageFormat image;
        image.setName(QStringLiteral("attachment:abc.png"));
        cursor.insertImage(image);

        QCOMPARE(NoteText::plainTextOf(document), QStringLiteral("Photo "));
        QCOMPARE(NoteText::firstImage(document), QStringLiteral("abc.png"));
    }

    void firstImageIgnoresForeignUrls() {
        QTextDocument document;
        QTextCursor cursor(&document);
        QTextImageFormat image;
        image.setName(QStringLiteral("https://example.com/a.png"));
        cursor.insertImage(image);

        QCOMPARE(NoteText::firstImage(document), QString());
    }

    void contentOfDerivesListFields() {
        QTextDocument document;
        document.setPlainText(QStringLiteral("Title line\nSecond line #tag"));

        const NoteContent content = NoteText::contentOf(document);

        QCOMPARE(content.title, QStringLiteral("Title line"));
        QCOMPARE(content.snippet, QStringLiteral("Second line #tag"));
        QVERIFY(content.html.contains(QStringLiteral("Title line")));
    }
};

QTEST_MAIN(NoteTextTest)
#include "NoteText.test.moc"
