#include "ui/ShortcutsDialog.h"

#include <QAction>
#include <QTest>

class ShortcutsDialogTest final : public QObject {
    Q_OBJECT

private slots:
    void listsEveryActionWithAShortcut() {
        QAction bold(QStringLiteral("Bold"));
        bold.setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
        QAction zoom(QStringLiteral("Zoom Note In"));
        zoom.setShortcuts({QKeySequence(QStringLiteral("Ctrl+=")), QKeySequence(QStringLiteral("Ctrl++"))});
        QAction noKeys(QStringLiteral("About"));

        const QList<ShortcutsDialog::Entry> entries = ShortcutsDialog::entriesFor({&zoom, &bold, &noKeys});

        QStringList commands;
        for (const ShortcutsDialog::Entry& entry : entries) {
            commands.append(entry.command);
        }
        QCOMPARE(commands, QStringList({QStringLiteral("Bold"), QStringLiteral("Zoom Note In"),
                                        QStringLiteral("Zoom Note In / Out")}));
        QCOMPARE(entries.at(0).keys, QStringLiteral("Ctrl+B"));
        QCOMPARE(entries.at(1).keys, QStringLiteral("Ctrl+=  or  Ctrl++"));
    }
};

QTEST_MAIN(ShortcutsDialogTest)
#include "ShortcutsDialog.test.moc"