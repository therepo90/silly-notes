#pragma once

#include "core/NoteModels.h"

#include <QSet>
#include <QTreeWidget>

// The left column, like the session list of Claude Code: each folder is a small grey header that folds open and
// closed, its notes are listed under it, and Recently Deleted comes last (folded). A row shows "…" (its menu) when
// the mouse is over it or it is selected; a folder header also shows "+" (new note in that folder).
class NoteTree final : public QTreeWidget {
    Q_OBJECT

public:
    enum class RowKind { Folder, Trash, Note };

    explicit NoteTree(QWidget* parent = nullptr);

    // Rebuilds the rows; a non-empty query shows only matching notes (and opens their folders).
    void rebuild(const QList<Folder>& folders, const QList<NoteSummary>& notes, const QString& query);
    void selectNote(const QString& id);
    QString selectedNoteId() const;
    // The folder of the selected row (a folder header or a note), empty when there is none.
    QString selectedFolderId() const;
    // Notes in the order they are shown; `inTrash` picks Recently Deleted instead of the folders.
    QStringList noteIds(bool inTrash) const;
    void setFolderExpanded(const QString& folderId, bool expanded);

    static QString titleOf(const NoteSummary& note);

signals:
    void noteSelected(const QString& id);
    // The row's menu: from a right click or from its "…".
    void menuRequested(RowKind kind, const QString& id, const QPoint& globalPos);
    void newNoteRequested(const QString& folderId);

protected:
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void drawBranches(QPainter* painter, const QRect& rect, const QModelIndex& index) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    static RowKind kindOf(const QTreeWidgetItem* item);
    static QString idOf(const QTreeWidgetItem* item);
    QRect moreRect(const QRect& row) const;
    QRect plusRect(const QRect& row) const;
    QTreeWidgetItem* noteItem(const QString& id) const;
    QString folderKey(const QTreeWidgetItem* item) const;

    QSet<QString> m_collapsed; // folders the user folded (Recently Deleted starts folded)
    QPersistentModelIndex m_hovered;
    bool m_rebuilding = false;
};
