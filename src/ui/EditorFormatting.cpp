#include "ui/EditorFormatting.h"

#include "core/NoteDocument.h"

#include <QFontDatabase>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextList>
#include <QTextTable>

#include <algorithm>
#include <functional>

namespace {

// Every block the selection touches (the cursor's block when nothing is selected).
QList<QTextBlock> selectedBlocks(const QTextCursor& cursor) {
    QList<QTextBlock> blocks;
    const QTextDocument* document = cursor.document();
    QTextBlock block = document->findBlock(cursor.selectionStart());
    const QTextBlock last = document->findBlock(cursor.selectionEnd());
    while (block.isValid()) {
        blocks.append(block);
        if (block == last) {
            break;
        }
        block = block.next();
    }
    return blocks;
}

// Rewrites the character format of every piece of text in the block (and of the block's empty-line format), so a
// style can clear properties, which merging formats cannot.
void reformatBlock(const QTextBlock& block, const std::function<void(QTextCharFormat&)>& change) {
    QTextCursor cursor(block);
    QList<QPair<QPair<int, int>, QTextCharFormat>> pieces;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment fragment = it.fragment();
        QTextCharFormat format = fragment.charFormat();
        if (format.isImageFormat()) {
            continue; // pictures and cards keep their own format
        }
        change(format);
        pieces.append({{fragment.position(), fragment.length()}, format});
    }
    for (const auto& [range, format] : std::as_const(pieces)) {
        cursor.setPosition(range.first);
        cursor.setPosition(range.first + range.second, QTextCursor::KeepAnchor);
        cursor.setCharFormat(format);
    }
    cursor.setPosition(block.position());
    QTextCharFormat blockFormat = block.charFormat();
    change(blockFormat);
    cursor.setBlockCharFormat(blockFormat);
}

int headingLevelFor(ParagraphStyle style) {
    switch (style) {
    case ParagraphStyle::Title:
        return 1;
    case ParagraphStyle::Heading:
        return 2;
    case ParagraphStyle::Subheading:
        return 3;
    case ParagraphStyle::Body:
    case ParagraphStyle::Monospaced:
        return 0;
    }
    return 0;
}

QTextListFormat::Style listStyleFor(ListKind kind) {
    return kind == ListKind::Numbered ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc;
}

bool blockIsListOf(const QTextBlock& block, ListKind kind) {
    const QTextList* list = block.textList();
    if (!list) {
        return false;
    }
    if (kind == ListKind::Checklist) {
        return EditorFormatting::isChecklistItem(block);
    }
    return !EditorFormatting::isChecklistItem(block) && list->format().style() == listStyleFor(kind);
}

void setMarker(const QTextBlock& block, QTextBlockFormat::MarkerType marker) {
    QTextCursor cursor(block);
    QTextBlockFormat format = block.blockFormat();
    format.setMarker(marker);
    cursor.setBlockFormat(format);
}

} // namespace

qreal EditorFormatting::pointSizeFor(ParagraphStyle style) {
    switch (style) {
    case ParagraphStyle::Title:
        return kTitlePointSize;
    case ParagraphStyle::Heading:
        return kHeadingPointSize;
    case ParagraphStyle::Subheading:
        return kSubheadingPointSize;
    case ParagraphStyle::Monospaced:
        return kMonospacedPointSize;
    case ParagraphStyle::Body:
        return 0; // the document's default size
    }
    return 0;
}

ParagraphStyle EditorFormatting::paragraphStyleAt(const QTextCursor& cursor) {
    const QTextBlockFormat format = cursor.blockFormat();
    if (format.nonBreakableLines()) {
        return ParagraphStyle::Monospaced;
    }
    switch (format.headingLevel()) {
    case 1:
        return ParagraphStyle::Title;
    case 2:
        return ParagraphStyle::Heading;
    case 3:
        return ParagraphStyle::Subheading;
    default:
        return ParagraphStyle::Body;
    }
}

