#include "ui/MainWindow.h"

#include "core/AttachmentStore.h"
#include "core/LogCategories.h"
#include "core/ResourceMonitor.h"
#include "core/TextFileImport.h"
#include "core/NoteDocument.h"
#include "core/NoteStore.h"
#include "core/NoteText.h"
#include "core/PdfExporter.h"
#include "ui/AboutDialog.h"
#include "ui/AppIcon.h"
#include "ui/EditorFormatting.h"
#include "ui/Icons.h"
#include "ui/InterfaceZoom.h"
#include "ui/SettingsDialog.h"
#include "ui/ShortcutsDialog.h"
#include "ui/NoteEditor.h"
#include "ui/ResourceOverlay.h"
#include "ui/Theme.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QScrollBar>
#include <QMenuBar>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTextBlock>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kStatusMessageMs = 6000;
constexpr int kSidebarWidth = 250;
constexpr int kToolIconSize = 18;
constexpr auto kGeometryKey = "window/geometry";
constexpr auto kSplitterKey = "window/splitter";
constexpr auto kResourceMonitorKey = "options/resourceMonitor";
constexpr auto kNoteZoomKey = "view/noteZoom";
constexpr auto kInterfaceSizeKey = "view/interfaceSize";
constexpr auto kTextSizeKey = "view/textSize";
constexpr auto kConflictSuffix = " (conflict copy)";
const QColor kSidebarBackground(0xF7, 0xF7, 0xF8);

bool isEmptyContent(const NoteSummary& note) {
    return note.plainText.trimmed().isEmpty() && note.thumbnail.isEmpty();
}

// A plain coloured background: light grey behind the tree, white behind the note. Painted here because the style
// gives every panel its own window grey.
class FilledPanel final : public QWidget {
public:
    explicit FilledPanel(const QColor& color) : m_color(color) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), m_color);
    }

private:
    QColor m_color;
};

} // namespace

MainWindow::MainWindow(NoteStore& store, AttachmentStore& attachments, MainWindowOptions options, QWidget* parent)
    : QMainWindow(parent), m_store(store), m_attachments(attachments), m_options(std::move(options)) {
    setWindowTitle(QStringLiteral("SillyNotes"));
    setWindowIcon(AppIcon::icon());
    m_autosave.setSingleShot(true);
    m_autosave.setInterval(m_options.autosaveDelayMs);
    connect(&m_autosave, &QTimer::timeout, this, [this] { saveNow(); });
    // A safety net next to the save after each pause: every 30 s, whatever is unsaved is written.
    if (m_options.periodicSaveMs > 0) {
        connect(&m_periodicSave, &QTimer::timeout, this, [this] {
            if (m_dirty) {
                qCDebug(lcUi) << "periodic save";
                saveNow();
            }
        });
        m_periodicSave.start(m_options.periodicSaveMs);
    }

    buildActions();
    buildUi();
    connect(&m_store, &NoteStore::changed, this, &MainWindow::scheduleRefresh);

    const std::unique_ptr<QSettings> stored = settings();
    if (!restoreGeometry(stored->value(QString::fromLatin1(kGeometryKey)).toByteArray())) {
        resize(1100, 720);
    }
    if (auto* splitter = findChild<QSplitter*>()) {
        splitter->restoreState(stored->value(QString::fromLatin1(kSplitterKey)).toByteArray());
    }
    refreshNow();

    if (m_options.resourceMonitor) {
        // In the top-right corner of the window, below the toolbar. A child of the window, not of the splitter
        // (a splitter turns every child into a pane).
        m_overlay = new ResourceOverlay(this, m_toolBar);
        connect(m_options.resourceMonitor, &ResourceMonitor::sampled, this, &MainWindow::showResourceSample);
        const bool shown = stored->value(QString::fromLatin1(kResourceMonitorKey), false).toBool();
        m_resourceMonitor->setChecked(shown);
        setResourceMonitorShown(shown);
    }
    // Zoom: the note's view zoom is remembered; the interface size is applied by InterfaceZoom (main) and followed here.
    m_editor->setZoom(stored->value(QString::fromLatin1(kNoteZoomKey), 1.0).toDouble());
    m_editor->setBodyPointSize(
        std::clamp(stored->value(QString::fromLatin1(kTextSizeKey), qRound(NoteDocument::kBodyPointSize)).toInt(),
                   SettingsDialog::kMinTextSize, SettingsDialog::kMaxTextSize));
    connect(m_editor, &NoteEditor::zoomChanged, this, [this](double zoom) {
        settings()->setValue(QString::fromLatin1(kNoteZoomKey), zoom);
        statusBar()->showMessage(tr("Note zoom %1%").arg(qRound(zoom * 100)), kStatusMessageMs / 2);
    });
    if (InterfaceZoom* zoom = m_options.interfaceZoom) {
        applyInterfaceScale(zoom->factor());
        connect(zoom, &InterfaceZoom::changed, this, [this](double factor) {
            settings()->setValue(QString::fromLatin1(kInterfaceSizeKey), factor);
            applyInterfaceScale(factor);
            if (auto* splitter = findChild<QSplitter*>()) {
                const QList<int> sizes = splitter->sizes();
                const int sidebar = qRound(kSidebarWidth * factor);
                splitter->setSizes({sidebar, qMax(0, sizes.value(0) + sizes.value(1) - sidebar)});
            }
            statusBar()->showMessage(tr("Interface size %1%").arg(qRound(factor * 100)), kStatusMessageMs / 2);
        });
    }
    qCInfo(lcUi) << "window opened";
}

MainWindow::~MainWindow() {
    if (m_overlay && m_overlay->isVisibleTo(this) && m_options.resourceMonitor) {
        m_options.resourceMonitor->setLive(false);
    }
}

