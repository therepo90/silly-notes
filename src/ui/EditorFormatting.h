#pragma once

#include "core/NoteDocument.h"
#include "ui/UiModels.h"

#include <QTextCursor>

class QTextEdit;

// The formatting the toolbar and the Format menu apply. Every change goes through the editor's cursor, so it is one
// undo step.
class EditorFormatting final {
public:
    static constexpr qreal kTitlePointSize = NoteDocument::kTitlePointSize;
    static constexpr qreal kHeadingPointSize = 17.0;
    static constexpr qreal kSubheadingPointSize = 14.0;
    static constexpr qreal kMonospacedPointSize = NoteDocument::kCodePointSize;
    static constexpr qreal kMinPointSize = 7.0;
    static constexpr qreal kMaxPointSize = 72.0;
    static constexpr int kTableColumns = 3;
    static constexpr int kTableRows = 2;

    static void applyParagraphStyle(QTextEdit& editor, ParagraphStyle style);
    static ParagraphStyle paragraphStyleAt(const QTextCursor& cursor);

    static void toggleBold(QTextEdit& editor);
    static void toggleItalic(QTextEdit& editor);
    static void toggleUnderline(QTextEdit& editor);
    static void toggleStrikeOut(QTextEdit& editor);
    // Grows (+1) or shrinks (-1) the selected text (or the word at the cursor) by a step.
    static void changeFontSize(QTextEdit& editor, int direction);
    // Sets the selected text (or the text typed next) to this size, clamped to the allowed range.
    static void setFontSize(QTextEdit& editor, qreal pointSize);

    // Turns the selected paragraphs into that kind of list, or back to plain paragraphs when they already are.
    static void toggleList(QTextEdit& editor, ListKind kind);
    static bool isChecklistItem(const QTextBlock& block);
    // Ticks or unticks a checklist item; false when the block is not one.
    static bool toggleChecked(QTextCursor cursor);

    static void insertTable(QTextEdit& editor);
    static void insertTableRow(QTextEdit& editor, bool below);
    static void insertTableColumn(QTextEdit& editor, bool after);
    static void removeTableRow(QTextEdit& editor);
    static void removeTableColumn(QTextEdit& editor);

    static qreal pointSizeFor(ParagraphStyle style);
};
