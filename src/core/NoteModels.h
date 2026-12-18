#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

struct Folder {
    QString id;
    QString name;
    int position = 0;
};

// Everything the sidebar and the note list need; the HTML is loaded only for the open note.
struct NoteSummary {
    QString id;
    QString folderId;
    QString title;
    QString snippet;
    QString plainText;
    QString thumbnail; // attachment name of the first image, empty when the note has none
    QStringList tags;  // lower case, without '#'
    QDateTime created;
    QDateTime modified;
    QDateTime deletedAt; // invalid while the note is not in Recently Deleted
    bool pinned = false;
    qint64 revision = 0;

    bool isDeleted() const { return deletedAt.isValid(); }
};

struct Note {
    NoteSummary summary;
    QString html;
};

// What is derived from a note's document when it is saved; the store keeps it next to the HTML.
struct NoteContent {
    QString html;
    QString plainText;
    QString title;
    QString snippet;
    QString thumbnail;
};

enum class SaveResult {
    Saved,
    Conflict, // someone else saved (or deleted) the note since the given revision: nothing was written
    NotFound,
    Failed,
};

struct SaveOutcome {
    SaveResult result = SaveResult::Failed;
    qint64 revision = 0; // the note's revision after a successful save
};
