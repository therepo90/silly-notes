#pragma once

#include <oclero/qlementine/style/Theme.hpp>

#include <QObject>

// View → Interface size (ADR 0010): scales every control, icon, spacing and UI font at once, live, by giving the
// Qlementine style a scaled copy of the base theme (the style then refreshes all windows). One per process; windows
// follow `changed` for the sizes they set themselves (toolbar icons, tree rows, sidebar width). Notes have their own
// zoom (NoteEditor).
class InterfaceZoom final : public QObject {
    Q_OBJECT

public:
    static constexpr double kMin = 0.8;
    static constexpr double kMax = 2.0;
    static constexpr double kStep = 0.1;

    explicit InterfaceZoom(oclero::qlementine::Theme base, QObject* parent = nullptr);

    [[nodiscard]] double factor() const { return m_factor; }
    // Clamps to [kMin, kMax], rounds to a step, applies the theme and emits `changed` when it differs.
    void setFactor(double factor);
    void zoomIn() { setFactor(m_factor + kStep); }
    void zoomOut() { setFactor(m_factor - kStep); }
    void reset() { setFactor(1.0); }

    // The base theme with every size multiplied by factor (fonts, control heights, spacing, icons, radii).
    [[nodiscard]] static oclero::qlementine::Theme scaled(const oclero::qlementine::Theme& base, double factor);
    [[nodiscard]] static double clamp(double factor);

signals:
    void changed(double factor);

private:
    oclero::qlementine::Theme m_base;
    double m_factor = 1.0;
};
