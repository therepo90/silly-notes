#pragma once

#include <QString>

class InterfaceZoom;
class ResourceMonitor;

// The "Aa" menu: one style per paragraph, as in Apple Notes.
enum class ParagraphStyle {
    Title,
    Heading,
    Subheading,
    Body,
    Monospaced,
};

enum class ListKind {
    Bulleted,
    Numbered,
    Checklist,
};

struct MainWindowOptions {
    // Edits are saved this long after the last keystroke (and always when leaving the note or the window).
    int autosaveDelayMs = 600;
    // And every this often while there are unsaved edits, even when typing never pauses; 0 = off.
    int periodicSaveMs = 30000;
    // Window geometry; empty = the user's settings. Tests pass a temporary .ini so they never touch the user's.
    QString settingsFile;
    // Timeout for reading a pasted video's frame.
    int videoThumbnailTimeoutMs = 8000;
    // The process's resource monitor (not owned); null = no overlay (tests).
    ResourceMonitor* resourceMonitor = nullptr;
    // The process's interface size (not owned); null = no interface zoom (tests use the default style).
    InterfaceZoom* interfaceZoom = nullptr;
    // Where the log files are, for "Open Log Folder"; empty hides the action.
    QString logFolder;
};