void MainWindow::applyInterfaceScale(double factor) {
    // The style scales its own controls and fonts; these sizes are SillyNotes' own.
    const int icon = qRound(kToolIconSize * factor);
    for (QToolButton* button : std::as_const(m_toolButtons)) {
        button->setIconSize(QSize(icon, icon));
    }
    m_tree->setScale(factor);
    refreshTree();
}

void MainWindow::setResourceMonitorShown(bool shown) {
    if (!m_overlay || !m_options.resourceMonitor || m_overlay->isVisibleTo(this) == shown) {
        return;
    }
    m_overlay->setVisible(shown);
    m_options.resourceMonitor->setLive(shown);
    showResourceSample();
}

void MainWindow::showResourceSample() {
    if (!m_overlay || !m_overlay->isVisibleTo(this)) {
        return;
    }
    // App-specific numbers next to the process ones: notes and open windows.
    int windows = 0;
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (qobject_cast<MainWindow*>(widget) && widget->isVisible()) {
            ++windows;
        }
    }
    m_overlay->showSample(m_options.resourceMonitor->last(),
                          {QStringLiteral("notes    %1").arg(m_notes.size()), QStringLiteral("windows  %1").arg(windows)});
}

std::unique_ptr<QSettings> MainWindow::settings() const {
    if (m_options.settingsFile.isEmpty()) {
        return std::make_unique<QSettings>();
    }
    return std::make_unique<QSettings>(m_options.settingsFile, QSettings::IniFormat);
}

// ---------------------------------------------------------------- building the window

