#pragma once

#include "core/NoteModels.h"

#include <QByteArray>
#include <QString>

#include <optional>

// Text files pasted or dropped into SillyNotes become notes of their own (ADR 0011), not attachments: the file name is
// the title, the text the body – code in a code block, Markdown as formatted text, anything else as paragraphs.
class TextFileImport final {
public:
    // Bigger files stay attachments: a note is for reading, not for a 50 MB log.
    static constexpr qint64 kMaxBytes = 2 * 1024 * 1024;

    enum class Kind {
        Plain,    // .txt, .log, .csv, no extension…
        Markdown, // .md, .markdown
        Code,     // .sh, .py, .cpp, .json, .xml…
    };

    // A file whose type says text (.txt, .sh, .md, source code…), or whose content is text when the type says
    // nothing (no extension, unknown extension). Pictures, videos, audio and binary files are not.
    [[nodiscard]] static bool isTextFile(const QString& path);
    [[nodiscard]] static Kind kindOf(const QString& path);
    // True when the bytes contain no NUL and decode as text (UTF-8 or, failing that, no control characters).
    [[nodiscard]] static bool looksLikeText(const QByteArray& bytes);
    // UTF-8 (with or without BOM), else the system's 8-bit encoding.
    [[nodiscard]] static QString decode(const QByteArray& bytes);
    // The note for the file; nullopt when it cannot be read or is not text.
    [[nodiscard]] static std::optional<NoteContent> noteFromFile(const QString& path);
};