void EditorFormatting::applyParagraphStyle(QTextEdit& editor, ParagraphStyle style) {
    QTextCursor cursor = editor.textCursor();
    cursor.beginEditBlock();
    const bool monospaced = style == ParagraphStyle::Monospaced;
    const int level = headingLevelFor(style);
    const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    for (const QTextBlock& block : selectedBlocks(cursor)) {
        const bool wasHeading = block.blockFormat().headingLevel() > 0;
        if (monospaced && block.textList()) {
            block.textList()->remove(block);
        }
        QTextBlockFormat blockFormat = block.blockFormat();
        blockFormat.setHeadingLevel(level);
        blockFormat.setNonBreakableLines(monospaced);
        if (monospaced) {
            blockFormat.setBackground(NoteDocument::kCodeBackground);
            blockFormat.setMarker(QTextBlockFormat::MarkerType::NoMarker);
            blockFormat.setIndent(0);
        } else {
            blockFormat.clearBackground();
        }
        QTextCursor(block).setBlockFormat(blockFormat);

        reformatBlock(block, [&](QTextCharFormat& format) {
            format.clearProperty(QTextFormat::FontFamilies);
            format.clearProperty(QTextFormat::FontFixedPitch);
            format.clearProperty(QTextFormat::FontPointSize);
            if (level > 0) {
                format.setFontPointSize(pointSizeFor(style));
                format.setFontWeight(QFont::Bold);
            } else if (wasHeading) {
                format.clearProperty(QTextFormat::FontWeight);
            }
            if (monospaced) {
                format.setFontFamilies(fixed.families());
                format.setFontFixedPitch(true);
                format.setFontPointSize(kMonospacedPointSize);
            }
        });
    }
    cursor.endEditBlock();
    // Text typed next continues in the new style.
    editor.setCurrentCharFormat(editor.textCursor().block().charFormat());
}

void EditorFormatting::toggleBold(QTextEdit& editor) {
    editor.setFontWeight(editor.fontWeight() >= QFont::Bold ? QFont::Normal : QFont::Bold);
}

void EditorFormatting::toggleItalic(QTextEdit& editor) {
    editor.setFontItalic(!editor.fontItalic());
}

void EditorFormatting::toggleUnderline(QTextEdit& editor) {
    editor.setFontUnderline(!editor.fontUnderline());
}

void EditorFormatting::toggleStrikeOut(QTextEdit& editor) {
    QTextCharFormat format;
    format.setFontStrikeOut(!editor.currentCharFormat().fontStrikeOut());
    editor.mergeCurrentCharFormat(format);
}

void EditorFormatting::changeFontSize(QTextEdit& editor, int direction) {
    qreal size = editor.currentCharFormat().fontPointSize();
    if (size <= 0) {
        size = editor.document()->defaultFont().pointSizeF();
    }
    QTextCharFormat format;
    format.setFontPointSize(qBound(kMinPointSize, size + 2.0 * direction, kMaxPointSize));
    editor.mergeCurrentCharFormat(format);
}

void EditorFormatting::setFontSize(QTextEdit& editor, qreal pointSize) {
    QTextCharFormat format;
    format.setFontPointSize(qBound(kMinPointSize, pointSize, kMaxPointSize));
    editor.mergeCurrentCharFormat(format);
}

bool EditorFormatting::isChecklistItem(const QTextBlock& block) {
    return block.blockFormat().marker() != QTextBlockFormat::MarkerType::NoMarker;
}

bool EditorFormatting::toggleChecked(QTextCursor cursor) {
    const QTextBlock block = cursor.block();
    const QTextBlockFormat::MarkerType marker = block.blockFormat().marker();
    if (marker == QTextBlockFormat::MarkerType::NoMarker) {
        return false;
    }
    setMarker(block, marker == QTextBlockFormat::MarkerType::Checked ? QTextBlockFormat::MarkerType::Unchecked
                                                                     : QTextBlockFormat::MarkerType::Checked);
    return true;
}

