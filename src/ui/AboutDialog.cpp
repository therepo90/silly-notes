#include "ui/AboutDialog.h"

#include "core/LogCategories.h"
#include "ui/AppIcon.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr auto kCopyScheme = "copy";

// A path shown as a link; activating it hands the path back through the "copy:" scheme.
QLabel* pathLabel(const QString& path) {
    const QString native = QDir::toNativeSeparators(path);
    auto* label = new QLabel(QStringLiteral("<a href=\"%1:%2\">%3</a>")
                                 .arg(QString::fromLatin1(kCopyScheme),
                                      QString::fromLatin1(QUrl::toPercentEncoding(native)), native.toHtmlEscaped()));
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    label->setToolTip(QObject::tr("Click to copy the path"));
    return label;
}

} // namespace

AboutDialog::AboutDialog(const QString& notesFolder, const QString& logFolder, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("About SillyNotes"));

    auto* icon = new QLabel;
    icon->setPixmap(QPixmap::fromImage(AppIcon::image(64)));
    auto* title = new QLabel(tr("<b style=\"font-size:15pt\">SillyNotes</b><br>Version %1<br>by %2 – "
                                "<a href=\"%3\">therepo90.github.io</a>")
                                 .arg(QApplication::applicationVersion(), QString::fromLatin1(kStudioName),
                                      QString::fromLatin1(kStudioUrl)));
    title->setOpenExternalLinks(true);
    title->setTextInteractionFlags(Qt::TextBrowserInteraction);
    auto* header = new QHBoxLayout;
    header->addWidget(icon);
    header->addSpacing(12);
    header->addWidget(title, 1);

    auto* folders = new QFormLayout;
    QLabel* notes = pathLabel(notesFolder);
    QLabel* logs = pathLabel(logFolder);
    folders->addRow(tr("Notes:"), notes);
    folders->addRow(tr("Logs:"), logs);
    for (QLabel* label : {notes, logs}) {
        connect(label, &QLabel::linkActivated, this, [this](const QString& link) {
            const QUrl url(link);
            copyPath(QUrl::fromPercentEncoding(url.path().toUtf8()));
        });
    }
    m_copied = new QLabel;
    m_copied->setStyleSheet(QStringLiteral("color: #2e8b57;"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(header);
    layout->addSpacing(10);
    layout->addWidget(new QLabel(tr("Your notes are kept privately on this computer. Click a folder to copy its "
                                    "path.")));
    layout->addLayout(folders);
    layout->addWidget(m_copied);
    layout->addWidget(buttons);
}

void AboutDialog::copyPath(const QString& path) {
    const QString native = QDir::toNativeSeparators(path);
    QApplication::clipboard()->setText(native);
    m_copied->setText(tr("Copied: %1").arg(native));
    qCInfo(lcUi) << "copied a folder path from About";
}
