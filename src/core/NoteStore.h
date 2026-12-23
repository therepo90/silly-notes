#pragma once

#include "core/NoteModels.h"

#include <QObject>
#include <QSqlDatabase>
#include <QTimer>

#include <optional>

// All notes and folders in one SQLite file (ADR 0003). Several windows and several SillyNotes processes may use the
// same file at once: SQLite serialises the writes, every save names the revision it started from (a stale save is
// refused as a Conflict instead of overwriting), and `checkForExternalChanges` notices commits of other connections.
// The revision counts content saves only: moving, pinning or deleting a note does not make an open editor stale
// (a save into a note that went to Recently Deleted is refused anyway).
class NoteStore final : public QObject {
    Q_OBJECT

public:
    explicit NoteStore(QString databasePath, QObject* parent = nullptr);
    ~NoteStore() override;

    NoteStore(const NoteStore&) = delete;
    NoteStore& operator=(const NoteStore&) = delete;

    // Opens (and on first use creates) the database and its default folder. False with `lastError()` on failure.
    bool open();
    // Polls for other connections' commits every `intervalMs` and emits `changed()` when there were some.
    void startWatching(int intervalMs);
    QString lastError() const { return m_lastError; }
    QString databasePath() const { return m_path; }

    QList<Folder> folders() const;
    // The first folder, "Notes": new notes without a folder go there; it cannot be renamed or deleted.
    QString defaultFolderId() const;
    bool isDefaultFolder(const QString& id) const;
    QString createFolder(const QString& name);
    bool renameFolder(const QString& id, const QString& name);
    // Moves the folder's notes to Recently Deleted, then removes the folder. Pinned notes are not in it: they stay.
    bool deleteFolder(const QString& id);

    // Every note, the ones in Recently Deleted included.
    QList<NoteSummary> notes() const;
    std::optional<Note> note(const QString& id) const;
    QString createNote(const QString& folderId, const NoteContent& content);
    SaveOutcome saveNote(const QString& id, qint64 baseRevision, const NoteContent& content);
    // Pinned works like a folder (ADR 0016): moving a note to a folder unpins it; pinning takes it out of its
    // folder, and unpinning puts it into the default one.
    bool moveNote(const QString& id, const QString& folderId);
    bool setPinned(const QString& id, bool pinned);
    bool trashNote(const QString& id);
    // Back to its folder, or to the default folder when that folder is gone.
    bool restoreNote(const QString& id);
    bool deleteNotePermanently(const QString& id);
    int emptyTrash();

    // True (and `changed()` emitted) when another connection committed since the last check.
    bool checkForExternalChanges();

signals:
    void changed();

private:
    QSqlDatabase database() const;
    bool exec(const QString& sql);
    bool createSchema();
    bool folderExists(const QString& id) const;
    qint64 dataVersion() const;
    void fail(const QString& what, const QString& error);

    QString m_path;
    QString m_connectionName;
    QString m_lastError;
    QTimer m_watchTimer;
    qint64 m_dataVersion = -1;
};
