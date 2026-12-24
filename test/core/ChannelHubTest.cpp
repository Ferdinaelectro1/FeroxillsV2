//
// Created by ferdinand on 12/24/26.
//

#include <QTest>
#include "src/core/ChannelHub.h"
#include "src/core/processing/MovingAverageStage.h"

namespace {
using Outcome = ChannelBuffer::Outcome;

// A block whose sample values are their absolute source index.
SampleBlockPtr ramp(const uint32_t channel, const uint64_t start, const size_t count, const double rate) {
    auto b = std::make_shared<SampleBlock>();
    b->channel = channel;
    b->sampleRate = rate;
    b->startIndex = start;
    b->samples.resize(count);
    for (size_t i = 0; i < count; ++i) b->samples[i] = static_cast<double>(start + i);
    return b;
}

SampleBlockPtr constant(const uint32_t channel, const uint64_t start, const size_t count, const double value) {
    auto b = std::make_shared<SampleBlock>();
    b->channel = channel;
    b->sampleRate = 1000.0;
    b->startIndex = start;
    b->samples.assign(count, value);
    return b;
}
}

class ChannelHubTest final : public QObject {
    Q_OBJECT
private slots:
    void pipelinesAreCreatedOnDemand() {
        ChannelHub hub;
        QVERIFY(!hub.has(0));
        (void) hub.push(ramp(0, 0, 10, 1000.0));
        QVERIFY(hub.has(0));
        QVERIFY(!hub.has(1));
        (void) hub.push(ramp(1, 0, 10, 1000.0));
        QVERIFY(hub.channels() == (std::vector<uint32_t>{0, 1}));
    }

    void invalidBlocksCreateNoPipeline() {
        ChannelHub hub;
        QVERIFY(hub.push(ramp(7, 0, 0, 1000.0)).rejected);   // empty
        QVERIFY(hub.push(nullptr).rejected);
        QVERIFY(!hub.has(7));
    }

    void channelsDoNotDisturbEachOther() {
        ChannelHub hub;
        (void) hub.push(ramp(0, 0, 100, 1000.0));
        (void) hub.push(ramp(1, 0, 50, 500.0));
        (void) hub.push(ramp(0, 100, 100, 1000.0));
        (void) hub.push(ramp(1, 50, 50, 500.0));

        QCOMPARE(hub.pipeline(0).buffer().ring().size(), 200UL);
        QCOMPARE(hub.pipeline(1).buffer().ring().size(), 100UL);
        QCOMPARE(hub.pipeline(0).buffer().ring().sampleRate(), 1000.0);
        QCOMPARE(hub.pipeline(1).buffer().ring().sampleRate(), 500.0);

        // A gap on channel 1 restarts channel 1 only.
        const auto r = hub.push(ramp(1, 200, 50, 500.0));
        QVERIFY(r.buffer.outcome == Outcome::RestartedAfterGap);
        QCOMPARE(hub.pipeline(1).buffer().ring().size(), 50UL);
        QCOMPARE(hub.pipeline(0).buffer().ring().size(), 200UL);
    }

    void eachChannelHasItsOwnStageMemory() {
        // Every channel gets a moving average of 2. Blocks of the two channels are interleaved:
        // with one shared chain the stage would see a channel change at every block and
        // restart each time. With one chain per channel, nothing is mixed.
        ChannelHub hub([](ProcessingChain &chain, uint32_t) {
            chain.append(std::make_unique<MovingAverageStage>(2));
        });

        (void) hub.push(constant(0, 0, 2, 10.0));
        (void) hub.push(constant(1, 0, 2, 0.0));
        (void) hub.push(constant(0, 2, 2, 10.0));
        (void) hub.push(constant(1, 2, 2, 0.0));

        QVERIFY(hub.pipeline(0).buffer().ring().getRecentWindows(3) == (QVector<double>{10, 10, 10}));
        QVERIFY(hub.pipeline(1).buffer().ring().getRecentWindows(3) == (QVector<double>{0, 0, 0}));
    }

    void stageSetupRunsOncePerChannelWithItsNumber() {
        std::vector<uint32_t> calls;
        ChannelHub hub([&calls](ProcessingChain &, const uint32_t channel) { calls.push_back(channel); });

        (void) hub.push(ramp(3, 0, 10, 1000.0));
        (void) hub.push(ramp(3, 10, 10, 1000.0));   // same channel again: no new setup
        (void) hub.push(ramp(1, 0, 10, 1000.0));

        QVERIFY(calls == (std::vector<uint32_t>{3, 1}));
    }

    void resetAllClearsEveryChannel() {
        ChannelHub hub;
        (void) hub.push(ramp(0, 0, 10, 1000.0));
        (void) hub.push(ramp(1, 0, 10, 500.0));
        hub.resetAll();

        QCOMPARE(hub.pipeline(0).buffer().ring().size(), 0UL);
        QCOMPARE(hub.pipeline(1).buffer().ring().size(), 0UL);
        QVERIFY(hub.has(0) && hub.has(1));   // the pipelines stay, only their content goes
    }
};

QTEST_MAIN(ChannelHubTest)
#include "ChannelHubTest.moc"