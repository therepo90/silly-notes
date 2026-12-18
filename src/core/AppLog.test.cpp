#include "core/AppLog.h"

#include "core/LogCategories.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

class AppLogTest final : public QObject {
    Q_OBJECT

private slots:
    void formatsIsoTimeLevelThreadAndCategory() {
        const QDateTime time(QDate(2026, 12, 18), QTime(10, 15, 2, 123));

        const QString line = AppLog::formatLine(QtWarningMsg, time, 3, "sillynotes.store", QStringLiteral("hello"));

        QCOMPARE(line, QStringLiteral("2026-12-18T10:15:02.123 W [t3] sillynotes.store: hello"));
    }

    void writesCategorizedMessagesToItsFile() {
        QTemporaryDir dir;
        QVERIFY(AppLog::install(dir.path()).isEmpty());

        qCInfo(lcStore) << "zażółć";
        const QString path = AppLog::filePath();
        AppLog::uninstall();

        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(file.readAll());
        QVERIFY2(text.contains(QStringLiteral(" I [t")), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("sillynotes.store: zażółć")));
    }

    void keepsOnlyTheNewestFiles() {
        QTemporaryDir dir;
        for (int i = 0; i < 5; ++i) {
            QFile file(QDir(dir.path()).filePath(QStringLiteral("sillynotes-old-%1.log").arg(i)));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("x");
            file.close();
            QThread::msleep(15); // distinct modification times
        }
        QFile unrelated(QDir(dir.path()).filePath(QStringLiteral("notes.txt")));
        QVERIFY(unrelated.open(QIODevice::WriteOnly));
        unrelated.close();

        QCOMPARE(AppLog::pruneOldFiles(dir.path(), 2), 3);

        const QStringList left = QDir(dir.path()).entryList(QDir::Files);
        QCOMPARE(left.size(), 3);
        QVERIFY(left.contains(QStringLiteral("sillynotes-old-4.log")));
        QVERIFY(left.contains(QStringLiteral("sillynotes-old-3.log")));
        QVERIFY(left.contains(QStringLiteral("notes.txt")));
    }
};

QTEST_GUILESS_MAIN(AppLogTest)
#include "AppLog.test.moc"
