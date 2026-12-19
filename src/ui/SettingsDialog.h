#pragma once

#include <QDialog>

class QComboBox;
class QSpinBox;

// File → Settings (ADR 0013): the notes' text size, and the interface size when the app has one. The same values are
// also changed from the View menu (Bigger / Smaller Text, Bigger / Smaller Interface).
class SettingsDialog final : public QDialog {
    Q_OBJECT

public:
    static constexpr int kMinTextSize = 8;
    static constexpr int kMaxTextSize = 24;

    // `interfaceSize` < 0 hides the interface row (no InterfaceZoom, e.g. in tests).
    SettingsDialog(int textSize, double interfaceSize, QWidget* parent = nullptr);

    [[nodiscard]] int textSize() const;
    [[nodiscard]] double interfaceSize() const;

private:
    QSpinBox* m_textSize = nullptr;
    QComboBox* m_interfaceSize = nullptr;
};
