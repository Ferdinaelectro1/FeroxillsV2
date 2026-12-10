//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <vector>
#include "../../src/core/FBuffer.h"

class FBufferTest final : public QObject {
    Q_OBJECT
private slots:
    void pushBlockMatchesPushLoop_data() {
        QTest::addColumn<int>("blockSize");
        QTest::newRow("small")                << 3;
        QTest::newRow("exactly capacity")     << 8;
        QTest::newRow("wraps around")         << 5;   // 4 rounds of 5 cross the end of an 8-slot buffer
        QTest::newRow("bigger than capacity") << 20;
    }

    void pushBlockMatchesPushLoop() {
        QFETCH(int, blockSize);
        FRingBuf<double, 8> reference;
        FRingBuf<double, 8> underTest;

        double next = 0;
        for (int round = 0; round < 4; ++round) {
            std::vector<double> block(blockSize);
            for (double &v : block) v = next++;

            for (const double v : block) reference.push(v);          // one by one
            underTest.pushBlock(block.data(), block.size());         // whole block
        }

        QCOMPARE(underTest.totalPushed(), reference.totalPushed());
        QCOMPARE(underTest.size(), reference.size());
        QCOMPARE(underTest.getRecentWindows(8), reference.getRecentWindows(8));
    }

    void sampleRateIsUnknownUntilSet() {
        FRingBuf<double, 8> buf;
        QCOMPARE(buf.sampleRate(), 0.0);
        buf.setSampleRate(960.0);
        QCOMPARE(buf.sampleRate(), 960.0);
    }
};

QTEST_MAIN(FBufferTest)
#include "FBufferTest.moc"