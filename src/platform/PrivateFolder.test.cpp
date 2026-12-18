#include "platform/PrivateFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

// Checks the ACL itself (SIDs, independent of the Windows language); Qt's own "Other" permission does not reflect a
// protected ACL. Elsewhere checks chmod 700.
class PrivateFolderTest final : public QObject {
    Q_OBJECT

private:
    static void verifyPrivate(const QString& path) {
#ifdef Q_OS_WIN
        QStringList expected{PrivateFolder::currentUserSid(), QStringLiteral("S-1-5-18")}; // the user and SYSTEM
        expected.sort();
        QCOMPARE(PrivateFolder::grantedSids(path), expected);
#else
        QCOMPARE(QFileInfo(path).permissions() & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
#endif
    }

private slots:
    void createsFolderOnlyItsOwnerCanUse() {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("notes"));

        QCOMPARE(PrivateFolder::ensure(folder), QString());

        QVERIFY(QFileInfo(folder).isDir());
        verifyPrivate(folder);
    }

    void filesInsideStayUsableAndInheritIt() {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("notes"));
        QCOMPARE(PrivateFolder::ensure(folder), QString());

        QFile file(QDir(folder).filePath(QStringLiteral("notes.db")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("data"), 4);
        file.close();

#ifdef Q_OS_WIN
        verifyPrivate(file.fileName());
#endif
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("data"));
    }

    void securesFilesThatWereThereBefore() {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("notes"));
        QVERIFY(QDir().mkpath(folder));
        QFile old(QDir(folder).filePath(QStringLiteral("old.db")));
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.close();

        QCOMPARE(PrivateFolder::ensure(folder), QString());
        QCOMPARE(PrivateFolder::ensure(folder), QString());

        verifyPrivate(folder);
#ifdef Q_OS_WIN
        verifyPrivate(old.fileName());
#endif
    }
};

QTEST_GUILESS_MAIN(PrivateFolderTest)
#include "PrivateFolder.test.moc"