void MainWindow::buildActions() {
    // Every action is a window action, so its shortcut works without any menu bar.
    const auto make = [this](const QString& text, const QKeySequence& shortcut, auto slot) {
        auto* action = new QAction(text, this);
        if (!shortcut.isEmpty()) {
            action->setShortcut(shortcut);
        }
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        return action;
    };
    m_newNote = make(tr("New Note"), QKeySequence::New, [this] { newNote(m_tree->selectedFolderId()); });
    m_newFolder = make(tr("New Folder…"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), [this] { askNewFolder(); });
    m_deleteNote = make(tr("Delete Note"), QKeySequence(QStringLiteral("Ctrl+Shift+Backspace")), [this] {
        if (isReadOnlyNote()) {
            askDeletePermanently();
        } else {
            deleteCurrentNote();
        }
    });
    m_restoreNote = make(tr("Recover Note"), QKeySequence(QStringLiteral("Ctrl+Shift+R")), [this] {
        restoreCurrentNote();
    });
    m_pinNote = make(tr("Pin Note"), QKeySequence(QStringLiteral("Ctrl+Shift+P")), [this] { togglePinCurrentNote(); });
    m_exportPdf = make(tr("Export as PDF…"), QKeySequence(QStringLiteral("Ctrl+Shift+E")), [this] { askExportPdf(); });
    m_find = make(tr("Search"), QKeySequence::Find, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    m_attach = make(tr("Attach File…"), QKeySequence(QStringLiteral("Ctrl+Shift+A")), [this] {
        const QStringList files = QFileDialog::getOpenFileNames(this, tr("Attach File"));
        if (!files.isEmpty()) {
            m_editor->insertFiles(files);
        }
    });
    m_attach->setToolTip(tr("Attach a picture, video or file (or paste one with Ctrl+V)"));

    // Resource monitor (global rules): an overlay in the top-right corner, off by default, remembered.
    m_resourceMonitor = make(tr("Resource Monitor"), QKeySequence(QStringLiteral("Ctrl+Shift+M")), [this] {
        setResourceMonitorShown(m_resourceMonitor->isChecked());
        settings()->setValue(QString::fromLatin1(kResourceMonitorKey), m_resourceMonitor->isChecked());
    });
    m_resourceMonitor->setCheckable(true);
    m_resourceMonitor->setVisible(m_options.resourceMonitor != nullptr);

    // Zoom (ADR 0010): the note view, and the whole interface.
    m_noteZoomIn = make(tr("Zoom Note In"), QKeySequence(QStringLiteral("Ctrl+=")), [this] { m_editor->zoomInNote(); });
    m_noteZoomIn->setShortcuts({QKeySequence(QStringLiteral("Ctrl+=")), QKeySequence(QStringLiteral("Ctrl++"))});
    m_noteZoomOut = make(tr("Zoom Note Out"), QKeySequence(QStringLiteral("Ctrl+-")), [this] { m_editor->zoomOutNote(); });
    m_noteZoomReset = make(tr("Actual Note Size"), QKeySequence(QStringLiteral("Ctrl+0")), [this] { m_editor->setZoom(1.0); });
    InterfaceZoom* zoom = m_options.interfaceZoom;
    m_uiZoomIn = make(tr("Bigger Interface"), QKeySequence(QStringLiteral("Ctrl+Alt+=")), [zoom] { zoom->zoomIn(); });
    m_uiZoomOut = make(tr("Smaller Interface"), QKeySequence(QStringLiteral("Ctrl+Alt+-")), [zoom] { zoom->zoomOut(); });
    m_uiZoomReset = make(tr("Actual Interface Size"), QKeySequence(QStringLiteral("Ctrl+Alt+0")), [zoom] { zoom->reset(); });
    for (QAction* action : {m_uiZoomIn, m_uiZoomOut, m_uiZoomReset}) {
        action->setEnabled(zoom != nullptr);
    }
    // Text size of the notes (ADR 0013): a setting, not formatting; also in File → Settings.
    m_textBigger = make(tr("Bigger Text"), QKeySequence(QStringLiteral("Ctrl+]")), [this] { setTextSize(textSize() + 1); });
    m_textSmaller = make(tr("Smaller Text"), QKeySequence(QStringLiteral("Ctrl+[")), [this] { setTextSize(textSize() - 1); });
    m_textReset = make(tr("Default Text Size"), QKeySequence(QStringLiteral("Ctrl+Shift+0")), [this] {
        setTextSize(qRound(NoteDocument::kBodyPointSize));
    });
    m_settings = make(tr("Settings…"), QKeySequence(QStringLiteral("Ctrl+,")), [this] { askSettings(); });
    m_shortcuts = make(tr("Keyboard Shortcuts…"), QKeySequence(QStringLiteral("Ctrl+/")), [this] {
        ShortcutsDialog dialog(actions(), this);
        dialog.exec();
    });

    // Formatting kept deliberately small: paragraph styles and size, lists, table (ADR 0006).
    const auto format = [this, &make](const QString& text, const QString& keys, auto apply) {
        QAction* action = make(text, QKeySequence(keys), apply);
        m_editingActions.append(action);
        return action;
    };
    // H1 and H2 toggle: on a heading of that level they turn the paragraph back into body text.
    const auto toggleStyle = [this](ParagraphStyle style) {
        const bool already = EditorFormatting::paragraphStyleAt(m_editor->textCursor()) == style;
        EditorFormatting::applyParagraphStyle(*m_editor, already ? ParagraphStyle::Body : style);
        syncFormatButtons();
    };
    m_h1 = format(tr("Heading 1"), QStringLiteral("Ctrl+Shift+T"), [toggleStyle] { toggleStyle(ParagraphStyle::Title); });
    m_h2 = format(tr("Heading 2"), QStringLiteral("Ctrl+Shift+H"),
                  [toggleStyle] { toggleStyle(ParagraphStyle::Heading); });
    m_styleActions = {
        m_h1,
        m_h2,
        format(tr("Body"), QStringLiteral("Ctrl+Shift+B"),
               [this] { EditorFormatting::applyParagraphStyle(*m_editor, ParagraphStyle::Body); }),
        format(tr("Code"), QStringLiteral("Ctrl+Shift+C"),
               [this] { EditorFormatting::applyParagraphStyle(*m_editor, ParagraphStyle::Monospaced); }),
    };
    m_listActions = {
        format(tr("Bulleted List"), QStringLiteral("Ctrl+Shift+7"),
               [this] { EditorFormatting::toggleList(*m_editor, ListKind::Bulleted); }),
        format(tr("Numbered List"), QStringLiteral("Ctrl+Shift+9"),
               [this] { EditorFormatting::toggleList(*m_editor, ListKind::Numbered); }),
        format(tr("Checklist"), QStringLiteral("Ctrl+Shift+L"),
               [this] { EditorFormatting::toggleList(*m_editor, ListKind::Checklist); }),
    };
    m_listActions[0]->setIcon(Icons::get(QStringLiteral("list")));
    m_listActions[1]->setIcon(Icons::get(QStringLiteral("list-ordered")));
    m_listActions[2]->setIcon(Icons::get(QStringLiteral("list-checks")));
    m_table = format(tr("Table"), QStringLiteral("Ctrl+Alt+T"), [this] { EditorFormatting::insertTable(*m_editor); });
    m_editingActions.append(m_attach);
    m_bold = format(tr("Bold"), QStringLiteral("Ctrl+B"), [this] {
        EditorFormatting::toggleBold(*m_editor);
        syncFormatButtons();
    });
    for (QAction* action : {m_bold, m_h1, m_h2}) {
        action->setCheckable(true); // the buttons show what is under the cursor
    }
    m_clearFormatting = format(tr("Remove Formatting"), QStringLiteral("Ctrl+\\"), [this] {
        EditorFormatting::clearFormatting(*m_editor);
        syncFormatButtons();
    });
    m_clearFormatting->setToolTip(tr("Remove formatting from the selected text, or from the whole note"));
    // Keys only: italic, underline, tick a checklist item.
    m_keyOnlyActions = {
        m_bold,
        format(tr("Italic"), QStringLiteral("Ctrl+I"), [this] { EditorFormatting::toggleItalic(*m_editor); }),
        format(tr("Underline"), QStringLiteral("Ctrl+U"), [this] { EditorFormatting::toggleUnderline(*m_editor); }),
        format(tr("Mark as Checked"), QStringLiteral("Ctrl+Shift+U"),
               [this] { EditorFormatting::toggleChecked(m_editor->textCursor()); }),
    };
}

QToolButton* MainWindow::toolButton(QAction* action, const QString& icon) {
    auto* button = new QToolButton;
    action->setIcon(Icons::get(icon));
    button->setDefaultAction(action);
    button->setAutoRaise(true);
    m_toolButtons.append(button);
    button->setIconSize(QSize(kToolIconSize, kToolIconSize));
    const QString keys = action->shortcut().toString(QKeySequence::NativeText);
    QString tip = action->toolTip().isEmpty() ? action->text() : action->toolTip();
    tip.remove(u'…');
    button->setToolTip(keys.isEmpty() ? tip : tip + QStringLiteral(" (") + keys + u')');
    return button;
}

QToolButton* MainWindow::menuButton(const QString& icon, const QString& tip, QMenu* menu) {
    auto* button = new QToolButton;
    button->setIcon(Icons::get(icon));
    button->setIconSize(QSize(kToolIconSize, kToolIconSize));
    button->setAutoRaise(true);
    button->setToolTip(tip);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setMenu(menu);
    m_toolButtons.append(button);
    return button;
}

QWidget* MainWindow::buildToolBar() {
    // Only what the owner asked for (ADR 0013, 0014): new note, bold, H1, H2, remove formatting, lists, attachment, Share.
    auto* bar = new QWidget;
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(10, 6, 10, 6);
    row->setSpacing(4);

    row->addWidget(toolButton(m_newNote, QStringLiteral("square-pen")));
    row->addSpacing(12);
    row->addWidget(toolButton(m_bold, QStringLiteral("letter-b")));
    row->addWidget(toolButton(m_h1, QStringLiteral("heading-1")));
    row->addWidget(toolButton(m_h2, QStringLiteral("heading-2")));
    row->addWidget(toolButton(m_clearFormatting, QStringLiteral("remove-formatting")));
    row->addSpacing(8);
    auto* listMenu = new QMenu(this);
    listMenu->addActions(m_listActions);
    row->addWidget(menuButton(QStringLiteral("list"), tr("Lists and checklists"), listMenu));
    row->addWidget(toolButton(m_attach, QStringLiteral("paperclip")));
    row->addStretch(1);

    // Share = export the note as a PDF (the only way of sharing left, ADR 0009).
    auto* share = new QToolButton;
    share->setText(tr("Share"));
    share->setToolButtonStyle(Qt::ToolButtonTextOnly);
    share->setAutoRaise(true);
    share->setToolTip(tr("Export as PDF (Ctrl+Shift+E)"));
    connect(share, &QToolButton::clicked, m_exportPdf, &QAction::trigger);
    m_editingWidgets.append(share);
    row->addWidget(share);
    return bar;
}

void MainWindow::buildMenus() {
    QMenu* file = menuBar()->addMenu(tr("&File"));
    file->addAction(m_newNote);
    file->addAction(m_newFolder);
    file->addSeparator();
    file->addAction(m_exportPdf);
    file->addSeparator();
    file->addAction(m_settings);
    file->addSeparator();
    file->addAction(tr("Close Window"), QKeySequence::Close, this, &QWidget::close);
    file->addAction(tr("Quit"), QKeySequence::Quit, qApp, &QApplication::closeAllWindows);

    QMenu* edit = menuBar()->addMenu(tr("&Edit"));
    // The editor and the search field handle Ctrl+Z, Ctrl+C… themselves: these entries are for the mouse only.
    for (QAction* action : {edit->addAction(tr("Undo"), QKeySequence::Undo, m_editor, &QTextEdit::undo),
                            edit->addAction(tr("Redo"), QKeySequence::Redo, m_editor, &QTextEdit::redo)}) {
        action->setShortcutContext(Qt::WidgetShortcut);
    }
    edit->addSeparator();
    for (QAction* action : {edit->addAction(tr("Cut"), QKeySequence::Cut, m_editor, &QTextEdit::cut),
                            edit->addAction(tr("Copy"), QKeySequence::Copy, m_editor, &QTextEdit::copy),
                            edit->addAction(tr("Paste"), QKeySequence::Paste, m_editor, &QTextEdit::paste),
                            edit->addAction(tr("Select All"), QKeySequence::SelectAll, m_editor,
                                            &QTextEdit::selectAll)}) {
        action->setShortcutContext(Qt::WidgetShortcut);
    }
    edit->addSeparator();
    edit->addAction(m_find);
    edit->addAction(m_attach);

    // No Format and Note menus (ADR 0009): formatting is the toolbar plus keys, note actions are the tree's menu.

    QMenu* view = menuBar()->addMenu(tr("&View"));
    view->addSection(tr("Text"));
    view->addAction(m_textBigger);
    view->addAction(m_textSmaller);
    view->addAction(m_textReset);
    view->addSection(tr("Note"));
    view->addAction(m_noteZoomIn);
    view->addAction(m_noteZoomOut);
    view->addAction(m_noteZoomReset);
    if (m_options.interfaceZoom) {
        view->addSection(tr("Interface"));
        view->addAction(m_uiZoomIn);
        view->addAction(m_uiZoomOut);
        view->addAction(m_uiZoomReset);
    }
    if (m_options.resourceMonitor) {
        view->addSeparator();
        view->addAction(m_resourceMonitor);
    }

    QMenu* help = menuBar()->addMenu(tr("&Help"));
    if (!m_options.logFolder.isEmpty()) {
        help->addAction(tr("Open Log Folder"), this, [this] {
            qCInfo(lcUi) << "open log folder";
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_options.logFolder));
        });
    }
    help->addAction(m_shortcuts);
    help->addSeparator();
    help->addAction(tr("About SillyNotes"), this, [this] {
        AboutDialog about(QFileInfo(m_store.databasePath()).absolutePath(), m_options.logFolder, this);
        about.exec();
    });
}

