#pragma once

#include <QDialog>

class QLabel;

// Help → About: who makes SillyNotes, and where the notes and the logs are. A click on a folder copies its path to the
// clipboard (the label then says so); the studio link opens in the browser.
class AboutDialog final : public QDialog {
    Q_OBJECT

public:
    static constexpr auto kStudioName = "RepoGamesStudio";
    static constexpr auto kStudioUrl = "https://therepo90.github.io";

    AboutDialog(const QString& notesFolder, const QString& logFolder, QWidget* parent = nullptr);

    // Puts the path on the clipboard and shows "Copied" next to it (also what a click on the path does).
    void copyPath(const QString& path);

private:
    QLabel* m_copied = nullptr;
};
