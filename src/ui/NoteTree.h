#pragma once

#include "core/NoteModels.h"

#include <QPersistentModelIndex>
#include <QSet>
#include <QTreeWidget>

// The left column, like the session list of Claude Code (ADR 0007, 0012): Pinned (pinned notes of every folder),
// Recent (the last edited notes, a view, not a folder), then each folder as a small grey header that folds open and
// closed with its notes under it, and Recently Deleted last (folded). A row shows "…" (its menu) when the mouse is
// over it or it is selected; a folder header also shows "+" (new note in that folder). Notes can be dragged onto a
// folder, Pinned or Recently Deleted.
class NoteTree final : public QTreeWidget {
    Q_OBJECT

public:
    enum class RowKind { Pinned, Recent, Folder, Trash, Note };

    static constexpr int kRecentCount = 5;
    static constexpr auto kNoteMimeType = "application/x-sillynotes-note-id";

    explicit NoteTree(QWidget* parent = nullptr);

    // Rebuilds the rows; a non-empty query shows only matching notes (and opens their folders).
    void rebuild(const QList<Folder>& folders, const QList<NoteSummary>& notes, const QString& query);
    void selectNote(const QString& id);
    QString selectedNoteId() const;
    // The folder of the selected row (a folder header or a note in a folder), empty when there is none.
    QString selectedFolderId() const;
    // Notes in the order they are shown (Pinned, then the folders; Recent repeats them and is left out);
    // `inTrash` picks Recently Deleted instead.
    QStringList noteIds(bool inTrash) const;
    QStringList pinnedNoteIds() const;
    QStringList recentNoteIds() const;
    void setFolderExpanded(const QString& folderId, bool expanded);
    // Interface size (ADR 0010): row heights, indents and buttons grow with it; rebuild() applies it to the rows.
    void setScale(double scale);
    // The background the rows are painted on (the sidebar's), also used by Qt where it fills the view itself.
    void setBackgroundColor(const QColor& color);

    static QString titleOf(const NoteSummary& note);

signals:
    void noteSelected(const QString& id);
    // The row's menu: from a right click or from its "…".
    void menuRequested(RowKind kind, const QString& id, const QPoint& globalPos);
    void newNoteRequested(const QString& folderId);
    // A note was dropped on a folder (`folderId`), on Pinned or on Recently Deleted (`folderId` empty).
    void noteDropped(const QString& noteId, RowKind target, const QString& folderId);

protected:
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void drawBranches(QPainter* painter, const QRect& rect, const QModelIndex& index) const override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    bool event(QEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    static RowKind kindOf(const QTreeWidgetItem* item);
    static QString idOf(const QTreeWidgetItem* item);
    QRect moreRect(const QRect& row) const;
    QRect plusRect(const QRect& row) const;
    QTreeWidgetItem* noteItem(const QString& id, const QString& preferredSection = {}) const;
    QString sectionKey(const QTreeWidgetItem* item) const;
    // The header a note dropped at `pos` would go to (folder, Pinned or Recently Deleted), or null.
    QTreeWidgetItem* dropTargetAt(const QPoint& pos) const;
    void applyColors();
    int px(int value) const;

    double m_scale = 1.0;
    QColor m_background;
    QSet<QString> m_collapsed; // sections the user folded (Recently Deleted starts folded)
    QPersistentModelIndex m_hovered;
    QPersistentModelIndex m_dropTarget;
    bool m_rebuilding = false;
};