void EditorFormatting::toggleList(QTextEdit& editor, ListKind kind) {
    QTextCursor cursor = editor.textCursor();
    const QList<QTextBlock> blocks = selectedBlocks(cursor);
    const bool alreadyThatKind = std::all_of(blocks.begin(), blocks.end(),
                                             [kind](const QTextBlock& block) { return blockIsListOf(block, kind); });
    cursor.beginEditBlock();
    if (alreadyThatKind) {
        for (const QTextBlock& block : blocks) {
            if (QTextList* list = block.textList()) {
                list->remove(block);
            }
            QTextBlockFormat format = block.blockFormat();
            format.setMarker(QTextBlockFormat::MarkerType::NoMarker);
            format.setIndent(0);
            QTextCursor(block).setBlockFormat(format);
        }
    } else {
        // Code blocks become ordinary paragraphs first: a list item is never <pre>.
        for (const QTextBlock& block : blocks) {
            if (block.blockFormat().nonBreakableLines()) {
                QTextBlockFormat format = block.blockFormat();
                format.setNonBreakableLines(false);
                format.clearBackground();
                QTextCursor(block).setBlockFormat(format);
            }
        }
        QTextListFormat listFormat;
        listFormat.setStyle(listStyleFor(kind));
        QTextList* list = blocks.first().textList();
        if (list) {
            list->setFormat(listFormat);
            for (const QTextBlock& block : blocks) {
                if (block.textList() != list) {
                    list->add(block);
                }
            }
        } else {
            listFormat.setIndent(1);
            cursor.createList(listFormat);
        }
        const auto marker = kind == ListKind::Checklist ? QTextBlockFormat::MarkerType::Unchecked
                                                        : QTextBlockFormat::MarkerType::NoMarker;
        for (const QTextBlock& block : selectedBlocks(editor.textCursor())) {
            if (kind != ListKind::Checklist || !isChecklistItem(block)) {
                setMarker(block, marker);
            }
        }
    }
    cursor.endEditBlock();
}

void EditorFormatting::insertTable(QTextEdit& editor) {
    QTextTableFormat format;
    format.setBorder(1);
    format.setBorderBrush(QColor(0xC8, 0xC8, 0xCC));
    format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    format.setBorderCollapse(true);
    format.setCellPadding(6);
    format.setCellSpacing(0);
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    QTextCursor cursor = editor.textCursor();
    cursor.beginEditBlock();
    if (cursor.block().length() > 1) {
        cursor.movePosition(QTextCursor::EndOfBlock);
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    }
    QTextTable* table = cursor.insertTable(kTableRows, kTableColumns, format);
    cursor.endEditBlock();
    editor.setTextCursor(table->cellAt(0, 0).firstCursorPosition());
}

void EditorFormatting::insertTableRow(QTextEdit& editor, bool below) {
    QTextCursor cursor = editor.textCursor();
    if (QTextTable* table = cursor.currentTable()) {
        table->insertRows(table->cellAt(cursor).row() + (below ? 1 : 0), 1);
    }
}

void EditorFormatting::insertTableColumn(QTextEdit& editor, bool after) {
    QTextCursor cursor = editor.textCursor();
    if (QTextTable* table = cursor.currentTable()) {
        table->insertColumns(table->cellAt(cursor).column() + (after ? 1 : 0), 1);
    }
}

namespace {

void removeWholeTable(QTextTable* table) {
    QTextCursor cursor = table->firstCursorPosition();
    cursor.movePosition(QTextCursor::PreviousCharacter);
    cursor.setPosition(table->lastCursorPosition().position() + 1, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
}

} // namespace

void EditorFormatting::removeTableRow(QTextEdit& editor) {
    QTextCursor cursor = editor.textCursor();
    if (QTextTable* table = cursor.currentTable()) {
        if (table->rows() <= 1) {
            removeWholeTable(table);
        } else {
            table->removeRows(table->cellAt(cursor).row(), 1);
        }
    }
}

void EditorFormatting::removeTableColumn(QTextEdit& editor) {
    QTextCursor cursor = editor.textCursor();
    if (QTextTable* table = cursor.currentTable()) {
        if (table->columns() <= 1) {
            removeWholeTable(table);
        } else {
            table->removeColumns(table->cellAt(cursor).column(), 1);
        }
    }
}
