//
// Created by ferdinand on 12/10/26.
//

// test/core/SampleBlockTest.cpp
#include <QTest>
#include "../../src/core/SampleBlock.h"

class SampleBlockTest final : public QObject {
    Q_OBJECT
private slots:
    static void defaultBlockIsInvalid() {
        const SampleBlock b;
        QVERIFY(!b.isValid());          // sampleRate is 0 and no samples
        QCOMPARE(b.size(), size_t(0));
        QCOMPARE(b.endIndex(), uint64_t(0));
    }

    static void endIndexIsOnePastTheLastSample() {
        SampleBlock b;
        b.sampleRate = 44100.0;
        b.startIndex = 100;
        b.samples    = {0.0, 1.0, 2.0};
        QVERIFY(b.isValid());
        QCOMPARE(b.endIndex(), uint64_t(103));   // indices 100, 101, 102
    }

    static void consecutiveBlocksAreContiguous() {
        SampleBlock a; a.sampleRate = 960.0; a.startIndex = 0;  a.samples.resize(64);
        SampleBlock b; b.sampleRate = 960.0; b.startIndex = a.endIndex(); b.samples.resize(64);
        QCOMPARE(b.startIndex, uint64_t(64));    // no gap, no overlap
    }
};

QTEST_MAIN(SampleBlockTest)
#include "SampleBlockTest.moc"