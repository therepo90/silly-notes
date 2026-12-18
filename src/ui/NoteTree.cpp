#include "ui/NoteTree.h"

#include "ui/Theme.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHeaderView>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>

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
constexpr auto kPinnedKey = "pinned";
constexpr auto kRecentKey = "recent";

const QColor kHeaderText(0x80, 0x80, 0x85);
const QColor kRowSelected(0xE4, 0xE4, 0xE7);
const QColor kRowHovered(0xEE, 0xEE, 0xF0);
const QColor kDropTarget(0xFB, 0xE6, 0x9E); // the accent, light: "drop here"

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
    // The expand animation paints the rows on the view's own (white) background first: that was the white flicker.
    setAnimated(false);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setFocusPolicy(Qt::StrongFocus);
    // Drag and drop of notes onto folders; the store moves them, the tree never moves its own rows.
    setDragEnabled(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setDropIndicatorShown(false);
    m_collapsed.insert(QString::fromLatin1(kTrashKey));

    connect(this, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* current) {
        if (!m_rebuilding && current && kindOf(current) == RowKind::Note) {
            emit noteSelected(idOf(current));
        }
    });
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) {
        if (!m_rebuilding) {
            m_collapsed.remove(sectionKey(item));
        }
    });
    connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) {
        if (!m_rebuilding) {
            m_collapsed.insert(sectionKey(item));
        }
    });
}

NoteTree::RowKind NoteTree::kindOf(const QTreeWidgetItem* item) {
    return static_cast<RowKind>(item->data(0, kKindRole).toInt());
}

QString NoteTree::idOf(const QTreeWidgetItem* item) {
    return item->data(0, kIdRole).toString();
}

QString NoteTree::sectionKey(const QTreeWidgetItem* item) const {
    switch (kindOf(item)) {
    case RowKind::Trash:
        return QString::fromLatin1(kTrashKey);
    case RowKind::Pinned:
        return QString::fromLatin1(kPinnedKey);
    case RowKind::Recent:
        return QString::fromLatin1(kRecentKey);
    case RowKind::Folder:
        return idOf(item);
    case RowKind::Note:
        return item->parent() ? sectionKey(item->parent()) : QString();
    }
    return idOf(item);
}

QString NoteTree::titleOf(const NoteSummary& note) {
    return note.title.isEmpty() ? QStringLiteral("New Note") : note.title;
}

void NoteTree::setBackgroundColor(const QColor& color) {
    m_background = color;
    applyColors();
}

void NoteTree::applyColors() {
    if (!m_background.isValid()) {
        return;
    }
    // Wherever Qt fills the view itself (empty space, a repaint before the rows), it uses the sidebar's grey.
    QPalette colors = palette();
    for (const QPalette::ColorRole role : {QPalette::Base, QPalette::AlternateBase, QPalette::Window}) {
        colors.setColor(role, m_background);
    }
    setPalette(colors);
    viewport()->setPalette(colors);
    viewport()->setAutoFillBackground(true);
}

bool NoteTree::event(QEvent* event) {
    const bool handled = QTreeWidget::event(event);
    // The style sets its own palette when it polishes the widget; ours goes on top of it.
    if (event->type() == QEvent::Polish || event->type() == QEvent::StyleChange) {
        applyColors();
    }
    return handled;
}

