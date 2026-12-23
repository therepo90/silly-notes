#include "core/AttachmentStore.h"
#include "core/NoteStore.h"
#include "ui/MainWindow.h"
#include "ui/NoteEditor.h"
#include "ui/NoteTree.h"
#include "ui/SettingsDialog.h"

#include <QAction>
#include <QTextBlock>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

// Whole windows on Qt's offscreen platform, driven like a user: typing, menus' actions, several windows on one
// database (a second NoteStore on the same file is exactly what a second SillyNotes process has).
class MainWindowIntegrationTest final : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AttachmentStore> m_attachments;
    std::unique_ptr<NoteStore> m_store;

    QString dbPath() const { return m_dir->filePath(QStringLiteral("notes.db")); }

    MainWindowOptions options(int autosaveMs = 20) const {
        MainWindowOptions result;
        result.autosaveDelayMs = autosaveMs;
        result.settingsFile = m_dir->filePath(QStringLiteral("settings.ini"));
        return result;
    }

    std::unique_ptr<MainWindow> window(NoteStore& store, int autosaveMs = 20) {
        auto result = std::make_unique<MainWindow>(store, *m_attachments, options(autosaveMs));
        result->show();
        return result;
    }

    QString noteWith(NoteStore& store, const QString& text) {
        NoteContent content;
        content.html = QStringLiteral("<p>%1</p>").arg(text);
        content.plainText = text;
        content.title = text;
        return store.createNote(store.defaultFolderId(), content);
    }

    static QAction* actionNamed(MainWindow& window, const QString& text) {
        for (QAction* action : window.actions()) {
            if (action->text() == text) {
                return action;
            }
        }
        return nullptr;
    }

    static void type(MainWindow& window, const QString& text) {
        window.editor()->setFocus();
        window.editor()->moveCursor(QTextCursor::End);
        QTest::keyClicks(window.editor(), text);
    }

