#include "ui/NoteTree.h"

#include "ui/Theme.h"

#include <QContextMenuEvent>
#include <QHeaderView>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace {

constexpr int kKindRole = Qt::UserRole + 1;
constexpr int kIdRole = Qt::UserRole + 2;
constexpr int kHeaderHeight = 30;
constexpr int kNoteHeight = 32;
constexpr int kHeaderIndent = 10;
constexpr int kNoteIndent = 14;
constexpr int kButtonSize = 22;
constexpr auto kTrashKey = "trash";

const QColor kHeaderText(0x80, 0x80, 0x85);
const QColor kRowSelected(0xE4, 0xE4, 0xE7);
const QColor kRowHovered(0xEE, 0xEE, 0xF0);

bool matches(const NoteSummary& note, const QString& query) {
    return note.title.contains(query, Qt::CaseInsensitive) || note.plainText.contains(query, Qt::CaseInsensitive);
}

void drawChevron(QPainter& painter, const QPointF& center, bool open) {
    QPainterPath path;
    if (open) {
        path.moveTo(center + QPointF(-3.5, -1.5));
        path.lineTo(center + QPointF(0, 2));
        path.lineTo(center + QPointF(3.5, -1.5));
    } else {
        path.moveTo(center + QPointF(-1.5, -3.5));
        path.lineTo(center + QPointF(2, 0));
        path.lineTo(center + QPointF(-1.5, 3.5));
    }
    painter.drawPath(path);
}

void drawDots(QPainter& painter, const QRect& rect) {
    painter.setBrush(painter.pen().color());
    const QPointF c = QRectF(rect).center();
    for (const qreal dx : {-5.0, 0.0, 5.0}) {
        painter.drawEllipse(c + QPointF(dx, 0), 1.3, 1.3);
    }
    painter.setBrush(Qt::NoBrush);
}

void drawPlus(QPainter& painter, const QRect& rect) {
    const QPointF c = QRectF(rect).center();
    painter.drawLine(c + QPointF(-4.5, 0), c + QPointF(4.5, 0));
    painter.drawLine(c + QPointF(0, -4.5), c + QPointF(0, 4.5));
}

} // namespace

NoteTree::NoteTree(QWidget* parent) : QTreeWidget(parent) {
    setColumnCount(1);
    header()->hide();
    setRootIsDecorated(false);
    setIndentation(0);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    setExpandsOnDoubleClick(false);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setFocusPolicy(Qt::StrongFocus);
    m_collapsed.insert(QString::fromLatin1(kTrashKey));

    connect(this, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current) {
        if (!m_rebuilding && current && kindOf(current) == RowKind::Note) {
            emit noteSelected(idOf(current));
        }
    });
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) {
        if (!m_rebuilding) {
            m_collapsed.remove(folderKey(item));
        }
    });
    connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) {
        if (!m_rebuilding) {
            m_collapsed.insert(folderKey(item));
        }
    });
}

NoteTree::RowKind NoteTree::kindOf(const QTreeWidgetItem* item) {
    return static_cast<RowKind>(item->data(0, kKindRole).toInt());
}

QString NoteTree::idOf(const QTreeWidgetItem* item) {
    return item->data(0, kIdRole).toString();
}

QString NoteTree::folderKey(const QTreeWidgetItem* item) const {
    return kindOf(item) == RowKind::Trash ? QString::fromLatin1(kTrashKey) : idOf(item);
}

QString NoteTree::titleOf(const NoteSummary& note) {
    return note.title.isEmpty() ? QStringLiteral("New Note") : note.title;
}