void NoteTree::rebuild(const QList<Folder>& folders, const QList<NoteSummary>& notes, const QString& query) {
    const QString selected = selectedNoteId();
    const QString selectedSection = currentItem() ? sectionKey(currentItem()) : QString();
    const QString selectedHeader = currentItem() && kindOf(currentItem()) != RowKind::Note ? sectionKey(currentItem())
                                                                                          : QString();
    const int scroll = verticalScrollBar()->value();
    // One repaint at the end instead of an empty tree and then the rows (another source of flicker).
    setUpdatesEnabled(false);
    m_rebuilding = true;
    clear();

    QList<NoteSummary> sorted = notes;
    std::stable_sort(sorted.begin(), sorted.end(), [](const NoteSummary& a, const NoteSummary& b) {
        if (a.isDeleted() || b.isDeleted()) {
            return a.deletedAt > b.deletedAt;
        }
        return a.modified > b.modified;
    });

    const bool searching = !query.isEmpty();
    const auto addSection = [this](RowKind kind, const QString& id, const QString& text, bool dropTarget) {
        auto* item = new QTreeWidgetItem(this, {text});
        item->setData(0, kKindRole, static_cast<int>(kind));
        item->setData(0, kIdRole, id);
        item->setSizeHint(0, QSize(0, px(kHeaderHeight)));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (dropTarget ? Qt::ItemIsDropEnabled : Qt::NoItemFlags));
        return item;
    };
    const auto addNote = [this](QTreeWidgetItem* section, const NoteSummary& note) {
        auto* item = new QTreeWidgetItem(section, {titleOf(note)});
        item->setData(0, kKindRole, static_cast<int>(RowKind::Note));
        item->setData(0, kIdRole, note.id);
        item->setSizeHint(0, QSize(0, px(kNoteHeight)));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
    };
    const auto finish = [this, searching](QTreeWidgetItem* section, const QString& key, bool hideWhenEmpty) {
        section->setHidden(hideWhenEmpty && section->childCount() == 0);
        section->setExpanded(searching || !m_collapsed.contains(key));
    };

    // Pinned notes from every folder, on top; they are not listed again in their folder.
    QTreeWidgetItem* pinned = addSection(RowKind::Pinned, {}, QStringLiteral("Pinned"), true);
    for (const NoteSummary& note : std::as_const(sorted)) {
        if (!note.isDeleted() && note.pinned && (!searching || matches(note, query))) {
            addNote(pinned, note);
        }
    }
    finish(pinned, QString::fromLatin1(kPinnedKey), true);

    // Recent: the last edited notes wherever they are (a view; they stay in their folders too).
    if (!searching) {
        QTreeWidgetItem* recent = addSection(RowKind::Recent, {}, QStringLiteral("Recent"), false);
        for (const NoteSummary& note : std::as_const(sorted)) {
            if (recent->childCount() == kRecentCount) {
                break;
            }
            if (!note.isDeleted()) {
                addNote(recent, note);
            }
        }
        finish(recent, QString::fromLatin1(kRecentKey), true);
    }

    for (const Folder& folder : folders) {
        QTreeWidgetItem* section = addSection(RowKind::Folder, folder.id, folder.name, true);
        for (const NoteSummary& note : std::as_const(sorted)) {
            if (!note.isDeleted() && !note.pinned && note.folderId == folder.id &&
                (!searching || matches(note, query))) {
                addNote(section, note);
            }
        }
        finish(section, folder.id, searching);
    }

    if (!searching) {
        QTreeWidgetItem* trash = addSection(RowKind::Trash, {}, QStringLiteral("Recently Deleted"), true);
        for (const NoteSummary& note : std::as_const(sorted)) {
            if (note.isDeleted()) {
                addNote(trash, note);
            }
        }
        finish(trash, QString::fromLatin1(kTrashKey), false);
    }

    // The same row as before: a note shown twice (Recent and its folder) stays selected where it was clicked.
    if (QTreeWidgetItem* item = noteItem(selected, selectedSection)) {
        setCurrentItem(item);
    } else if (!selectedHeader.isEmpty()) {
        for (int i = 0; i < topLevelItemCount(); ++i) {
            if (sectionKey(topLevelItem(i)) == selectedHeader) {
                setCurrentItem(topLevelItem(i));
            }
        }
    }
    verticalScrollBar()->setValue(scroll);
    m_rebuilding = false;
    setUpdatesEnabled(true);
}

QTreeWidgetItem* NoteTree::noteItem(const QString& id, const QString& preferredSection) const {
    if (id.isEmpty()) {
        return nullptr;
    }
    QTreeWidgetItem* first = nullptr;
    for (QTreeWidgetItemIterator it(const_cast<NoteTree*>(this)); *it; ++it) {
        if (kindOf(*it) != RowKind::Note || idOf(*it) != id) {
            continue;
        }
        if (preferredSection.isEmpty() || sectionKey(*it) == preferredSection) {
            return *it;
        }
        if (!first) {
            first = *it;
        }
    }
    return first;
}

void NoteTree::selectNote(const QString& id) {
    if (QTreeWidgetItem* current = currentItem(); current && kindOf(current) == RowKind::Note && idOf(current) == id) {
        return; // already selected, maybe in Recent: do not jump to the folder's row
    }
    // Prefer the note's place in its folder (or Pinned) over its copy in Recent.
    QTreeWidgetItem* item = nullptr;
    for (QTreeWidgetItemIterator it(this); *it; ++it) {
        if (kindOf(*it) == RowKind::Note && idOf(*it) == id &&
            (!item || kindOf(item->parent()) == RowKind::Recent)) {
            item = *it;
        }
    }
    if (!item) {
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
    // A pinned or recent note belongs to a folder that is not its parent row here: new notes then go to the default.
    return item && kindOf(item) == RowKind::Folder ? idOf(item) : QString();
}

namespace {

QStringList childIds(const QTreeWidgetItem* section) {
    QStringList ids;
    for (int j = 0; j < section->childCount(); ++j) {
        ids.append(section->child(j)->data(0, kIdRole).toString());
    }
    return ids;
}

} // namespace

QStringList NoteTree::noteIds(bool inTrash) const {
    QStringList ids;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        const QTreeWidgetItem* section = topLevelItem(i);
        const RowKind kind = kindOf(section);
        if (kind == RowKind::Recent || (kind == RowKind::Trash) != inTrash || section->isHidden()) {
            continue;
        }
        ids.append(childIds(section));
    }
    return ids;
}

QStringList NoteTree::pinnedNoteIds() const {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        if (kindOf(topLevelItem(i)) == RowKind::Pinned && !topLevelItem(i)->isHidden()) {
            return childIds(topLevelItem(i));
        }
    }
    return {};
}

