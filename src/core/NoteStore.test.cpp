#include "core/NoteStore.h"

#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

namespace {

NoteContent contentWith(const QString& text) {
    NoteContent content;
    content.html = QStringLiteral("<p>%1</p>").arg(text);
    content.plainText = text;
    content.title = text.section(u'\n', 0, 0);
    return content;
}

} // namespace

class NoteStoreTest final : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString dbPath() const { return m_dir.filePath(QStringLiteral("notes.db")); }

private slots:
    void init() {
        QFile::remove(dbPath());
        QFile::remove(dbPath() + QStringLiteral("-wal"));
        QFile::remove(dbPath() + QStringLiteral("-shm"));
    }

    void createsDefaultFolderOnFirstOpen() {
        NoteStore store(dbPath());
        QVERIFY(store.open());

        const QList<Folder> folders = store.folders();
        QCOMPARE(folders.size(), 1);
        QCOMPARE(folders.first().name, QStringLiteral("Notes"));
    }

    void renamesSchema2DefaultFolderBackToNotes() {
        {
            // A schema-2 database: default folder "Recent", and a folder of the user's also called "Recent".
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("v2"));
            db.setDatabaseName(dbPath());
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec(QStringLiteral("CREATE TABLE folders (id TEXT PRIMARY KEY, name TEXT NOT NULL, "
                                              "position INTEGER NOT NULL DEFAULT 0, created INTEGER NOT NULL)")));
            QVERIFY(query.exec(QStringLiteral("INSERT INTO folders VALUES ('a', 'Recent', 0, 1), ('b', 'Recent', 1, 2)")));
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version=2")));
            query.finish();
            db.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("v2"));
        NoteStore store(dbPath());

        QVERIFY(store.open());

        const QList<Folder> folders = store.folders();
        QCOMPARE(folders.size(), 2);
        QCOMPARE(folders.at(0).name, QStringLiteral("Notes"));
        QCOMPARE(folders.at(1).name, QStringLiteral("Recent"));
    }

    void defaultFolderCannotBeRenamedOrDeleted() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString notes = store.defaultFolderId();
        const QString other = store.createFolder(QStringLiteral("Other"));

        QVERIFY(!store.renameFolder(notes, QStringLiteral("Mine")));
        QVERIFY(!store.deleteFolder(notes));

        QCOMPARE(store.folders().first().name, QStringLiteral("Notes"));
        QVERIFY(store.renameFolder(other, QStringLiteral("Renamed")));
        QVERIFY(store.deleteFolder(other));
    }
    void keepsDefaultFolderSingleWhenOpenedTwice() {
        NoteStore first(dbPath());
        NoteStore second(dbPath());
        QVERIFY(first.open());
        QVERIFY(second.open());

        QCOMPARE(second.folders().size(), 1);
    }

    void savesNoteAndBumpsRevision() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString id = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Draft")));

        const SaveOutcome outcome = store.saveNote(id, 1, contentWith(QStringLiteral("Final")));

        QCOMPARE(outcome.result, SaveResult::Saved);
        QCOMPARE(outcome.revision, 2);
        QCOMPARE(store.note(id)->summary.title, QStringLiteral("Final"));
    }

    void refusesStaleSaveWithoutWriting() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString id = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("One")));
        QCOMPARE(store.saveNote(id, 1, contentWith(QStringLiteral("Two"))).result, SaveResult::Saved);

        const SaveOutcome stale = store.saveNote(id, 1, contentWith(QStringLiteral("Stale")));

        QCOMPARE(stale.result, SaveResult::Conflict);
        QCOMPARE(store.note(id)->summary.title, QStringLiteral("Two"));
    }

    void trashHidesNoteUntilRestored() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString folder = store.createFolder(QStringLiteral("Work"));
        const QString id = store.createNote(folder, contentWith(QStringLiteral("Report")));

        QVERIFY(store.trashNote(id));
        QVERIFY(store.note(id)->summary.isDeleted());
        QVERIFY(store.restoreNote(id));

        const Note restored = *store.note(id);
        QVERIFY(!restored.summary.isDeleted());
        QCOMPARE(restored.summary.folderId, folder);
    }

    void refusesSavingIntoDeletedNote() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString id = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Gone")));
        QVERIFY(store.trashNote(id));

        QCOMPARE(store.saveNote(id, 1, contentWith(QStringLiteral("Edit"))).result, SaveResult::Conflict);
    }

    void restoresToDefaultFolderWhenFolderIsGone() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString folder = store.createFolder(QStringLiteral("Temporary"));
        const QString id = store.createNote(folder, contentWith(QStringLiteral("Orphan")));

        QVERIFY(store.deleteFolder(folder));
        QVERIFY(store.note(id)->summary.isDeleted());
        QVERIFY(store.restoreNote(id));

        QCOMPARE(store.note(id)->summary.folderId, store.defaultFolderId());
    }

    void emptyTrashRemovesOnlyDeletedNotes() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString kept = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Keep")));
        const QString dropped = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Drop")));
        QVERIFY(store.trashNote(dropped));

        QCOMPARE(store.emptyTrash(), 1);

        QVERIFY(store.note(kept).has_value());
        QVERIFY(!store.note(dropped).has_value());
    }

    void movingUnpinsAndKeepsRevision() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString id = store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Pinned")));
        const QString other = store.createFolder(QStringLiteral("Other"));

        QVERIFY(store.setPinned(id, true));
        QVERIFY(store.moveNote(id, other));

        const Note note = *store.note(id);
        QVERIFY(!note.summary.pinned);
        QCOMPARE(note.summary.folderId, other);
        QCOMPARE(note.summary.revision, 1);
    }

    void unpinnedNoteGoesToTheDefaultFolder() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString id = store.createNote(store.createFolder(QStringLiteral("Work")), contentWith(QStringLiteral("Plan")));

        QVERIFY(store.setPinned(id, true));
        QVERIFY(store.setPinned(id, false));

        QVERIFY(!store.note(id)->summary.pinned);
        QCOMPARE(store.note(id)->summary.folderId, store.defaultFolderId());
    }

    void deletingAFolderKeepsNotesPinnedFromIt() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        const QString work = store.createFolder(QStringLiteral("Work"));
        const QString pinned = store.createNote(work, contentWith(QStringLiteral("Pinned")));
        const QString old = store.createNote(work, contentWith(QStringLiteral("Pinned by an older version")));
        QVERIFY(store.setPinned(pinned, true));
        {
            // Older versions left a pinned note in its folder.
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("old"));
            db.setDatabaseName(dbPath());
            QVERIFY(db.open());
            QSqlQuery query(db);
            query.prepare(QStringLiteral("UPDATE notes SET pinned = 1 WHERE id = ?"));
            query.addBindValue(old);
            QVERIFY(query.exec());
            query.finish();
            db.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("old"));

        QVERIFY(store.deleteFolder(work));

        for (const QString& id : {pinned, old}) {
            QVERIFY(!store.note(id)->summary.isDeleted());
            QVERIFY(store.note(id)->summary.pinned);
            QCOMPARE(store.note(id)->summary.folderId, store.defaultFolderId());
        }
    }

    void readsTagsFromText() {
        NoteStore store(dbPath());
        QVERIFY(store.open());
        store.createNote(store.defaultFolderId(), contentWith(QStringLiteral("Trip\n#Travel and #food")));

        QCOMPARE(store.notes().first().tags, QStringList({QStringLiteral("travel"), QStringLiteral("food")}));
    }

    void secondConnectionNoticesCommitsOfFirst() {
        NoteStore writer(dbPath());
        NoteStore reader(dbPath());
        QVERIFY(writer.open());
        QVERIFY(reader.open());
        QSignalSpy changed(&reader, &NoteStore::changed);
        QVERIFY(!reader.checkForExternalChanges());

        writer.createNote(writer.defaultFolderId(), contentWith(QStringLiteral("From another process")));

        QVERIFY(reader.checkForExternalChanges());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(reader.notes().first().title, QStringLiteral("From another process"));
    }

    void secondConnectionsStaleSaveIsRefused() {
        NoteStore first(dbPath());
        NoteStore second(dbPath());
        QVERIFY(first.open());
        QVERIFY(second.open());
        const QString id = first.createNote(first.defaultFolderId(), contentWith(QStringLiteral("Shared")));

        QCOMPARE(first.saveNote(id, 1, contentWith(QStringLiteral("First wins"))).result, SaveResult::Saved);
        const SaveOutcome late = second.saveNote(id, 1, contentWith(QStringLiteral("Second is late")));

        QCOMPARE(late.result, SaveResult::Conflict);
        QCOMPARE(second.note(id)->summary.title, QStringLiteral("First wins"));
    }

    void reportsMissingNote() {
        NoteStore store(dbPath());
        QVERIFY(store.open());

        QCOMPARE(store.saveNote(QStringLiteral("nope"), 1, contentWith(QStringLiteral("x"))).result,
                 SaveResult::NotFound);
    }
};

QTEST_GUILESS_MAIN(NoteStoreTest)
#include "NoteStore.test.moc"
