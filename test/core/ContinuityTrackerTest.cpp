//
// Created by ferdinand on 12/24/26.
//

#include <QTest>
#include "src/core/ContinuityTracker.h"

namespace {
using Status = ContinuityTracker::Status;

SampleBlock block(const uint64_t start, const size_t count, const double rate = 1000.0, const uint32_t channel = 0) {
    SampleBlock b;
    b.channel = channel;
    b.sampleRate = rate;
    b.startIndex = start;
    b.samples.assign(count, 0.0);
    return b;
}
}

class ContinuityTrackerTest final : public QObject {
    Q_OBJECT
private slots:
    void firstThenContiguous() {
        ContinuityTracker t;
        QVERIFY(t.observe(block(0, 10)).status == Status::First);
        QVERIFY(t.observe(block(10, 5)).status == Status::Contiguous);
        QVERIFY(t.observe(block(15, 1)).status == Status::Contiguous);
    }

    void aGapReportsHowManySamplesWereLost() {
        ContinuityTracker t;
        (void) t.observe(block(0, 10));
        const auto r = t.observe(block(25, 5));
        QVERIFY(r.status == Status::Gap);
        QCOMPARE(r.lost, uint64_t(15));
        QVERIFY(t.observe(block(30, 5)).status == Status::Contiguous);   // it resynchronises
    }

    void goingBackwardsIsReported() {
        ContinuityTracker t;
        (void) t.observe(block(0, 10));
        QVERIFY(t.observe(block(5, 3)).status == Status::Backwards);
        QVERIFY(t.observe(block(8, 2)).status == Status::Contiguous);    // follows the last block
    }

    void aRepeatedBlockCountsAsBackwards() {
        ContinuityTracker t;
        (void) t.observe(block(0, 10));
        QVERIFY(t.observe(block(0, 10)).status == Status::Backwards);
    }

    void anotherRateOrChannelIsAFormatChange() {
        ContinuityTracker t;
        (void) t.observe(block(0, 10, 1000.0, 0));
        QVERIFY(t.observe(block(10, 10, 500.0, 0)).status == Status::FormatChanged);
        QVERIFY(t.observe(block(20, 10, 500.0, 1)).status == Status::FormatChanged);
        QVERIFY(t.observe(block(30, 10, 500.0, 1)).status == Status::Contiguous);
    }

    void resetForgetsEverything() {
        ContinuityTracker t;
        (void) t.observe(block(0, 10));
        t.reset();
        QVERIFY(t.observe(block(500, 10)).status == Status::First);
    }
};

QTEST_MAIN(ContinuityTrackerTest)
#include "ContinuityTrackerTest.moc"