void NoteTree::rebuild(const QList<Folder>& folders, const QList<NoteSummary>& notes, const QString& query) {
    const QString selected = selectedNoteId();
    const QString selectedFolder = currentItem() && kindOf(currentItem()) != RowKind::Note ? idOf(currentItem())
                                                                                          : QString();
    m_rebuilding = true;
    clear();

    QList<NoteSummary> sorted = notes;
    std::stable_sort(sorted.begin(), sorted.end(), [](const NoteSummary& a, const NoteSummary& b) {
        if (a.isDeleted() || b.isDeleted()) {
            return a.deletedAt > b.deletedAt;
        }
        if (a.pinned != b.pinned) {
            return a.pinned;
        }
        return a.modified > b.modified;
    });

    const bool searching = !query.isEmpty();
    const auto addRow = [](QTreeWidgetItem* parent, RowKind kind, const QString& id, const QString& text, int height) {
        auto* item = new QTreeWidgetItem(parent, {text});
        item->setData(0, kKindRole, static_cast<int>(kind));
        item->setData(0, kIdRole, id);
        item->setSizeHint(0, QSize(0, height));
        return item;
    };

    for (const Folder& folder : folders) {
        auto* header = new QTreeWidgetItem(this, {folder.name});
        header->setData(0, kKindRole, static_cast<int>(RowKind::Folder));
        header->setData(0, kIdRole, folder.id);
        header->setSizeHint(0, QSize(0, kHeaderHeight));
        for (const NoteSummary& note : std::as_const(sorted)) {
            if (!note.isDeleted() && note.folderId == folder.id && (!searching || matches(note, query))) {
                addRow(header, RowKind::Note, note.id, titleOf(note), kNoteHeight);
            }
        }
        header->setHidden(searching && header->childCount() == 0);
        header->setExpanded(searching || !m_collapsed.contains(folder.id));
    }

    if (!searching) {
        auto* trash = new QTreeWidgetItem(this, {QStringLiteral("Recently Deleted")});
        trash->setData(0, kKindRole, static_cast<int>(RowKind::Trash));
        trash->setSizeHint(0, QSize(0, kHeaderHeight));
        for (const NoteSummary& note : std::as_const(sorted)) {
            if (note.isDeleted()) {
                addRow(trash, RowKind::Note, note.id, titleOf(note), kNoteHeight);
            }
        }
        trash->setExpanded(!m_collapsed.contains(QString::fromLatin1(kTrashKey)));
    }

    if (QTreeWidgetItem* item = noteItem(selected)) {
        setCurrentItem(item);
    } else if (!selectedFolder.isEmpty()) {
        for (int i = 0; i < topLevelItemCount(); ++i) {
            if (idOf(topLevelItem(i)) == selectedFolder) {
                setCurrentItem(topLevelItem(i));
            }
        }
    }
    m_rebuilding = false;
}

QTreeWidgetItem* NoteTree::noteItem(const QString& id) const {
    if (id.isEmpty()) {
        return nullptr;
    }
    for (QTreeWidgetItemIterator it(const_cast<NoteTree*>(this)); *it; ++it) {
        if (kindOf(*it) == RowKind::Note && idOf(*it) == id) {
            return *it;
        }
    }
    return nullptr;
}

void NoteTree::selectNote(const QString& id) {
    QTreeWidgetItem* item = noteItem(id);
    if (!item || currentItem() == item) {
        return;
    }
    const bool wasRebuilding = m_rebuilding;
    m_rebuilding = true; // selecting from code is not the user choosing a note
    if (item->parent() && !item->parent()->isExpanded()) {
        item->parent()->setExpanded(true);
    }
    setCurrentItem(item);
    scrollToItem(item);
    m_rebuilding = wasRebuilding;
}

QString NoteTree::selectedNoteId() const {
    const QTreeWidgetItem* item = currentItem();
    return item && kindOf(item) == RowKind::Note ? idOf(item) : QString();
}

QString NoteTree::selectedFolderId() const {
    const QTreeWidgetItem* item = currentItem();
    if (!item) {
        return {};
    }
    if (kindOf(item) == RowKind::Note) {
        item = item->parent();
    }
    return item && kindOf(item) == RowKind::Folder ? idOf(item) : QString();
}

QStringList NoteTree::noteIds(bool inTrash) const {
    QStringList ids;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        const QTreeWidgetItem* group = topLevelItem(i);
        if ((kindOf(group) == RowKind::Trash) != inTrash || group->isHidden()) {
            continue;
        }
        for (int j = 0; j < group->childCount(); ++j) {
            ids.append(idOf(group->child(j)));
        }
    }
    return ids;
}

void NoteTree::setFolderExpanded(const QString& folderId, bool expanded) {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* group = topLevelItem(i);
        if (folderKey(group) == folderId || (folderId.isEmpty() && kindOf(group) == RowKind::Trash)) {
            group->setExpanded(expanded);
        }
    }
}

