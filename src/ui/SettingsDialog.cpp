#include "ui/SettingsDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>

namespace {

constexpr int kMinInterfacePercent = 80;
constexpr int kMaxInterfacePercent = 200;
constexpr int kInterfaceStepPercent = 10;

} // namespace

SettingsDialog::SettingsDialog(int textSize, double interfaceSize, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Settings"));

    m_textSize = new QSpinBox;
    m_textSize->setRange(kMinTextSize, kMaxTextSize);
    m_textSize->setSuffix(tr(" pt"));
    m_textSize->setValue(textSize);

    auto* form = new QFormLayout;
    form->addRow(tr("Text size in notes:"), m_textSize);

    if (interfaceSize > 0) {
        m_interfaceSize = new QComboBox;
        for (int percent = kMinInterfacePercent; percent <= kMaxInterfacePercent; percent += kInterfaceStepPercent) {
            m_interfaceSize->addItem(QStringLiteral("%1 %").arg(percent), percent / 100.0);
        }
        const int current = static_cast<int>(std::lround(interfaceSize * 100));
        m_interfaceSize->setCurrentIndex(qMax(0, (current - kMinInterfacePercent) / kInterfaceStepPercent));
        form->addRow(tr("Interface size:"), m_interfaceSize);
    }

    auto* hint = new QLabel(tr("Also in View: Bigger / Smaller Text (Ctrl+] / Ctrl+[) and Interface (Ctrl+Alt+= / -)."));
    hint->setWordWrap(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(hint);
    layout->addWidget(buttons);
}

int SettingsDialog::textSize() const {
    return m_textSize->value();
}

double SettingsDialog::interfaceSize() const {
    return m_interfaceSize ? m_interfaceSize->currentData().toDouble() : -1.0;
}
