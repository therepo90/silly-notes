#pragma once

#include "core/ResourceModels.h"

#include <QStringList>
#include <QWidget>

// The resource monitor (global rules): a small semi-transparent panel in the top-right corner of a window, above
// everything, that never takes focus or the mouse. It only shows numbers; ResourceMonitor samples them.
class ResourceOverlay final : public QWidget {
    Q_OBJECT

public:
    // Placed at the right edge of `window`, just below `above` (the toolbar).
    ResourceOverlay(QWidget* window, QWidget* above);

    void showSample(const ResourceSample& sample, const QStringList& appLines);
    static QStringList linesFor(const ResourceSample& sample, const QStringList& appLines);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void place();

    QStringList m_lines;
    QWidget* m_above = nullptr;
};