QRect NoteTree::moreRect(const QRect& row) const {
    return {row.right() - kButtonSize - 6, row.center().y() - kButtonSize / 2 + 1, kButtonSize, kButtonSize};
}

QRect NoteTree::plusRect(const QRect& row) const {
    return moreRect(row).translated(-kButtonSize - 2, 0);
}

void NoteTree::drawBranches(QPainter*, const QRect&, const QModelIndex&) const {}

void NoteTree::drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const QTreeWidgetItem* item = itemFromIndex(index);
    if (!item) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QRect row = option.rect.adjusted(6, 1, -6, -1);
    const bool selected = selectionModel() && selectionModel()->isSelected(index);
    const bool hovered = m_hovered == index;
    const RowKind kind = kindOf(item);
    QFont font = this->font();

    if (kind == RowKind::Note) {
        if (selected || hovered) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? kRowSelected : kRowHovered);
            painter->drawRoundedRect(QRectF(row), 8, 8);
        }
        const int right = selected || hovered ? moreRect(row).left() - 4 : row.right() - 8;
        const QRect text(row.left() + kNoteIndent, row.top(), right - row.left() - kNoteIndent, row.height());
        painter->setFont(font);
        painter->setPen(Theme::kText);
        painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(font).elidedText(item->text(0), Qt::ElideRight, text.width()));
        if (selected || hovered) {
            painter->setPen(QPen(Theme::kSecondaryText, 1));
            drawDots(*painter, moreRect(row));
        }
    } else {
        font.setBold(true);
        painter->setFont(font);
        painter->setPen(kHeaderText);
        const QFontMetrics metrics(font);
        const QRect text = row.adjusted(kHeaderIndent, 4, 0, 0);
        const QString label = metrics.elidedText(item->text(0), Qt::ElideRight, row.width() - 90);
        painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, label);
        painter->setPen(QPen(kHeaderText, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const int chevronX = text.left() + metrics.horizontalAdvance(label) + 10;
        drawChevron(*painter, QPointF(chevronX, text.center().y() + 1), item->isExpanded());
        if (hovered || selected) {
            painter->setPen(QPen(Theme::kSecondaryText, 1.4, Qt::SolidLine, Qt::RoundCap));
            drawDots(*painter, moreRect(row));
            if (kind == RowKind::Folder) {
                drawPlus(*painter, plusRect(row));
            }
        }
    }
    painter->restore();
}

void NoteTree::mousePressEvent(QMouseEvent* event) {
    QTreeWidgetItem* item = itemAt(event->position().toPoint());
    if (!item || event->button() != Qt::LeftButton) {
        QTreeWidget::mousePressEvent(event);
        return;
    }
    const QRect row = visualItemRect(item).adjusted(6, 1, -6, -1);
    const QPoint pos = event->position().toPoint();
    const RowKind kind = kindOf(item);
    if (moreRect(row).contains(pos)) {
        setCurrentItem(item);
        emit menuRequested(kind, idOf(item), viewport()->mapToGlobal(moreRect(row).bottomLeft()));
        return;
    }
    if (kind == RowKind::Folder && plusRect(row).contains(pos)) {
        emit newNoteRequested(idOf(item));
        return;
    }
    if (kind != RowKind::Note) {
        setCurrentItem(item);
        item->setExpanded(!item->isExpanded()); // a header folds open and closed on a click
        return;
    }
    QTreeWidget::mousePressEvent(event);
}

void NoteTree::mouseMoveEvent(QMouseEvent* event) {
    const QModelIndex index = indexAt(event->position().toPoint());
    if (index != m_hovered) {
        m_hovered = index;
        viewport()->update();
    }
    QTreeWidget::mouseMoveEvent(event);
}

void NoteTree::leaveEvent(QEvent* event) {
    m_hovered = QModelIndex();
    viewport()->update();
    QTreeWidget::leaveEvent(event);
}

void NoteTree::contextMenuEvent(QContextMenuEvent* event) {
    QTreeWidgetItem* item = itemAt(event->pos());
    if (item) {
        setCurrentItem(item);
        emit menuRequested(kindOf(item), idOf(item), event->globalPos());
    } else {
        // Empty space: the menu for the whole list (New Folder).
        emit menuRequested(RowKind::Folder, QString(), event->globalPos());
    }
}
