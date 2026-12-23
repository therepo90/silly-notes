#include "core/NoteStore.h"

#include "core/LogCategories.h"
#include "core/NoteText.h"

#include <QElapsedTimer>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {

// 2: the default folder was renamed "Recent"; 3: it is "Notes" again (ADR 0012).
constexpr int kSchemaVersion = 3;
constexpr auto kDefaultFolderName = "Notes";
constexpr auto kRenamedDefaultFolderName = "Recent";
// How long a connection waits for another process's write lock before giving up.
constexpr auto kConnectOptions = "QSQLITE_BUSY_TIMEOUT=5000";

QString newId() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

qint64 nowMs() {
    return QDateTime::currentMSecsSinceEpoch();
}

// A null QString would bind as SQL NULL; the text columns are NOT NULL.
QString text(const QString& value) {
    return value.isNull() ? QStringLiteral("") : value;
}

QDateTime timeFrom(const QVariant& value) {
    return value.isNull() ? QDateTime() : QDateTime::fromMSecsSinceEpoch(value.toLongLong());
}

constexpr auto kSummaryColumns =
    "id, folder_id, title, snippet, plain, thumbnail, created, modified, deleted_at, pinned, revision";

NoteSummary summaryFrom(const QSqlQuery& query) {
    NoteSummary summary;
    summary.id = query.value(0).toString();
    summary.folderId = query.value(1).toString();
    summary.title = query.value(2).toString();
    summary.snippet = query.value(3).toString();
    summary.plainText = query.value(4).toString();
    summary.thumbnail = query.value(5).toString();
    summary.created = timeFrom(query.value(6));
    summary.modified = timeFrom(query.value(7));
    summary.deletedAt = timeFrom(query.value(8));
    summary.pinned = query.value(9).toBool();
    summary.revision = query.value(10).toLongLong();
    summary.tags = NoteText::hashtags(summary.plainText);
    return summary;
}

// Logs one write operation with its result and duration; ids only, never note content (global rules, "Logging").
// Reported once: by done(), or as a failure when the operation returns without calling it.
class OperationLog final {
public:
    OperationLog(const char* what, QString id) : m_what(what), m_id(std::move(id)) { m_timer.start(); }
    ~OperationLog() {
        if (!m_reported) {
            done(false);
        }
    }
    OperationLog(const OperationLog&) = delete;
    OperationLog& operator=(const OperationLog&) = delete;
    OperationLog(OperationLog&&) = delete;
    OperationLog& operator=(OperationLog&&) = delete;

    bool done(bool ok) const {
        if (m_reported) {
            return ok;
        }
        m_reported = true;
        if (ok) {
            qCInfo(lcStore).noquote() << m_what << m_id << "ok in" << m_timer.elapsed() << "ms";
        } else {
            qCWarning(lcStore).noquote() << m_what << m_id << "FAILED after" << m_timer.elapsed() << "ms";
        }
        return ok;
    }

private:
    const char* m_what;
    QString m_id;
    QElapsedTimer m_timer;
    mutable bool m_reported = false;
};

} // namespace

NoteStore::NoteStore(QString databasePath, QObject* parent)
    : QObject(parent), m_path(std::move(databasePath)),
      m_connectionName(QStringLiteral("sillynotes-") + newId()) {
    connect(&m_watchTimer, &QTimer::timeout, this, &NoteStore::checkForExternalChanges);
}

NoteStore::~NoteStore() {
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isValid()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

QSqlDatabase NoteStore::database() const {
    return QSqlDatabase::database(m_connectionName, false);
}

void NoteStore::fail(const QString& what, const QString& error) {
    m_lastError = what + QStringLiteral(": ") + error;
    qCWarning(lcStore).noquote() << m_lastError;
}

bool NoteStore::exec(const QString& sql) {
    QSqlQuery query(database());
    if (!query.exec(sql)) {
        fail(sql, query.lastError().text());
        return false;
    }
    return true;
}

bool NoteStore::open() {
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_path);
    db.setConnectOptions(QString::fromLatin1(kConnectOptions));
    if (!db.open()) {
        fail(QStringLiteral("open ") + m_path, db.lastError().text());
        return false;
    }
    // WAL: readers never block the writer, so a second window or process can read while one saves.
    if (!exec(QStringLiteral("PRAGMA journal_mode=WAL")) || !createSchema()) {
        return false;
    }
    m_dataVersion = dataVersion();
    qCInfo(lcStore).noquote() << "opened" << m_path;
    return true;
}

