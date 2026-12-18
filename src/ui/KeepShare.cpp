#include "ui/KeepShare.h"

#include "core/NoteText.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QMimeData>
#include <QTextDocument>

QUrl KeepShare::newNoteUrl() {
    // Google's own short link that opens an empty note in Keep's web app.
    return QUrl(QStringLiteral("https://keep.new"));
}

QMimeData* KeepShare::clipboardData(const QTextDocument& document) {
    auto* data = new QMimeData;
    data->setText(NoteText::shareText(document));
    return data;
}

bool KeepShare::send(const QTextDocument& document) {
    QGuiApplication::clipboard()->setMimeData(clipboardData(document));
    return QDesktopServices::openUrl(newNoteUrl());
}