void MainWindow::syncFormatButtons() {
    const ParagraphStyle style = EditorFormatting::paragraphStyleAt(m_editor->textCursor());
    m_bold->setChecked(m_editor->fontWeight() >= QFont::Bold);
    m_h1->setChecked(style == ParagraphStyle::Title);
    m_h2->setChecked(style == ParagraphStyle::Heading);
}

int MainWindow::textSize() const {
    return qRound(m_editor->font().pointSizeF());
}

void MainWindow::setTextSize(int points) {
    const int size = std::clamp(points, SettingsDialog::kMinTextSize, SettingsDialog::kMaxTextSize);
    m_editor->setBodyPointSize(size);
    settings()->setValue(QString::fromLatin1(kTextSizeKey), size);
    statusBar()->showMessage(tr("Text size %1 pt").arg(size), kStatusMessageMs / 2);
}

void MainWindow::askSettings() {
    InterfaceZoom* zoom = m_options.interfaceZoom;
    SettingsDialog dialog(textSize(), zoom ? zoom->factor() : -1.0, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    setTextSize(dialog.textSize());
    if (zoom) {
        zoom->setFactor(dialog.interfaceSize());
    }
}
void MainWindow::buildUi() {
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(Icons::get(QStringLiteral("search")), QLineEdit::LeadingPosition);
    connect(m_search, &QLineEdit::textChanged, this, [this] { refreshTree(); });

    m_tree = new NoteTree;
    m_tree->setBackgroundColor(kSidebarBackground);
    connect(m_tree, &NoteTree::noteSelected, this, &MainWindow::loadNote);
    connect(m_tree, &NoteTree::menuRequested, this, &MainWindow::showRowMenu);
    connect(m_tree, &NoteTree::newNoteRequested, this, [this](const QString& folderId) { newNote(folderId); });
    connect(m_tree, &NoteTree::noteDropped, this, &MainWindow::dropNote);
    // Delete in the tree moves the selected note to Recently Deleted.
    auto* deleteKey = new QAction(m_tree);
    deleteKey->setShortcut(QKeySequence::Delete);
    deleteKey->setShortcutContext(Qt::WidgetShortcut);
    connect(deleteKey, &QAction::triggered, m_deleteNote, &QAction::trigger);
    m_tree->addAction(deleteKey);

    auto* sidebar = new FilledPanel(kSidebarBackground);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(8, 10, 8, 8);
    sidebarLayout->setSpacing(8);
    sidebarLayout->addWidget(m_search);
    sidebarLayout->addWidget(m_tree, 1);

    m_editor = new NoteEditor(m_attachments, m_options);
    m_editor->setPlaceholderText(tr("No note selected"));
    m_banner = new QLabel(tr("This note is in Recently Deleted. <a href=\"restore\">Recover it</a> to edit it."));
    m_banner->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    m_banner->setContentsMargins(14, 6, 14, 6);
    m_banner->hide();
    connect(m_banner, &QLabel::linkActivated, this, [this] { restoreCurrentNote(); });
    m_toolBar = buildToolBar();
    buildMenus();
    connect(m_editor, &QTextEdit::currentCharFormatChanged, this, [this] { syncFormatButtons(); });
    connect(m_editor, &QTextEdit::cursorPositionChanged, this, [this] { syncFormatButtons(); });
    auto* editorPanel = new FilledPanel(Qt::white);
    m_editor->viewport()->setAutoFillBackground(false);
    auto* editorLayout = new QVBoxLayout(editorPanel);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(0);
    editorLayout->addWidget(m_toolBar);
    editorLayout->addWidget(m_banner);
    editorLayout->addWidget(m_editor, 1);

    auto* splitter = new QSplitter;
    splitter->setHandleWidth(1);
    splitter->addWidget(sidebar);
    splitter->addWidget(editorPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({kSidebarWidth, 850});
    splitter->setChildrenCollapsible(false);
    setCentralWidget(splitter);
    statusBar()->setSizeGripEnabled(false);

    connect(m_editor, &NoteEditor::edited, this, &MainWindow::onEdited);
    connect(m_editor, &NoteEditor::textFilesDropped, this, &MainWindow::importTextFiles);
    m_tree->setFocus(); // not the search field: its focus ring would be the first thing the user sees
}

void MainWindow::showRowMenu(NoteTree::RowKind kind, const QString& id, const QPoint& globalPos) {
    QMenu menu(this);
    switch (kind) {
    case NoteTree::RowKind::Pinned:
        return; // nothing to rename or delete (unpin from a note's own menu)
    case NoteTree::RowKind::Folder:
        if (!id.isEmpty()) {
            menu.addAction(Icons::get(QStringLiteral("square-pen")), tr("New Note"), this, [this, id] { newNote(id); });
            menu.addSeparator();
            // "Notes", the default folder, keeps its name and cannot be deleted (ADR 0012).
            if (!m_store.isDefaultFolder(id)) {
                menu.addAction(tr("Rename Folder…"), this, [this, id] { askRenameFolder(id); });
                menu.addAction(tr("Delete Folder…"), this, [this, id] { askDeleteFolder(id); });
                menu.addSeparator();
            }
        }
        menu.addAction(Icons::get(QStringLiteral("folder-plus")), tr("New Folder…"), this, [this] { askNewFolder(); });
        break;
    case NoteTree::RowKind::Trash: {
        QAction* empty = menu.addAction(tr("Empty Recently Deleted…"), this, [this] { askEmptyTrash(); });
        empty->setEnabled(!trashNoteIds().isEmpty());
        break;
    }
    case NoteTree::RowKind::Note: {
        openNote(id);
        if (isReadOnlyNote()) {
            menu.addAction(Icons::get(QStringLiteral("undo-2")), tr("Recover Note"), this,
                           [this] { restoreCurrentNote(); });
            menu.addAction(tr("Delete Permanently…"), this, [this] { askDeletePermanently(); });
            break;
        }
        const NoteSummary* note = summaryOf(id);
        menu.addAction(Icons::get(QStringLiteral("pin")), note && note->pinned ? tr("Unpin Note") : tr("Pin Note"),
                       this, [this] { togglePinCurrentNote(); });
        QMenu* move = menu.addMenu(Icons::get(QStringLiteral("folder")), tr("Move to"));
        for (const Folder& folder : std::as_const(m_folders)) {
            QAction* action = move->addAction(folder.name, this, [this, folderId = folder.id] {
                moveCurrentNote(folderId);
            });
            action->setEnabled(note && (note->pinned || note->folderId != folder.id));
        }
        menu.addSeparator();
        menu.addAction(m_exportPdf);
        menu.addSeparator();
        menu.addAction(Icons::get(QStringLiteral("trash")), tr("Delete Note"), this, [this] { deleteCurrentNote(); });
        break;
    }
    }
    menu.exec(globalPos);
}

// ---------------------------------------------------------------- following the store

void MainWindow::scheduleRefresh() {
    // Coalesced and queued: a save inside a key press never rebuilds the tree in the middle of it.
    if (m_refreshPending) {
        return;
    }
    m_refreshPending = true;
    QTimer::singleShot(0, this, [this] {
        if (m_refreshPending) {
            refreshNow();
        }
    });
}

void MainWindow::refreshNow() {
    m_refreshPending = false;
    m_folders = m_store.folders();
    m_notes = m_store.notes();
    syncOpenNote();
    refreshTree();
}

const NoteSummary* MainWindow::summaryOf(const QString& id) const {
    for (const NoteSummary& note : m_notes) {
        if (note.id == id) {
            return &note;
        }
    }
    return nullptr;
}

QStringList MainWindow::visibleNoteIds() const {
    return m_tree->noteIds(false);
}

QStringList MainWindow::trashNoteIds() const {
    return m_tree->noteIds(true);
}

void MainWindow::refreshTree() {
    m_tree->rebuild(m_folders, m_notes, m_search->text().trimmed());
    if (!m_currentId.isEmpty() && summaryOf(m_currentId)) {
        m_tree->selectNote(m_currentId);
    } else if (!m_dirty) {
        const QStringList ids = visibleNoteIds();
        if (ids.isEmpty()) {
            if (!m_tree->selectedNoteId().isEmpty()) {
                m_tree->setCurrentItem(nullptr); // the last note, now in Recently Deleted: a click there must open it
            }
            showNoNote();
        } else {
            openNote(ids.first());
        }
    }
    updateActions();
}

void MainWindow::syncOpenNote() {
    if (m_currentId.isEmpty()) {
        return;
    }
    const NoteSummary* current = summaryOf(m_currentId);
    if (!current || current->revision != m_baseRevision) {
        if (m_dirty) {
            // Someone else changed or removed the note under our unsaved edits: save ours as a copy now.
            saveNow();
            return;
        }
        if (!current) {
            showNoNote();
            return;
        }
        // Another window saved this note: show its text, keeping the cursor roughly where it was.
        if (const std::optional<Note> fresh = m_store.note(m_currentId)) {
            const int position = m_editor->textCursor().position();
            const int scroll = m_editor->verticalScrollBar()->value();
            m_editor->loadHtml(fresh->html);
            QTextCursor cursor = m_editor->textCursor();
            cursor.setPosition(qMin(position, m_editor->document()->characterCount() - 1));
            m_editor->setTextCursor(cursor);
            m_editor->verticalScrollBar()->setValue(scroll);
            m_baseRevision = fresh->summary.revision;
        }
    }
    const bool deleted = current && current->isDeleted();
    m_editor->setReadOnly(deleted);
    m_banner->setVisible(deleted);
}

// ---------------------------------------------------------------- the open note

void MainWindow::loadNote(const QString& id) {
    if (id.isEmpty() || id == m_currentId) {
        return;
    }
    const QString previous = m_currentId;
    saveNow();
    const std::optional<Note> note = m_store.note(id);
    if (!note) {
        return;
    }
    m_currentId = id;
    m_baseRevision = note->summary.revision;
    m_dirty = false;
    m_editor->loadHtml(note->html);
    m_editor->setReadOnly(note->summary.isDeleted());
    m_editor->setEnabled(true);
    m_banner->setVisible(note->summary.isDeleted());
    m_editor->moveCursor(QTextCursor::End);
    discardIfEmpty(previous);
    updateActions();
}

void MainWindow::openNote(const QString& id) {
    loadNote(id);
    m_tree->selectNote(id);
}

void MainWindow::showNoNote() {
    m_currentId.clear();
    m_baseRevision = 0;
    m_dirty = false;
    m_editor->clearNote();
    m_editor->setReadOnly(true);
    m_editor->setEnabled(false);
    m_banner->hide();
    updateActions();
}

bool MainWindow::isReadOnlyNote() const {
    const NoteSummary* current = summaryOf(m_currentId);
    return current && current->isDeleted();
}

void MainWindow::onEdited() {
    if (m_currentId.isEmpty() || m_editor->isReadOnly()) {
        return;
    }
    m_dirty = true;
    m_autosave.start();
}

bool MainWindow::saveNow() {
    m_autosave.stop();
    if (m_currentId.isEmpty() || !m_dirty) {
        return true;
    }
    const NoteContent content = NoteText::contentOf(m_editor->noteDocument());
    const SaveOutcome outcome = m_store.saveNote(m_currentId, m_baseRevision, content);
    switch (outcome.result) {
    case SaveResult::Saved:
        m_baseRevision = outcome.revision;
        m_dirty = false;
        return true;
    case SaveResult::Conflict:
    case SaveResult::NotFound:
        saveConflictCopy();
        return true;
    case SaveResult::Failed:
        qCCritical(lcUi).noquote() << "could not save note" << m_currentId << ":" << m_store.lastError();
        statusBar()->showMessage(tr("Could not save the note: %1").arg(m_store.lastError()), kStatusMessageMs);
        return false;
    }
    return false;
}

void MainWindow::saveConflictCopy() {
    // Nothing is overwritten and nothing is lost: the other version stays, ours becomes a new note next to it.
    std::unique_ptr<QTextDocument> copy(m_editor->noteDocument().clone());
    for (QTextBlock block = copy->begin(); block.isValid(); block = block.next()) {
        if (!block.text().trimmed().isEmpty()) {
            QTextCursor cursor(block);
            cursor.movePosition(QTextCursor::EndOfBlock);
            cursor.insertText(QString::fromLatin1(kConflictSuffix));
            break;
        }
    }
    const NoteContent content = NoteText::contentOf(*copy);
    QString folderId;
    if (const NoteSummary* original = summaryOf(m_currentId); original && !original->isDeleted()) {
        folderId = original->folderId;
    }
    const bool folderExists = std::any_of(m_folders.cbegin(), m_folders.cend(),
                                          [&folderId](const Folder& folder) { return folder.id == folderId; });
    if (!folderExists) {
        folderId = m_store.defaultFolderId();
    }
    const QString id = m_store.createNote(folderId, content);
    if (id.isEmpty()) {
        qCCritical(lcUi).noquote() << "could not save conflict copy of" << m_currentId << ":" << m_store.lastError();
        statusBar()->showMessage(tr("Could not save the note: %1").arg(m_store.lastError()), kStatusMessageMs);
        return;
    }
    qCWarning(lcUi).noquote() << "note" << m_currentId << "changed elsewhere; edits saved as conflict copy" << id;
    m_currentId = id;
    m_baseRevision = 1;
    m_dirty = false;
    m_editor->loadHtml(content.html);
    m_editor->setReadOnly(false);
    m_banner->hide();
    statusBar()->showMessage(
        tr("This note was changed in another window, so your version was saved as a separate copy."),
        kStatusMessageMs * 2);
}

void MainWindow::discardIfEmpty(const QString& id) {
    // A note left without any text or attachment is removed when the user moves on, as in Notes.
    if (id.isEmpty() || id == m_currentId) {
        return;
    }
    const std::optional<Note> note = m_store.note(id);
    if (note && !note->summary.isDeleted() && isEmptyContent(note->summary) &&
        !note->html.contains(QStringLiteral("<table"))) {
        m_store.deleteNotePermanently(id);
    }
}

QString MainWindow::newNote(const QString& folderId) {
    saveNow();
    const bool folderExists = std::any_of(m_folders.cbegin(), m_folders.cend(),
                                          [&folderId](const Folder& folder) { return folder.id == folderId; });
    const QString target = folderExists ? folderId : m_store.defaultFolderId();
    if (!m_search->text().isEmpty()) {
        m_search->clear();
    }
    const QString previous = m_currentId;
    const QString id = m_store.createNote(target, NoteContent{});
    qCInfo(lcUi).noquote() << "new note" << id << "in folder" << target;
    if (id.isEmpty()) {
        statusBar()->showMessage(tr("Could not create a note: %1").arg(m_store.lastError()), kStatusMessageMs);
        return {};
    }
    m_currentId = id;
    m_baseRevision = 1;
    m_dirty = false;
    m_editor->clearNote();
    m_editor->setEnabled(true);
    m_editor->setReadOnly(false);
    m_banner->hide();
    // A new note starts as plain body text (ADR 0013): its first line is still its title in the list.
    m_editor->setFocus();
    discardIfEmpty(previous);
    m_tree->setFolderExpanded(target, true);
    refreshNow();
    return id;
}

// ---------------------------------------------------------------- note and folder actions

bool MainWindow::dropNote(const QString& noteId, NoteTree::RowKind target, const QString& folderId) {
    saveNow();
    const NoteSummary* note = summaryOf(noteId);
    if (!note) {
        return false;
    }
    const bool deleted = note->isDeleted();
    bool ok = false;
    switch (target) {
    case NoteTree::RowKind::Folder:
        // Out of Recently Deleted: recover first. Moving also unpins.
        ok = (!deleted || m_store.restoreNote(noteId)) &&
             ((!note->pinned && note->folderId == folderId) || m_store.moveNote(noteId, folderId));
        if (ok) {
            m_tree->setFolderExpanded(folderId, true);
        }
        break;
    case NoteTree::RowKind::Pinned:
        ok = (!deleted || m_store.restoreNote(noteId)) && m_store.setPinned(noteId, true);
        break;
    case NoteTree::RowKind::Trash:
        if (deleted) {
            return true;
        }
        if (noteId == m_currentId) {
            deleteCurrentNote();
            return true;
        }
        ok = m_store.trashNote(noteId);
        break;
    case NoteTree::RowKind::Note:
        return false; // not a drop target
    }
    qCInfo(lcUi).noquote() << "note" << noteId << "dropped on" << static_cast<int>(target) << folderId
                           << (ok ? "ok" : "FAILED");
    refreshNow();
    return ok;
}

QStringList MainWindow::importTextFiles(const QStringList& paths) {
    // Each text file becomes a note in the folder of the open note (ADR 0011); the last one is opened.
    saveNow();
    QString folderId = m_tree->selectedFolderId();
    if (const NoteSummary* current = summaryOf(m_currentId); current && !current->isDeleted()) {
        folderId = current->folderId;
    }
    if (folderId.isEmpty()) {
        folderId = m_store.defaultFolderId();
    }
    QStringList created;
    for (const QString& path : paths) {
        const std::optional<NoteContent> content = TextFileImport::noteFromFile(path);
        if (!content) {
            continue;
        }
        const QString id = m_store.createNote(folderId, *content);
        if (!id.isEmpty()) {
            created.append(id);
        }
    }
    qCInfo(lcUi) << "imported" << created.size() << "of" << paths.size() << "text files as notes";
    if (!created.isEmpty()) {
        m_tree->setFolderExpanded(folderId, true);
        refreshNow();
        openNote(created.last());
        statusBar()->showMessage(created.size() == 1 ? tr("The text file is now a note.")
                                                     : tr("%1 text files are now notes.").arg(created.size()),
                                 kStatusMessageMs);
    } else {
        statusBar()->showMessage(tr("The file could not be read as text."), kStatusMessageMs);
    }
    return created;
}

QString MainWindow::createFolder(const QString& name) {
    if (name.trimmed().isEmpty()) {
        return {};
    }
    const QString id = m_store.createFolder(name);
    refreshNow();
    return id;
}

void MainWindow::setSearchText(const QString& text) {
    m_search->setText(text);
}

void MainWindow::moveCurrentNote(const QString& folderId) {
    saveNow();
    if (!m_currentId.isEmpty() && m_store.moveNote(m_currentId, folderId)) {
        m_tree->setFolderExpanded(folderId, true);
        refreshNow();
    }
}

void MainWindow::togglePinCurrentNote() {
    if (const NoteSummary* current = summaryOf(m_currentId); current && !current->isDeleted()) {
        const bool pin = !current->pinned;
        if (m_store.setPinned(m_currentId, pin) && !pin) {
            m_tree->setFolderExpanded(m_store.defaultFolderId(), true); // where the note is now
        }
        refreshNow();
    }
}

void MainWindow::deleteCurrentNote() {
    if (m_currentId.isEmpty() || isReadOnlyNote()) {
        return;
    }
    saveNow();
    const QStringList ids = visibleNoteIds();
    const qsizetype index = ids.indexOf(m_currentId);
    const QString deleted = m_currentId;
    if (!m_store.trashNote(deleted)) {
        return;
    }
    qCInfo(lcUi).noquote() << "note" << deleted << "moved to Recently Deleted";
    // Open the neighbour instead of leaving the editor empty.
    QString next;
    if (index >= 0 && index + 1 < ids.size()) {
        next = ids.at(index + 1);
    } else if (index > 0) {
        next = ids.at(index - 1);
    }
    m_currentId.clear();
    m_dirty = false;
    if (!next.isEmpty()) {
        loadNote(next);
    }
    refreshNow();
    statusBar()->showMessage(tr("Note moved to Recently Deleted."), kStatusMessageMs);
}

void MainWindow::restoreCurrentNote() {
    if (!isReadOnlyNote()) {
        return;
    }
    if (m_store.restoreNote(m_currentId)) {
        qCInfo(lcUi).noquote() << "note" << m_currentId << "recovered";
        refreshNow();
        statusBar()->showMessage(tr("Note recovered."), kStatusMessageMs);
    }
}

void MainWindow::deleteCurrentNotePermanently() {
    if (!isReadOnlyNote()) {
        return;
    }
    const QString id = m_currentId;
    m_currentId.clear();
    m_dirty = false;
    m_store.deleteNotePermanently(id);
    qCInfo(lcUi).noquote() << "note" << id << "deleted permanently";
    refreshNow();
}

bool MainWindow::exportCurrentNoteToPdf(const QString& path) {
    if (m_currentId.isEmpty()) {
        return false;
    }
    saveNow();
    const NoteSummary* current = summaryOf(m_currentId);
    const QString title = NoteTree::titleOf(current ? *current : NoteSummary{});
    QElapsedTimer timer;
    timer.start();
    const bool ok = PdfExporter::exportNote(m_editor->noteDocument().toHtml(), title, m_attachments, path,
                                            m_editor->font().pointSizeF());
    if (ok) {
        qCInfo(lcFiles).noquote() << "PDF of note" << m_currentId << "written to" << path << "in" << timer.elapsed()
                                  << "ms";
    } else {
        qCWarning(lcFiles).noquote() << "PDF of note" << m_currentId << "could not be written to" << path;
    }
    return ok;
}


void MainWindow::updateActions() {
    const NoteSummary* current = summaryOf(m_currentId);
    const bool hasNote = !m_currentId.isEmpty();
    const bool deleted = current && current->isDeleted();
    const bool editable = hasNote && !deleted;
    m_deleteNote->setEnabled(hasNote);
    m_restoreNote->setEnabled(deleted);
    m_pinNote->setEnabled(editable);
    m_exportPdf->setEnabled(hasNote);
    for (QAction* action : std::as_const(m_editingActions)) {
        action->setEnabled(editable);
    }
    for (QWidget* widget : std::as_const(m_editingWidgets)) {
        widget->setEnabled(editable);
    }
    syncFormatButtons(); // a loaded note does not always change the char format
}

// ---------------------------------------------------------------- dialogs

void MainWindow::askNewFolder() {
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("New Folder"), tr("Name:"), QLineEdit::Normal, tr("New Folder"), &ok);
    if (ok) {
        createFolder(name);
    }
}

void MainWindow::askRenameFolder(const QString& folderId) {
    QString current;
    for (const Folder& folder : std::as_const(m_folders)) {
        if (folder.id == folderId) {
            current = folder.name;
        }
    }
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("Rename Folder"), tr("Name:"), QLineEdit::Normal, current, &ok);
    if (ok && !name.trimmed().isEmpty()) {
        m_store.renameFolder(folderId, name);
        refreshNow();
    }
}

