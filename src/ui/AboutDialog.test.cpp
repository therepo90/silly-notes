#include "ui/AboutDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QLabel>
#include <QTest>

class AboutDialogTest final : public QObject {
    Q_OBJECT

private:
    static QLabel* labelLinkingTo(const AboutDialog& dialog, const QString& path) {
        for (QLabel* label : dialog.findChildren<QLabel*>()) {
            if (label->text().contains(QDir::toNativeSeparators(path).toHtmlEscaped())) {
                return label;
            }
        }
        return nullptr;
    }

private slots:
    void namesTheStudio() {
        const AboutDialog dialog(QStringLiteral("C:/notes"), QStringLiteral("C:/logs"));

        bool found = false;
        for (const QLabel* label : dialog.findChildren<QLabel*>()) {
            found = found || (label->text().contains(QStringLiteral("RepoGamesStudio")) &&
                              label->text().contains(QStringLiteral("therepo90.github.io")));
        }
        QVERIFY(found);
    }

    void clickOnAFolderCopiesItsPath() {
        const QString notes = QStringLiteral("C:/Users/Me/Silly Notes ąę");
        AboutDialog dialog(notes, QStringLiteral("C:/logs"));
        QLabel* label = labelLinkingTo(dialog, notes);
        QVERIFY(label);
        const QString href = label->text().section(QLatin1Char('"'), 1, 1);

        emit label->linkActivated(href);

        QCOMPARE(QApplication::clipboard()->text(), QDir::toNativeSeparators(notes));
    }
};

QTEST_MAIN(AboutDialogTest)
#include "AboutDialog.test.moc"