bool NoteStore::createSchema() {
    // IMMEDIATE takes the write lock at once, so two processes starting together create the schema only once.
    if (!exec(QStringLiteral("BEGIN IMMEDIATE"))) {
        return false;
    }
    QSqlQuery versionQuery(database());
    const int previousVersion = versionQuery.exec(QStringLiteral("PRAGMA user_version")) && versionQuery.next()
                                    ? versionQuery.value(0).toInt()
                                    : 0;
    versionQuery.finish();
    const bool ok =
        exec(QStringLiteral("CREATE TABLE IF NOT EXISTS folders ("
                            "id TEXT PRIMARY KEY, name TEXT NOT NULL, position INTEGER NOT NULL DEFAULT 0, "
                            "created INTEGER NOT NULL)")) &&
        exec(QStringLiteral("CREATE TABLE IF NOT EXISTS notes ("
                            "id TEXT PRIMARY KEY, folder_id TEXT NOT NULL, html TEXT NOT NULL, plain TEXT NOT NULL, "
                            "title TEXT NOT NULL, snippet TEXT NOT NULL, thumbnail TEXT NOT NULL DEFAULT '', "
                            "pinned INTEGER NOT NULL DEFAULT 0, created INTEGER NOT NULL, modified INTEGER NOT NULL, "
                            "deleted_at INTEGER, revision INTEGER NOT NULL DEFAULT 1)")) &&
        exec(QStringLiteral("PRAGMA user_version=%1").arg(kSchemaVersion));
    if (!ok) {
        exec(QStringLiteral("ROLLBACK"));
        return false;
    }
    if (previousVersion == 2) {
        // Schema 2 called the default folder "Recent"; it is "Notes" again.
        QSqlQuery rename(database());
        rename.prepare(QStringLiteral("UPDATE folders SET name = ? WHERE name = ? AND position = 0"));
        rename.addBindValue(QString::fromLatin1(kDefaultFolderName));
        rename.addBindValue(QString::fromLatin1(kRenamedDefaultFolderName));
        if (rename.exec() && rename.numRowsAffected() > 0) {
            qCInfo(lcStore) << "renamed the default folder to" << kDefaultFolderName;
        }
    }
    QSqlQuery count(database());
    const bool noFolders =
        count.exec(QStringLiteral("SELECT COUNT(*) FROM folders")) && count.next() && count.value(0).toInt() == 0;
    count.finish(); // an open statement would keep COMMIT from finishing
    if (noFolders) {
        QSqlQuery insert(database());
        insert.prepare(QStringLiteral("INSERT INTO folders (id, name, position, created) VALUES (?, ?, 0, ?)"));
        insert.addBindValue(newId());
        insert.addBindValue(QString::fromLatin1(kDefaultFolderName));
        insert.addBindValue(nowMs());
        if (!insert.exec()) {
            fail(QStringLiteral("create default folder"), insert.lastError().text());
            exec(QStringLiteral("ROLLBACK"));
            return false;
        }
    }
    return exec(QStringLiteral("COMMIT"));
}

void NoteStore::startWatching(int intervalMs) {
    m_watchTimer.start(intervalMs);
}

qint64 NoteStore::dataVersion() const {
    // Changes whenever another connection commits; our own commits do not change it.
    QSqlQuery query(database());
    if (query.exec(QStringLiteral("PRAGMA data_version")) && query.next()) {
        return query.value(0).toLongLong();
    }
    return -1;
}

bool NoteStore::checkForExternalChanges() {
    const qint64 version = dataVersion();
    if (version == m_dataVersion) {
        return false;
    }
    m_dataVersion = version;
    qCDebug(lcStore) << "another connection committed; data_version" << version;
    emit changed();
    return true;
}

QList<Folder> NoteStore::folders() const {
    QList<Folder> result;
    QSqlQuery query(database());
    query.exec(QStringLiteral("SELECT id, name, position FROM folders ORDER BY position, created"));
    while (query.next()) {
        result.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toInt()});
    }
    return result;
}

QString NoteStore::defaultFolderId() const {
    const QList<Folder> all = folders();
    return all.isEmpty() ? QString() : all.first().id;
}

bool NoteStore::folderExists(const QString& id) const {
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT 1 FROM folders WHERE id = ?"));
    query.addBindValue(id);
    return query.exec() && query.next();
}

