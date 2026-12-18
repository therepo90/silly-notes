#include "ui/AppIcon.h"

#include <QDataStream>
#include <QTest>

class AppIconTest final : public QObject {
    Q_OBJECT

private slots:
    void writesAWindowsIconWithEverySize() {
        const QList<int> sizes{16, 32, 256};

        const QByteArray ico = AppIcon::icoData(sizes);

        QDataStream in(ico);
        in.setByteOrder(QDataStream::LittleEndian);
        quint16 reserved = 0;
        quint16 type = 0;
        quint16 count = 0;
        in >> reserved >> type >> count;
        QCOMPARE(reserved, quint16(0));
        QCOMPARE(type, quint16(1)); // 1 = icon
        QCOMPARE(count, quint16(3));
        for (const int size : sizes) {
            quint8 width = 0;
            quint8 height = 0;
            quint8 colors = 0;
            quint8 zero = 0;
            quint16 planes = 0;
            quint16 bits = 0;
            quint32 bytes = 0;
            quint32 offset = 0;
            in >> width >> height >> colors >> zero >> planes >> bits >> bytes >> offset;
            QCOMPARE(int(width), size == 256 ? 0 : size);
            QCOMPARE(bits, quint16(32));
            QVERIFY(offset + bytes <= quint32(ico.size()));
            QVERIFY(ico.mid(offset, 8).startsWith("\x89PNG"));
            const QImage image = QImage::fromData(ico.mid(offset, bytes), "PNG");
            QCOMPARE(image.size(), QSize(size, size));
        }
    }
};

QTEST_MAIN(AppIconTest)
#include "AppIcon.test.moc"