void MainWindow::askDeleteFolder(const QString& folderId) {
    if (m_folders.size() <= 1) {
        QMessageBox::information(this, tr("Delete Folder"), tr("The last folder cannot be deleted."));
        return;
    }
    const auto answer = QMessageBox::question(
        this, tr("Delete Folder"),
        tr("Delete this folder? Its notes go to Recently Deleted, where you can still recover them."));
    if (answer == QMessageBox::Yes) {
        saveNow();
        m_store.deleteFolder(folderId);
        refreshNow();
    }
}

void MainWindow::askEmptyTrash() {
    const auto answer = QMessageBox::question(
        this, tr("Empty Recently Deleted"),
        tr("Delete all notes in Recently Deleted for good? This cannot be undone."));
    if (answer == QMessageBox::Yes) {
        qCInfo(lcUi) << "empty Recently Deleted";
        m_store.emptyTrash();
        refreshNow();
    }
}

void MainWindow::askDeletePermanently() {
    const auto answer = QMessageBox::question(this, tr("Delete Permanently"),
                                              tr("Delete this note for good? This cannot be undone."));
    if (answer == QMessageBox::Yes) {
        deleteCurrentNotePermanently();
    }
}

void MainWindow::askExportPdf() {
    if (m_currentId.isEmpty()) {
        return;
    }
    const NoteSummary* current = summaryOf(m_currentId);
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString suggested =
        QDir(folder).filePath(PdfExporter::fileNameFor(current ? NoteTree::titleOf(*current) : QString()));
    const QString path = QFileDialog::getSaveFileName(this, tr("Export as PDF"), suggested, tr("PDF (*.pdf)"));
    if (path.isEmpty()) {
        return;
    }
    if (exportCurrentNoteToPdf(path)) {
        statusBar()->showMessage(tr("Exported to %1").arg(QDir::toNativeSeparators(path)), kStatusMessageMs);
    } else {
        QMessageBox::warning(this, tr("Export as PDF"), tr("Could not write %1.").arg(QDir::toNativeSeparators(path)));
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveNow();
    const QString current = m_currentId;
    m_currentId.clear();
    discardIfEmpty(current);
    const std::unique_ptr<QSettings> stored = settings();
    stored->setValue(QString::fromLatin1(kGeometryKey), saveGeometry());
    if (auto* splitter = findChild<QSplitter*>()) {
        stored->setValue(QString::fromLatin1(kSplitterKey), splitter->saveState());
    }
    event->accept();
}
