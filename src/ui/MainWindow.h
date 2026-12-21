#pragma once

#include "core/NoteModels.h"
#include "ui/NoteTree.h"
#include "ui/UiModels.h"

#include <QList>
#include <QMainWindow>
#include <QTimer>

#include <memory>

class AttachmentStore;
class NoteEditor;
class NoteStore;
class QAction;
class QLabel;
class QLineEdit;
class QMenu;
class QSettings;
class QToolButton;
class ResourceOverlay;

// One SillyNotes window (ADR 0007, 0008): the system's own title bar and menu bar, the folder/note tree on the left,
// a short toolbar and the editor on the right. Any number of windows (in one process or several) share the store; each saves its open
// note shortly after typing stops and follows what the others change (ADR 0003).
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(NoteStore& store, AttachmentStore& attachments, MainWindowOptions options = {},
               QWidget* parent = nullptr);
    ~MainWindow() override;

    // The window's state and the actions behind its menus, without dialogs (tests and the menus use them).
    NoteEditor* editor() const { return m_editor; }
    NoteTree* tree() const { return m_tree; }
    QString currentNoteId() const { return m_currentId; }
    QStringList visibleNoteIds() const; // notes in the folders, as listed
    QStringList trashNoteIds() const;   // notes in Recently Deleted
    bool isReadOnlyNote() const;

    QString newNote(const QString& folderId = {});
    void openNote(const QString& id);
    // Saves the open note now if it has unsaved edits; false when the database refused the write.
    bool saveNow();
    QString createFolder(const QString& name);
    // A note dragged in the tree onto a folder (moves it; recovers or unpins it on the way), Pinned or Recently
    // Deleted. False when the store refused.
    bool dropNote(const QString& noteId, NoteTree::RowKind target, const QString& folderId);
    // Text files dropped or pasted into the editor: one new note each; returns their ids.
    QStringList importTextFiles(const QStringList& paths);
    // Text size of the notes' body text in points (a setting, ADR 0013): View → Bigger / Smaller Text, Settings.
    [[nodiscard]] int textSize() const;
    void setTextSize(int points);
    void setSearchText(const QString& text);
    void moveCurrentNote(const QString& folderId);
    void togglePinCurrentNote();
    void deleteCurrentNote();             // to Recently Deleted
    void restoreCurrentNote();
    void deleteCurrentNotePermanently(); // no question asked: the menu asks first
    bool exportCurrentNoteToPdf(const QString& path);
    // Applies everything the store says now (normally queued after each change).
    void refreshNow();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildActions();
    void buildUi();
    QWidget* buildToolBar();
    void buildMenus();
    void syncFormatButtons();
    void askSettings();
    void applyInterfaceScale(double factor);
    QToolButton* toolButton(QAction* action, const QString& icon);
    QToolButton* menuButton(const QString& icon, const QString& tip, QMenu* menu);
    void showRowMenu(NoteTree::RowKind kind, const QString& id, const QPoint& globalPos);
    void scheduleRefresh();
    void refreshTree();
    void syncOpenNote();
    void loadNote(const QString& id);
    void showNoNote();
    void onEdited();
    void saveConflictCopy();
    void discardIfEmpty(const QString& id);
    void updateActions();
    void setResourceMonitorShown(bool shown);
    void showResourceSample();
    const NoteSummary* summaryOf(const QString& id) const;
    std::unique_ptr<QSettings> settings() const;

    // Dialog-driven actions of the menus.
    void askNewFolder();
    void askRenameFolder(const QString& folderId);
    void askDeleteFolder(const QString& folderId);
    void askEmptyTrash();
    void askDeletePermanently();
    void askExportPdf();

    NoteStore& m_store;
    AttachmentStore& m_attachments;
    MainWindowOptions m_options;

    NoteTree* m_tree = nullptr;
    NoteEditor* m_editor = nullptr;
    QLineEdit* m_search = nullptr;
    QLabel* m_banner = nullptr;
    QWidget* m_toolBar = nullptr;
    ResourceOverlay* m_overlay = nullptr;
    QAction* m_resourceMonitor = nullptr;

    QAction* m_newNote = nullptr;
    QAction* m_newFolder = nullptr;
    QAction* m_deleteNote = nullptr;
    QAction* m_restoreNote = nullptr;
    QAction* m_pinNote = nullptr;
    QAction* m_exportPdf = nullptr;
    QAction* m_find = nullptr;
    QAction* m_attach = nullptr;
    QAction* m_table = nullptr;
    QList<QAction*> m_styleActions; // Title, Heading, Body, Monospaced, Bigger, Smaller
    QList<QAction*> m_listActions;  // Bulleted, Numbered, Checklist
    QList<QAction*> m_keyOnlyActions; // Bold, Italic, Underline, Mark as Checked
    QList<QAction*> m_editingActions; // disabled while no editable note is open
    QList<QWidget*> m_editingWidgets;
    QAction* m_bold = nullptr;
    QAction* m_h1 = nullptr;
    QAction* m_h2 = nullptr;
    QAction* m_clearFormatting = nullptr;
    QAction* m_textBigger = nullptr;
    QAction* m_textSmaller = nullptr;
    QAction* m_textReset = nullptr;
    QAction* m_settings = nullptr;
    QList<QToolButton*> m_toolButtons; // their icons follow the interface size
    QAction* m_noteZoomIn = nullptr;
    QAction* m_noteZoomOut = nullptr;
    QAction* m_noteZoomReset = nullptr;
    QAction* m_uiZoomIn = nullptr;
    QAction* m_uiZoomOut = nullptr;
    QAction* m_uiZoomReset = nullptr;
    QAction* m_shortcuts = nullptr;

    QList<Folder> m_folders;
    QList<NoteSummary> m_notes;
    QTimer m_autosave;     // once typing pauses
    QTimer m_periodicSave; // every MainWindowOptions::periodicSaveMs
    bool m_refreshPending = false;

    QString m_currentId;
    qint64 m_baseRevision = 0;
    bool m_dirty = false;
};