QStringList NoteTree::recentNoteIds() const {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        if (kindOf(topLevelItem(i)) == RowKind::Recent && !topLevelItem(i)->isHidden()) {
            return childIds(topLevelItem(i));
        }
    }
    return {};
}

void NoteTree::setFolderExpanded(const QString& folderId, bool expanded) {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* section = topLevelItem(i);
        if (sectionKey(section) == folderId || (folderId.isEmpty() && kindOf(section) == RowKind::Trash)) {
            section->setExpanded(expanded);
        }
    }
}

int NoteTree::px(int value) const {
    return qRound(value * m_scale);
}

void NoteTree::setScale(double scale) {
    m_scale = scale;
}

QRect NoteTree::moreRect(const QRect& row) const {
    const int size = px(kButtonSize);
    return {row.right() - size - 6, row.center().y() - size / 2 + 1, size, size};
}

QRect NoteTree::plusRect(const QRect& row) const {
    return moreRect(row).translated(-px(kButtonSize) - 2, 0);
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
        const QRect text(row.left() + px(kNoteIndent), row.top(), right - row.left() - px(kNoteIndent), row.height());
        painter->setFont(font);
        painter->setPen(Theme::kText);
        painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(font).elidedText(item->text(0), Qt::ElideRight, text.width()));
        if (selected || hovered) {
            painter->setPen(QPen(Theme::kSecondaryText, 1));
            drawDots(*painter, moreRect(row));
        }
    } else {
        if (m_dropTarget == index) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(kDropTarget);
            painter->drawRoundedRect(QRectF(row), 8, 8);
        }
        font.setBold(true);
        painter->setFont(font);
        painter->setPen(kHeaderText);
        const QFontMetrics metrics(font);
        const QRect text = row.adjusted(px(kHeaderIndent), 4, 0, 0);
        const QString label = metrics.elidedText(item->text(0), Qt::ElideRight, row.width() - 90);
        painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, label);
        painter->setPen(QPen(kHeaderText, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const int chevronX = text.left() + metrics.horizontalAdvance(label) + 10;
        drawChevron(*painter, QPointF(chevronX, text.center().y() + 1), item->isExpanded());
        const bool hasMenu = kind == RowKind::Folder || kind == RowKind::Trash;
        if ((hovered || selected) && hasMenu) {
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
    const bool hasMenu = kind == RowKind::Folder || kind == RowKind::Trash || kind == RowKind::Note;
    if (hasMenu && moreRect(row).contains(pos)) {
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
    QTreeWidget::mousePressEvent(event); // selects the note; a drag starts from here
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

void NoteTree::startDrag(Qt::DropActions) {
    const QString id = selectedNoteId();
    if (id.isEmpty()) {
        return;
    }
    auto* payload = new QMimeData;
    payload->setData(QString::fromLatin1(kNoteMimeType), id.toUtf8());
    payload->setText(currentItem()->text(0));
    QDrag drag(this);
    drag.setMimeData(payload);
    // The row itself follows the mouse.
    const QRect row = visualItemRect(currentItem());
    drag.setPixmap(viewport()->grab(row));
    drag.setHotSpot(viewport()->mapFromGlobal(QCursor::pos()) - row.topLeft());
    drag.exec(Qt::MoveAction);
    m_dropTarget = QModelIndex();
    viewport()->update();
}

QTreeWidgetItem* NoteTree::dropTargetAt(const QPoint& pos) const {
    QTreeWidgetItem* item = itemAt(pos);
    if (item && kindOf(item) == RowKind::Note) {
        item = item->parent(); // dropping on a note means its section
    }
    if (!item) {
        return nullptr;
    }
    const RowKind kind = kindOf(item);
    return kind == RowKind::Folder || kind == RowKind::Pinned || kind == RowKind::Trash ? item : nullptr;
}

void NoteTree::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasFormat(QString::fromLatin1(kNoteMimeType))) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void NoteTree::dragMoveEvent(QDragMoveEvent* event) {
    QTreeWidgetItem* target = event->mimeData()->hasFormat(QString::fromLatin1(kNoteMimeType))
                                  ? dropTargetAt(event->position().toPoint())
                                  : nullptr;
    const QModelIndex index = target ? indexFromItem(target) : QModelIndex();
    if (index != m_dropTarget) {
        m_dropTarget = index;
        viewport()->update();
    }
    if (target) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void NoteTree::dragLeaveEvent(QDragLeaveEvent* event) {
    m_dropTarget = QModelIndex();
    viewport()->update();
    event->accept();
}

void NoteTree::dropEvent(QDropEvent* event) {
    QTreeWidgetItem* target = dropTargetAt(event->position().toPoint());
    const QString noteId = QString::fromUtf8(event->mimeData()->data(QString::fromLatin1(kNoteMimeType)));
    m_dropTarget = QModelIndex();
    viewport()->update();
    if (!target || noteId.isEmpty()) {
        event->ignore();
        return;
    }
    event->acceptProposedAction();
    // The store moves the note; the tree is rebuilt from it (never move rows here).
    emit noteDropped(noteId, kindOf(target), kindOf(target) == RowKind::Folder ? idOf(target) : QString());
}
