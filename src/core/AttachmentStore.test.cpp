#include "core/AttachmentStore.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class AttachmentStoreTest final : public QObject {
    Q_OBJECT

private slots:
    void storesSameBytesOnce() {
        QTemporaryDir dir;
        const AttachmentStore store(dir.filePath(QStringLiteral("attachments")));

        const QString first = store.addData("picture", QStringLiteral("PNG"));
        const QString second = store.addData("picture", QStringLiteral("png"));

        QVERIFY(!first.isEmpty());
        QCOMPARE(first, second);
        QVERIFY(first.endsWith(QStringLiteral(".png")));
        QVERIFY(store.contains(first));
    }

    void copiesFileKeepingExtension() {
        QTemporaryDir dir;
        const QString source = dir.filePath(QStringLiteral("clip.MP4"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not really a video");
        file.close();
        const AttachmentStore store(dir.filePath(QStringLiteral("attachments")));

        const QString name = store.addFile(source);

        QVERIFY(name.endsWith(QStringLiteral(".mp4")));
        QFile copy(store.pathOf(name));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("not really a video"));
    }

    void failsForMissingFile() {
        QTemporaryDir dir;
        const AttachmentStore store(dir.filePath(QStringLiteral("attachments")));

        QVERIFY(store.addFile(dir.filePath(QStringLiteral("missing.png"))).isEmpty());
    }

    void parsesOnlyOwnUrls() {
        QCOMPARE(AttachmentStore::nameFromUrl(AttachmentStore::urlFor(QStringLiteral("ab12.png"))),
                 QStringLiteral("ab12.png"));
        QVERIFY(AttachmentStore::nameFromUrl(QStringLiteral("https://x.org/a.png")).isEmpty());
        QVERIFY(AttachmentStore::nameFromUrl(QStringLiteral("attachment:../secret.txt")).isEmpty());
        QVERIFY(AttachmentStore::nameFromUrl(QStringLiteral("attachment:")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(AttachmentStoreTest)
#include "AttachmentStore.test.moc"
