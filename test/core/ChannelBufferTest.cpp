//
// Created by ferdinand on 12/24/26.
//

#include <QTest>
#include "src/core/ChannelBuffer.h"

namespace {
using Outcome = ChannelBuffer::Outcome;

// A block whose sample values are their absolute source index.
SampleBlock rampBlock(const uint64_t start, const size_t count, const double rate = 1000.0, const uint32_t channel = 0) {
    SampleBlock b;
    b.channel = channel;
    b.sampleRate = rate;
    b.startIndex = start;
    b.samples.resize(count);
    for (size_t i = 0; i < count; ++i) b.samples[i] = static_cast<double>(start + i);
    return b;
}
}

class ChannelBufferTest final : public QObject {
    Q_OBJECT
private slots:
    void contiguousBlocksAccumulate() {
        ChannelBuffer cb;
        QVERIFY(cb.append(rampBlock(0, 100)).outcome == Outcome::Appended);
        QVERIFY(cb.append(rampBlock(100, 50)).outcome == Outcome::Appended);
        QCOMPARE(cb.ring().size(), 150UL);
        QCOMPARE(cb.ring().sampleRate(), 1000.0);

        QVector<double> out;
        QVERIFY(cb.ring().tryRead(95, 10, out));   // reads across the boundary between the two blocks
        QCOMPARE(out.first(), 95.0);
        QCOMPARE(out.last(), 104.0);
    }

    void aGapRestartsTheContentInsteadOfGluingPiecesTogether() {
        ChannelBuffer cb;
        (void) cb.append(rampBlock(0, 100));

        const auto r = cb.append(rampBlock(150, 50));   // 50 samples (100..149) were lost
        QVERIFY(r.outcome == Outcome::RestartedAfterGap);
        QCOMPARE(r.lostSamples, uint64_t(50));

        QCOMPARE(cb.ring().size(), 50UL);
        QCOMPARE(cb.ring().beginSeq(), uint64_t(100));   // sequence numbers keep counting
        QCOMPARE(cb.ring().endSeq(), uint64_t(150));
        QVector<double> expected;
        for (int v = 150; v < 200; ++v) expected.append(v);
        QVERIFY(cb.ring().getRecentWindows(50) == expected);

        QVector<double> out;
        QVERIFY(!cb.ring().tryRead(90, 20, out));       // the old piece is gone, no splice
    }

    void aStreamThatGoesBackRestartsTheContent() {
        ChannelBuffer cb;
        (void) cb.append(rampBlock(0, 100));
        const auto r = cb.append(rampBlock(0, 40));      // e.g. a source that restarted at index 0
        QVERIFY(r.outcome == Outcome::RestartedAfterRewind);
        QCOMPARE(cb.ring().size(), 40UL);
    }

    void aNewSampleRateRestartsTheContent() {
        ChannelBuffer cb;
        (void) cb.append(rampBlock(0, 100, 1000.0));
        const auto r = cb.append(rampBlock(100, 50, 500.0));   // contiguous index, other rate
        QVERIFY(r.outcome == Outcome::RestartedNewFormat);
        QCOMPARE(cb.ring().size(), 50UL);
        QCOMPARE(cb.ring().sampleRate(), 500.0);
    }

    void otherChannelsAndInvalidBlocksAreRejected() {
        ChannelBuffer cb(0);
        QVERIFY(cb.append(rampBlock(0, 10, 1000.0, 1)).outcome == Outcome::Rejected);   // channel 1
        QVERIFY(cb.append(rampBlock(0, 0)).outcome == Outcome::Rejected);               // empty
        QVERIFY(cb.append(rampBlock(0, 10, 0.0)).outcome == Outcome::Rejected);         // no sample rate
        QCOMPARE(cb.ring().size(), 0UL);
    }

    void clearForgetsContentRateAndExpectations() {
        ChannelBuffer cb;
        (void) cb.append(rampBlock(0, 100));
        cb.clear();
        QCOMPARE(cb.ring().size(), 0UL);
        QCOMPARE(cb.ring().sampleRate(), 0.0);

        // A new source may start anywhere: it is the first block, not a gap.
        QVERIFY(cb.append(rampBlock(500, 10)).outcome == Outcome::Appended);
        QCOMPARE(cb.ring().size(), 10UL);
    }
};

QTEST_MAIN(ChannelBufferTest)
#include "ChannelBufferTest.moc"