QString NoteStore::createFolder(const QString& name) {
    const QString id = newId();
    const OperationLog log("create folder", id);
    QSqlQuery query(database());
    query.prepare(QStringLiteral("INSERT INTO folders (id, name, position, created) "
                                 "VALUES (?, ?, (SELECT COALESCE(MAX(position), 0) + 1 FROM folders), ?)"));
    query.addBindValue(id);
    query.addBindValue(name.trimmed());
    query.addBindValue(nowMs());
    if (!query.exec()) {
        fail(QStringLiteral("create folder"), query.lastError().text());
        log.done(false);
        return {};
    }
    log.done(true);
    emit changed();
    return id;
}

bool NoteStore::isDefaultFolder(const QString& id) const {
    return !id.isEmpty() && id == defaultFolderId();
}

bool NoteStore::renameFolder(const QString& id, const QString& name) {
    const OperationLog log("rename folder", id);
    if (isDefaultFolder(id)) {
        qCWarning(lcStore).noquote() << "the default folder cannot be renamed";
        return false;
    }
    QSqlQuery query(database());
    query.prepare(QStringLiteral("UPDATE folders SET name = ? WHERE id = ?"));
    query.addBindValue(name.trimmed());
    query.addBindValue(id);
    if (!log.done(query.exec() && query.numRowsAffected() == 1)) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

bool NoteStore::deleteFolder(const QString& id) {
    const OperationLog log("delete folder", id);
    if (isDefaultFolder(id)) {
        qCWarning(lcStore).noquote() << "the default folder cannot be deleted";
        return false;
    }
    if (!exec(QStringLiteral("BEGIN IMMEDIATE"))) {
        return false;
    }
    // Pinned notes from before ADR 0016 still name the folder they were in; they must survive it.
    QSqlQuery keepPinned(database());
    keepPinned.prepare(QStringLiteral("UPDATE notes SET folder_id = ? "
                                      "WHERE folder_id = ? AND pinned = 1 AND deleted_at IS NULL"));
    keepPinned.addBindValue(defaultFolderId());
    keepPinned.addBindValue(id);
    QSqlQuery trash(database());
    trash.prepare(QStringLiteral("UPDATE notes SET deleted_at = ? "
                                 "WHERE folder_id = ? AND deleted_at IS NULL"));
    trash.addBindValue(nowMs());
    trash.addBindValue(id);
    QSqlQuery remove(database());
    remove.prepare(QStringLiteral("DELETE FROM folders WHERE id = ?"));
    remove.addBindValue(id);
    if (!keepPinned.exec() || !trash.exec() || !remove.exec() || remove.numRowsAffected() != 1) {
        exec(QStringLiteral("ROLLBACK"));
        return false;
    }
    if (!log.done(exec(QStringLiteral("COMMIT")))) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

QList<NoteSummary> NoteStore::notes() const {
    QList<NoteSummary> result;
    QSqlQuery query(database());
    query.exec(QStringLiteral("SELECT %1 FROM notes ORDER BY modified DESC").arg(QLatin1StringView(kSummaryColumns)));
    while (query.next()) {
        result.append(summaryFrom(query));
    }
    return result;
}

std::optional<Note> NoteStore::note(const QString& id) const {
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT %1, html FROM notes WHERE id = ?").arg(QLatin1StringView(kSummaryColumns)));
    query.addBindValue(id);
    if (!query.exec() || !query.next()) {
        return std::nullopt;
    }
    return Note{summaryFrom(query), query.value(11).toString()};
}

QString NoteStore::createNote(const QString& folderId, const NoteContent& content) {
    const QString id = newId();
    const OperationLog log("create note", id);
    const qint64 now = nowMs();
    QSqlQuery query(database());
    query.prepare(QStringLiteral("INSERT INTO notes (id, folder_id, html, plain, title, snippet, thumbnail, created, "
                                 "modified, revision) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 1)"));
    query.addBindValue(id);
    query.addBindValue(folderId);
    query.addBindValue(text(content.html));
    query.addBindValue(text(content.plainText));
    query.addBindValue(text(content.title));
    query.addBindValue(text(content.snippet));
    query.addBindValue(text(content.thumbnail));
    query.addBindValue(now);
    query.addBindValue(now);
    if (!query.exec()) {
        fail(QStringLiteral("create note"), query.lastError().text());
        log.done(false);
        return {};
    }
    log.done(true);
    emit changed();
    return id;
}

SaveOutcome NoteStore::saveNote(const QString& id, qint64 baseRevision, const NoteContent& content) {
    QElapsedTimer timer;
    timer.start();
    QSqlQuery query(database());
    // Only the revision the editor started from may be replaced; a note in Recently Deleted is not edited.
    query.prepare(QStringLiteral("UPDATE notes SET html = ?, plain = ?, title = ?, snippet = ?, thumbnail = ?, "
                                 "modified = ?, revision = revision + 1 "
                                 "WHERE id = ? AND revision = ? AND deleted_at IS NULL"));
    query.addBindValue(text(content.html));
    query.addBindValue(text(content.plainText));
    query.addBindValue(text(content.title));
    query.addBindValue(text(content.snippet));
    query.addBindValue(text(content.thumbnail));
    query.addBindValue(nowMs());
    query.addBindValue(id);
    query.addBindValue(baseRevision);
    if (!query.exec()) {
        fail(QStringLiteral("save note"), query.lastError().text());
        return {SaveResult::Failed, baseRevision};
    }
    if (query.numRowsAffected() == 1) {
        qCInfo(lcStore).noquote() << "save note" << id << "revision" << baseRevision + 1 << "("
                                  << content.html.size() << "chars of HTML) in" << timer.elapsed() << "ms";
        emit changed();
        return {SaveResult::Saved, baseRevision + 1};
    }
    const std::optional<Note> current = note(id);
    if (!current) {
        qCWarning(lcStore).noquote() << "save note" << id << "refused: the note no longer exists";
        return {SaveResult::NotFound, baseRevision};
    }
    qCWarning(lcStore).noquote() << "save note" << id << "refused: revision" << baseRevision << "is stale, now"
                                 << current->summary.revision << (current->summary.isDeleted() ? "(deleted)" : "");
    return {SaveResult::Conflict, current->summary.revision};
}

bool NoteStore::moveNote(const QString& id, const QString& folderId) {
    const OperationLog log("move note", id);
    if (!folderExists(folderId)) {
        return false;
    }
    QSqlQuery query(database());
    query.prepare(QStringLiteral("UPDATE notes SET folder_id = ?, pinned = 0 WHERE id = ?"));
    query.addBindValue(folderId);
    query.addBindValue(id);
    if (!query.exec() || query.numRowsAffected() != 1) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

bool NoteStore::setPinned(const QString& id, bool pinned) {
    const OperationLog log("pin note", id);
    QSqlQuery query(database());
    query.prepare(QStringLiteral("UPDATE notes SET pinned = ?, folder_id = ? WHERE id = ?"));
    query.addBindValue(pinned ? 1 : 0);
    query.addBindValue(defaultFolderId());
    query.addBindValue(id);
    if (!query.exec() || query.numRowsAffected() != 1) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

bool NoteStore::trashNote(const QString& id) {
    const OperationLog log("trash note", id);
    QSqlQuery query(database());
    query.prepare(QStringLiteral("UPDATE notes SET deleted_at = ?, pinned = 0 "
                                 "WHERE id = ? AND deleted_at IS NULL"));
    query.addBindValue(nowMs());
    query.addBindValue(id);
    if (!query.exec() || query.numRowsAffected() != 1) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

bool NoteStore::restoreNote(const QString& id) {
    const OperationLog log("restore note", id);
    const std::optional<Note> current = note(id);
    if (!current || !current->summary.isDeleted()) {
        return false;
    }
    const QString folderId =
        folderExists(current->summary.folderId) ? current->summary.folderId : defaultFolderId();
    QSqlQuery query(database());
    query.prepare(QStringLiteral("UPDATE notes SET deleted_at = NULL, folder_id = ? "
                                 "WHERE id = ? AND deleted_at IS NOT NULL"));
    query.addBindValue(folderId);
    query.addBindValue(id);
    if (!query.exec() || query.numRowsAffected() != 1) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

bool NoteStore::deleteNotePermanently(const QString& id) {
    const OperationLog log("delete note permanently", id);
    QSqlQuery query(database());
    query.prepare(QStringLiteral("DELETE FROM notes WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec() || query.numRowsAffected() != 1) {
        return false;
    }
    log.done(true);
    emit changed();
    return true;
}

int NoteStore::emptyTrash() {
    const OperationLog log("empty trash", QString());
    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("DELETE FROM notes WHERE deleted_at IS NOT NULL"))) {
        fail(QStringLiteral("empty trash"), query.lastError().text());
        return 0;
    }
    const int removed = query.numRowsAffected();
    log.done(true);
    qCInfo(lcStore) << "empty trash removed" << removed << "notes";
    if (removed > 0) {
        emit changed();
    }
    return removed;
}
