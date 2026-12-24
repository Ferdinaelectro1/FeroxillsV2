//
// Created by ferdinand on 12/24/26.
//

#include <QTest>
#include "src/core/ChannelPipeline.h"
#include "src/core/processing/MovingAverageStage.h"

namespace {
using Outcome = ChannelBuffer::Outcome;
using Status = ContinuityTracker::Status;

SampleBlockPtr blk(const uint32_t channel, const uint64_t start, std::vector<double> samples, const double rate = 1000.0) {
    auto b = std::make_shared<SampleBlock>();
    b->channel = channel;
    b->sampleRate = rate;
    b->startIndex = start;
    b->samples = std::move(samples);
    return b;
}
}

class ChannelPipelineTest final : public QObject {
    Q_OBJECT
private slots:
    void blocksFlowThroughTheStagesIntoTheBuffer() {
        ChannelPipeline p(0);
        p.chain().append(std::make_unique<MovingAverageStage>(3));

        auto r = p.push(blk(0, 0, {2, 4}));
        QVERIFY(!r.rejected);
        QVERIFY(r.processed == nullptr);              // the stage needs one more sample
        QCOMPARE(p.buffer().ring().size(), 0UL);

        r = p.push(blk(0, 2, {6, 8}));
        QVERIFY(r.processed != nullptr);
        QCOMPARE(r.processed->startIndex, uint64_t(2));
        QVERIFY(r.buffer.outcome == Outcome::Appended);
        QVERIFY(p.buffer().ring().getRecentWindows(2) == (QVector<double>{4, 6}));
    }

    void aGapInTheRawStreamResetsTheStagesAndRestartsTheBuffer() {
        ChannelPipeline p(0);
        p.chain().append(std::make_unique<MovingAverageStage>(3));

        (void) p.push(blk(0, 0, {3, 3, 3}));
        const auto r = p.push(blk(0, 10, {9, 9, 9}));   // 7 samples were lost

        QVERIFY(r.raw.status == Status::Gap);
        QCOMPARE(r.raw.lost, uint64_t(7));
        QVERIFY(r.processed != nullptr);
        QVERIFY(r.processed->samples == (std::vector<double>{9.0}));   // not contaminated by the old 3s
        QVERIFY(r.buffer.outcome == Outcome::RestartedAfterGap);
        QCOMPARE(p.buffer().ring().size(), 1UL);
    }

    void otherChannelsAndInvalidBlocksAreRejected() {
        ChannelPipeline p(2);
        QVERIFY(p.push(blk(1, 0, {1, 2, 3})).rejected);
        QVERIFY(p.push(blk(2, 0, {})).rejected);
        QVERIFY(p.push(nullptr).rejected);
        QCOMPARE(p.buffer().ring().size(), 0UL);
    }

    void resetForgetsEverything() {
        ChannelPipeline p(0);
        p.chain().append(std::make_unique<MovingAverageStage>(2));
        (void) p.push(blk(0, 0, {1, 2, 3}));
        p.reset();

        QCOMPARE(p.buffer().ring().size(), 0UL);
        QCOMPARE(p.buffer().ring().sampleRate(), 0.0);
        const auto r = p.push(blk(0, 500, {5, 5}));           // a new source may start anywhere
        QVERIFY(r.raw.status == Status::First);
        QVERIFY(r.processed != nullptr);
        QVERIFY(r.buffer.outcome == Outcome::Appended);
    }
};

QTEST_MAIN(ChannelPipelineTest)
#include "ChannelPipelineTest.moc"