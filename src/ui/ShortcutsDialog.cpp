#include "ui/ShortcutsDialog.h"

#include <QAction>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

QList<ShortcutsDialog::Entry> ShortcutsDialog::entriesFor(const QList<QAction*>& actions) {
    QList<Entry> entries;
    for (const QAction* action : actions) {
        if (action->shortcuts().isEmpty() || action->text().isEmpty()) {
            continue;
        }
        QStringList keys;
        for (const QKeySequence& sequence : action->shortcuts()) {
            keys.append(sequence.toString(QKeySequence::NativeText));
        }
        QString command = action->text();
        command.remove(u'&');
        command.remove(u'…');
        entries.append({command, keys.join(QStringLiteral("  or  "))});
    }
    entries.append({QObject::tr("Zoom Note In / Out"), QObject::tr("Ctrl + mouse wheel")});
    std::sort(entries.begin(), entries.end(),
              [](const Entry& a, const Entry& b) { return a.command.localeAwareCompare(b.command) < 0; });
    return entries;
}

ShortcutsDialog::ShortcutsDialog(const QList<QAction*>& actions, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Keyboard Shortcuts"));
    const QList<Entry> entries = entriesFor(actions);
    auto* table = new QTableWidget(static_cast<int>(entries.size()), 2);
    table->setHorizontalHeaderLabels({tr("Command"), tr("Keys")});
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    for (int row = 0; row < entries.size(); ++row) {
        table->setItem(row, 0, new QTableWidgetItem(entries.at(row).command));
        table->setItem(row, 1, new QTableWidgetItem(entries.at(row).keys));
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(table);
    layout->addWidget(buttons);
    resize(520, 560);
}