private slots:
    void init() {
        m_dir = std::make_unique<QTemporaryDir>();
        m_attachments = std::make_unique<AttachmentStore>(m_dir->filePath(QStringLiteral("attachments")));
        m_store = std::make_unique<NoteStore>(dbPath());
        QVERIFY(m_store->open());
    }

    void cleanup() {
        m_store.reset();
        m_attachments.reset();
        m_dir.reset();
    }

    void typingIsSavedAutomatically() {
        auto main = window(*m_store);
        const QString id = main->newNote();

        type(*main, QStringLiteral("Groceries"));

        QTRY_COMPARE(m_store->note(id)->summary.title, QStringLiteral("Groceries"));
    }

    void periodicSaveWritesEvenWithoutAPause() {
        MainWindowOptions slowPause = options(600000); // the save after a pause never comes
        slowPause.periodicSaveMs = 50;
        auto main = std::make_unique<MainWindow>(*m_store, *m_attachments, slowPause);
        main->show();
        const QString id = main->newNote();

        type(*main, QStringLiteral("Long thought"));

        QTRY_COMPARE(m_store->note(id)->summary.title, QStringLiteral("Long thought"));
    }

    void emptyNewNoteIsDiscardedWhenLeft() {
        auto main = window(*m_store);
        const QString empty = main->newNote();

        main->newNote();

        QVERIFY(!m_store->note(empty).has_value());
    }

    void deletedNoteCanBeRecovered() {
        const QString id = noteWith(*m_store, QStringLiteral("Keep me"));
        auto main = window(*m_store);
        main->openNote(id);

        main->deleteCurrentNote();
        QVERIFY(m_store->note(id)->summary.isDeleted());
        QVERIFY(!main->visibleNoteIds().contains(id));

        QVERIFY(main->trashNoteIds().contains(id));
        main->openNote(id);
        QVERIFY(main->isReadOnlyNote());
        QVERIFY(main->editor()->isReadOnly());
        main->restoreCurrentNote();

        QVERIFY(!m_store->note(id)->summary.isDeleted());
        QVERIFY(main->visibleNoteIds().contains(id));
        QVERIFY(!main->trashNoteIds().contains(id));
    }

    void deletePermanentlyRemovesNote() {
        const QString id = noteWith(*m_store, QStringLiteral("Bye"));
        auto main = window(*m_store);
        main->openNote(id);
        main->deleteCurrentNote();
        main->openNote(id);

        main->deleteCurrentNotePermanently();

        QVERIFY(!m_store->note(id).has_value());
    }

    void searchFindsNotesInAllFolders() {
        const QString folder = m_store->createFolder(QStringLiteral("Work"));
        NoteContent content;
        content.plainText = QStringLiteral("Quarterly report");
        content.title = content.plainText;
        const QString report = m_store->createNote(folder, content);
        const QString other = noteWith(*m_store, QStringLiteral("Holiday"));
        auto main = window(*m_store);

        main->setSearchText(QStringLiteral("QUARTERLY"));

        QCOMPARE(main->visibleNoteIds(), QStringList({report}));
        main->setSearchText({});
        QVERIFY(main->visibleNoteIds().contains(other));
    }

    void treeListsNotesUnderTheirFolders() {
        const QString trips = m_store->createFolder(QStringLiteral("Trips"));
        NoteContent content;
        content.plainText = QStringLiteral("Alps");
        content.title = content.plainText;
        const QString alps = m_store->createNote(trips, content);
        const QString home = noteWith(*m_store, QStringLiteral("Home"));
        auto main = window(*m_store);

        QCOMPARE(main->visibleNoteIds(), QStringList({home, alps})); // default folder first, then Trips
        main->openNote(alps);
        QCOMPARE(main->tree()->selectedFolderId(), trips);
    }

    void pinnedNotesMoveToThePinnedSection() {
        const QString shopping = noteWith(*m_store, QStringLiteral("Shopping"));
        const QString other = noteWith(*m_store, QStringLiteral("Other"));
        auto main = window(*m_store);
        main->openNote(shopping);

        main->togglePinCurrentNote();

        QVERIFY(m_store->note(shopping)->summary.pinned);
        QCOMPARE(main->tree()->pinnedNoteIds(), QStringList({shopping}));
        QCOMPARE(main->visibleNoteIds(), QStringList({shopping, other})); // Pinned first, not listed twice

        main->togglePinCurrentNote();

        QVERIFY(main->tree()->pinnedNoteIds().isEmpty());
        QVERIFY(main->visibleNoteIds().contains(shopping));
    }

    void textFilesBecomeNotesInTheOpenFolder() {
        const QString trips = m_store->createFolder(QStringLiteral("Trips"));
        NoteContent content;
        content.plainText = QStringLiteral("Lisbon");
        content.title = content.plainText;
        const QString lisbon = m_store->createNote(trips, content);
        const QString path = m_dir->filePath(QStringLiteral("itinerary.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("Day 1: Belem\nDay 2: Sintra\n");
        file.close();
        auto main = window(*m_store);
        main->openNote(lisbon);

        const QStringList created = main->importTextFiles({path});

        QCOMPARE(created.size(), 1);
        const Note note = *m_store->note(created.first());
        QCOMPARE(note.summary.title, QStringLiteral("itinerary.txt"));
        QCOMPARE(note.summary.folderId, trips);
        QVERIFY(note.summary.plainText.contains(QStringLiteral("Day 2: Sintra")));
        QCOMPARE(main->currentNoteId(), created.first());
    }

    void droppingANoteOnAFolderMovesIt() {
        const QString trips = m_store->createFolder(QStringLiteral("Trips"));
        const QString note = noteWith(*m_store, QStringLiteral("Lisbon"));
        auto main = window(*m_store);

        QVERIFY(main->dropNote(note, NoteTree::RowKind::Folder, trips));

        QCOMPARE(m_store->note(note)->summary.folderId, trips);
    }

    void droppingOnPinnedPinsAndOnAFolderUnpins() {
        const QString note = noteWith(*m_store, QStringLiteral("Plan"));
        auto main = window(*m_store);

        QVERIFY(main->dropNote(note, NoteTree::RowKind::Pinned, {}));
        QVERIFY(m_store->note(note)->summary.pinned);
        QVERIFY(main->dropNote(note, NoteTree::RowKind::Folder, m_store->defaultFolderId()));

        QVERIFY(!m_store->note(note)->summary.pinned);
    }

    void droppingOnRecentlyDeletedTrashesAndBackRecovers() {
        const QString keep = noteWith(*m_store, QStringLiteral("Keep"));
        const QString drop = noteWith(*m_store, QStringLiteral("Drop"));
        auto main = window(*m_store);
        main->openNote(keep);

        QVERIFY(main->dropNote(drop, NoteTree::RowKind::Trash, {}));
        QVERIFY(m_store->note(drop)->summary.isDeleted());
        QCOMPARE(main->currentNoteId(), keep); // the open note stays open
        QVERIFY(main->dropNote(drop, NoteTree::RowKind::Folder, m_store->defaultFolderId()));

        QVERIFY(!m_store->note(drop)->summary.isDeleted());
    }

    void deletingKeepsRecentlyDeletedAsItWas_data() {
        QTest::addColumn<bool>("expanded");
        QTest::newRow("folded") << false;
        QTest::newRow("open") << true;
    }

    void deletingKeepsRecentlyDeletedAsItWas() {
        QFETCH(const bool, expanded);
        noteWith(*m_store, QStringLiteral("Keep"));
        const QString first = noteWith(*m_store, QStringLiteral("First"));
        const QString second = noteWith(*m_store, QStringLiteral("Second"));
        auto main = window(*m_store);
        main->tree()->setFolderExpanded({}, expanded);
        const auto trashExpanded = [&main] {
            return main->tree()->topLevelItem(main->tree()->topLevelItemCount() - 1)->isExpanded();
        };

        main->openNote(first);
        main->deleteCurrentNote();
        QCOMPARE(main->trashNoteIds(), QStringList({first}));
        QCOMPARE(trashExpanded(), expanded);

        main->openNote(second);
        QVERIFY(main->dropNote(second, NoteTree::RowKind::Trash, {}));
        QCOMPARE(main->trashNoteIds().size(), 2);
        QCOMPARE(trashExpanded(), expanded);
    }

    void deletingTheLastNoteLeavesNothingSelected() {
        const QString only = noteWith(*m_store, QStringLiteral("Only"));
        auto main = window(*m_store);
        main->openNote(only);

        main->deleteCurrentNote();

        // Still selected in the folded section, it could not be opened from there by a click.
        QCOMPARE(main->tree()->selectedNoteId(), QString());
        QVERIFY(!main->tree()->topLevelItem(main->tree()->topLevelItemCount() - 1)->isExpanded());
    }

    void pinnedNoteIsListedOnceAndUnpinningPutsItIntoNotes() {
        const QString trips = m_store->createFolder(QStringLiteral("Trips"));
        const QString note = noteWith(*m_store, QStringLiteral("Lisbon"));
        QVERIFY(m_store->moveNote(note, trips));
        auto main = window(*m_store);
        main->openNote(note);

        main->togglePinCurrentNote();
        QCOMPARE(main->tree()->pinnedNoteIds(), QStringList({note}));
        QCOMPARE(main->tree()->findItems(QStringLiteral("Lisbon"), Qt::MatchExactly | Qt::MatchRecursive).size(), 1);
        main->togglePinCurrentNote();

        QVERIFY(main->tree()->pinnedNoteIds().isEmpty());
        QCOMPARE(main->tree()->selectedFolderId(), m_store->defaultFolderId());
    }

    void editedNoteMovesToTheTopOfItsFolder() {
        const QString older = noteWith(*m_store, QStringLiteral("Older"));
        QTest::qWait(2); // distinct modification times
        const QString newer = noteWith(*m_store, QStringLiteral("Newer"));
        QTest::qWait(2);
        auto main = window(*m_store);
        QCOMPARE(main->visibleNoteIds(), QStringList({newer, older}));
        main->openNote(older);
        QCOMPARE(main->visibleNoteIds(), QStringList({newer, older})); // reading alone does not reorder

        type(*main, QStringLiteral(" text"));

        QTRY_COMPARE(main->visibleNoteIds(), QStringList({older, newer}));
        QCOMPARE(main->currentNoteId(), older);
    }

    void newNoteStartsAsPlainBodyText() {
        auto main = window(*m_store);
        const QString id = main->newNote();

        type(*main, QStringLiteral("Groceries"));

        const QTextBlock first = main->editor()->document()->firstBlock();
        QCOMPARE(first.blockFormat().headingLevel(), 0);
        QVERIFY(main->editor()->fontWeight() < QFont::Bold);
        QTRY_COMPARE(m_store->note(id)->summary.title, QStringLiteral("Groceries")); // still the title in the list
    }

    void headingButtonsToggleAndBoldShowsState() {
        auto main = window(*m_store);
        main->newNote();
        type(*main, QStringLiteral("Heading"));
        QAction* h1 = actionNamed(*main, QStringLiteral("Heading 1"));
        QAction* bold = actionNamed(*main, QStringLiteral("Bold"));
        QVERIFY(h1 && bold);

        h1->trigger();
        QCOMPARE(main->editor()->textCursor().blockFormat().headingLevel(), 1);
        QVERIFY(h1->isChecked());
        h1->trigger();

        QCOMPARE(main->editor()->textCursor().blockFormat().headingLevel(), 0);
        QVERIFY(!h1->isChecked());
        bold->trigger();
        QVERIFY(bold->isChecked());
    }

    void removeFormattingButtonCleansNote() {
        auto main = window(*m_store);
        const QString id = main->newNote();
        type(*main, QStringLiteral("Heading"));
        QAction* h1 = actionNamed(*main, QStringLiteral("Heading 1"));
        QAction* clear = actionNamed(*main, QStringLiteral("Remove Formatting"));
        QVERIFY(h1 && clear);
        h1->trigger();

        clear->trigger();

        QCOMPARE(main->editor()->textCursor().blockFormat().headingLevel(), 0);
        QVERIFY(!h1->isChecked());
        QVERIFY(!clear->icon().isNull());
        QTRY_VERIFY(m_store->note(id)->html.contains(QStringLiteral("Heading")));
        QVERIFY(!m_store->note(id)->html.contains(QStringLiteral("<h1")));
    }

    void textSizeIsASettingWithLimits() {
        auto main = window(*m_store);

        main->setTextSize(14);
        QCOMPARE(main->editor()->font().pointSizeF(), 14.0);
        QCOMPARE(main->textSize(), 14);
        main->setTextSize(99);
        QCOMPARE(main->textSize(), SettingsDialog::kMaxTextSize);

        auto reopened = window(*m_store); // remembered in the settings
        QCOMPARE(reopened->textSize(), SettingsDialog::kMaxTextSize);
    }

    void newNoteGoesToSelectedFolder() {
        auto main = window(*m_store);
        const QString trips = main->createFolder(QStringLiteral("Trips"));

        const QString id = main->newNote(trips);

        QCOMPARE(m_store->note(id)->summary.folderId, trips);
        QCOMPARE(main->tree()->selectedNoteId(), id);
    }

    void exportsOpenNoteToPdf() {
        const QString id = noteWith(*m_store, QStringLiteral("Printable"));
        auto main = window(*m_store);
        main->openNote(id);
        const QString pdf = m_dir->filePath(QStringLiteral("out.pdf"));

        QVERIFY(main->exportCurrentNoteToPdf(pdf));

        QFile file(pdf);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.read(5) == "%PDF-");
    }

    void secondWindowInSameProcessFollowsEdits() {
        const QString id = noteWith(*m_store, QStringLiteral("Shared"));
        auto first = window(*m_store);
        first->openNote(id);
        auto second = window(*m_store); // two windows on one store, as two windows of one process
        second->openNote(id);

        type(*first, QStringLiteral(" from first"));

        QTRY_VERIFY(second->editor()->toPlainText().contains(QStringLiteral("Shared from first")));
    }

    void otherProcessSeesEdits() {
        NoteStore otherProcess(dbPath());
        QVERIFY(otherProcess.open());
        otherProcess.startWatching(20);
        const QString id = noteWith(*m_store, QStringLiteral("Across"));
        auto mine = window(*m_store);
        auto theirs = window(otherProcess);
        QTRY_VERIFY(theirs->visibleNoteIds().contains(id));
        mine->openNote(id);
        theirs->openNote(id);

        type(*mine, QStringLiteral(" processes"));

        QTRY_VERIFY(theirs->editor()->toPlainText().contains(QStringLiteral("Across processes")));
    }

    void simultaneousEditsKeepBothVersions() {
        NoteStore otherProcess(dbPath());
        QVERIFY(otherProcess.open());
        const QString id = noteWith(*m_store, QStringLiteral("Draft"));
        auto mine = window(*m_store);
        auto theirs = window(otherProcess, 600000); // they type and have not saved yet
        mine->openNote(id);
        theirs->openNote(id);
        type(*theirs, QStringLiteral(" theirs"));

        type(*mine, QStringLiteral(" mine"));
        QTRY_COMPARE(m_store->note(id)->summary.title, QStringLiteral("Draft mine"));
        QVERIFY(theirs->saveNow());

        QCOMPARE(m_store->note(id)->summary.title, QStringLiteral("Draft mine")); // not overwritten
        const QString copy = theirs->currentNoteId();
        QVERIFY(copy != id);
        QCOMPARE(m_store->note(copy)->summary.title, QStringLiteral("Draft theirs (conflict copy)"));
    }

    void editingNoteDeletedElsewhereKeepsText() {
        NoteStore otherProcess(dbPath());
        QVERIFY(otherProcess.open());
        const QString id = noteWith(*m_store, QStringLiteral("Fragile"));
        auto mine = window(*m_store, 600000);
        mine->openNote(id);
        type(*mine, QStringLiteral(" edit"));

        QVERIFY(otherProcess.trashNote(id));
        QVERIFY(mine->saveNow());

        const QString copy = mine->currentNoteId();
        QVERIFY(copy != id);
        QVERIFY(!m_store->note(copy)->summary.isDeleted());
        QVERIFY(m_store->note(copy)->summary.plainText.contains(QStringLiteral("Fragile edit")));
    }

    void foldersGroupNotes() {
        auto main = window(*m_store);
        const QString folder = main->createFolder(QStringLiteral("Recipes"));
        const QString id = main->newNote(folder);
        type(*main, QStringLiteral("Soup"));
        QVERIFY(main->saveNow());

        QCOMPARE(m_store->note(id)->summary.folderId, folder);
        main->moveCurrentNote(m_store->defaultFolderId());
        QCOMPARE(m_store->note(id)->summary.folderId, m_store->defaultFolderId());
    }
};

QTEST_MAIN(MainWindowIntegrationTest)
#include "MainWindow.integration.test.moc"
