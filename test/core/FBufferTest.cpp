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

    void tryReadReturnsExactlyTheRequestedRange() {
        FRingBuf<double, 8> buf;
        for (int i = 0; i < 12; ++i) buf.push(i);   // stores 4..11, the first four were overwritten
        QCOMPARE(buf.beginSeq(), uint64_t(4));
        QCOMPARE(buf.endSeq(), uint64_t(12));

        QVector<double> out;
        QVERIFY(buf.tryRead(6, 3, out));
        QVERIFY(out == (QVector<double>{6, 7, 8}));
        QVERIFY(buf.tryRead(4, 8, out));            // the whole content
        QCOMPARE(out.size(), qsizetype(8));
        QCOMPARE(out.first(), 4.0);
        QCOMPARE(out.last(), 11.0);

        out = QVector<double>{-1};
        QVERIFY(!buf.tryRead(3, 1, out));           // overwritten
        QVERIFY(!buf.tryRead(10, 3, out));          // goes past the newest sample
        QVERIFY(!buf.tryRead(13, 0, out));          // starts after the end
        QVERIFY(out == (QVector<double>{-1}));      // untouched on failure
        QVERIFY(buf.tryRead(12, 0, out));           // an empty range at the end is fine
        QVERIFY(out.isEmpty());
    }

    void clearForgetsTheSamplesButKeepsCounting() {
        FRingBuf<double, 8> buf;
        for (int i = 0; i < 5; ++i) buf.push(i);
        buf.clear();
        QCOMPARE(buf.size(), 0UL);
        QCOMPARE(buf.beginSeq(), uint64_t(5));
        QCOMPARE(buf.endSeq(), uint64_t(5));

        QVector<double> out;
        QVERIFY(!buf.tryRead(0, 1, out));
        buf.push(7.0);
        buf.push(8.0);
        QVERIFY(buf.tryRead(5, 2, out));
        QVERIFY(out == (QVector<double>{7, 8}));
    }

    void tryGetWindowSinceTriggerFailsWhenTheDataIsGone() {
        FRingBuf<double, 8> buf;
        for (int i = 0; i < 20; ++i) buf.push(i);
        QVector<double> out;
        QVERIFY(!buf.tryGetWindowSinceTrigger(5, 3, out));    // 16 samples needed, 8 stored
        QVERIFY(buf.tryGetWindowSinceTrigger(15, 3, out));    // starts at sample 14, still stored
        QVERIFY(out == (QVector<double>{14, 15, 16}));
    }
};

QTEST_MAIN(FBufferTest)
#include "FBufferTest.moc"