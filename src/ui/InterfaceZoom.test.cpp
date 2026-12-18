#include "ui/InterfaceZoom.h"

#include <QSignalSpy>
#include <QTest>

class InterfaceZoomTest final : public QObject {
    Q_OBJECT

private slots:
    void scalesFontsControlsAndIcons() {
        const oclero::qlementine::Theme base = oclero::qlementine::Theme::makeLight();

        const oclero::qlementine::Theme big = InterfaceZoom::scaled(base, 1.5);

        QCOMPARE(big.fontSize, qRound(base.fontSize * 1.5));
        QCOMPARE(big.controlHeightLarge, qRound(base.controlHeightLarge * 1.5));
        QCOMPARE(big.iconSize, QSize(qRound(base.iconSize.width() * 1.5), qRound(base.iconSize.height() * 1.5)));
        QCOMPARE(big.fontRegular.pixelSize(), qRound(base.fontRegular.pixelSize() * 1.5));
        QCOMPARE(big.borderRadius, base.borderRadius * 1.5);
    }

    void stepsAndClamps() {
        InterfaceZoom zoom(oclero::qlementine::Theme::makeLight());
        QSignalSpy changed(&zoom, &InterfaceZoom::changed);

        zoom.zoomIn();
        zoom.zoomIn();
        QCOMPARE(zoom.factor(), 1.2);
        zoom.setFactor(10);
        QCOMPARE(zoom.factor(), InterfaceZoom::kMax);
        zoom.setFactor(0.1);
        QCOMPARE(zoom.factor(), InterfaceZoom::kMin);
        zoom.reset();

        QCOMPARE(zoom.factor(), 1.0);
        QCOMPARE(changed.count(), 5);
    }

    void sameFactorChangesNothing() {
        InterfaceZoom zoom(oclero::qlementine::Theme::makeLight());
        QSignalSpy changed(&zoom, &InterfaceZoom::changed);

        zoom.setFactor(1.04); // rounds to 1.0, the current size

        QCOMPARE(changed.count(), 0);
    }
};

QTEST_MAIN(InterfaceZoomTest)
#include "InterfaceZoom.test.moc"