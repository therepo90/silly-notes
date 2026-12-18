#pragma once

#include <QDialog>
#include <QList>

class QAction;

// Help → Keyboard Shortcuts: every shortcut of the window in one table, read from the actions themselves, so the list
// can never go stale. Many formatting commands have no menu entry (ADR 0009), this is where they are listed.
class ShortcutsDialog final : public QDialog {
    Q_OBJECT

public:
    struct Entry {
        QString command;
        QString keys;
    };

    ShortcutsDialog(const QList<QAction*>& actions, QWidget* parent = nullptr);

    // The rows shown: actions with a shortcut (all its key sequences), plus the mouse shortcuts, sorted by command.
    [[nodiscard]] static QList<Entry> entriesFor(const QList<QAction*>& actions);
};
