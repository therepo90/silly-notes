#pragma once

#include <QLoggingCategory>

// One logging category per area (global rules, "Logging"). Turn detail on with QT_LOGGING_RULES, e.g.
// "sillynotes.store.debug=true".
Q_DECLARE_LOGGING_CATEGORY(lcApp)       // sillynotes.app: start, stop, windows
Q_DECLARE_LOGGING_CATEGORY(lcStore)     // sillynotes.store: database operations
Q_DECLARE_LOGGING_CATEGORY(lcFiles)     // sillynotes.files: attachments, PDF, clipboard
Q_DECLARE_LOGGING_CATEGORY(lcUi)        // sillynotes.ui: user actions
Q_DECLARE_LOGGING_CATEGORY(lcResources) // sillynotes.resources: memory, CPU, threads, handles
