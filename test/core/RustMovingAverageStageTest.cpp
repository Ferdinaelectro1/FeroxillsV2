//
// Created by ferdinand on 12/15/26.
//

#include <QTest>
#include <random>
#include <vector>
#include "src/core/processing/MovingAverageStage.h"
#include "src/core/processing/RustStage.h"

namespace {
SampleBlockPtr makeBlock(const uint64_t start, std::vector<double> samples,
                         const double rate = 44100.0, const uint32_t channel = 0) {
    auto b = std::make_shared<SampleBlock>();
    b->channel = channel;
    b->sampleRate = rate;
    b->startIndex = start;
    b->samples = std::move(samples);
    return b;
}

bool sameBlock(const SampleBlockPtr &a, const SampleBlockPtr &b) {
    if (!a || !b) return a == b;   // both null: "nothing to pass on" on both sides
    return a->channel == b->channel && a->sampleRate == b->sampleRate &&
           a->startIndex == b->startIndex && a->samples == b->samples;   // exact equality
}
}

class RustMovingAverageStageTest final : public QObject {
    Q_OBJECT
private slots:
    void headerAndLibraryAreInSync() {
        QCOMPARE(fx_abi_version(), uint32_t(FX_ABI_VERSION));
    }

    void givesExactlyTheSameResultsAsTheCppStage_data() {
        QTest::addColumn<int>("window");
        QTest::addColumn<int>("chunk");
        for (const int w : {1, 2, 5, 16, 64})
            for (const int c : {1, 3, 7, 64, 5000})
                QTest::newRow(qPrintable(QString("W=%1 chunk=%2").arg(w).arg(c))) << w << c;
    }

    void givesExactlyTheSameResultsAsTheCppStage() {
        QFETCH(int, window);
        QFETCH(int, chunk);
        std::mt19937 rng(42);
        std::normal_distribution<double> noise(0.0, 1.0);
        std::vector<double> x(5000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = std::sin(0.05 * static_cast<double>(i)) + 0.3 * noise(rng);

        MovingAverageStage cpp(static_cast<size_t>(window));
        const auto rust = makeRustMovingAverage(static_cast<size_t>(window));
        QVERIFY(rust != nullptr);

        for (size_t pos = 0; pos < x.size(); pos += static_cast<size_t>(chunk)) {
            const size_t n = std::min<size_t>(static_cast<size_t>(chunk), x.size() - pos);
            const auto blk = makeBlock(pos, std::vector<double>(x.begin() + static_cast<std::ptrdiff_t>(pos),
                                                                x.begin() + static_cast<std::ptrdiff_t>(pos + n)));
            QVERIFY(sameBlock(cpp.process(blk), rust->process(blk)));
        }
    }

    void behavesTheSameOnGapsResetsAndFormatChanges() {
        MovingAverageStage cpp(3);
        const auto rust = makeRustMovingAverage(3);
        const std::vector<SampleBlockPtr> blocks = {
            makeBlock(0, {3, 3, 3}), makeBlock(10, {9, 9, 9}), makeBlock(13, {1, 2, 3, 4})};   // gap after the first
        for (const auto &b : blocks) QVERIFY(sameBlock(cpp.process(b), rust->process(b)));

        cpp.reset();
        rust->reset();
        for (const auto &b : {makeBlock(17, {1, 2}), makeBlock(19, {5, 6, 7})})
            QVERIFY(sameBlock(cpp.process(b), rust->process(b)));

        // another sample rate, then another channel, also restart the history
        for (const auto &b : {makeBlock(22, {1, 2, 3}, 1000.0), makeBlock(25, {4, 5, 6}, 1000.0, 1)})
            QVERIFY(sameBlock(cpp.process(b), rust->process(b)));
    }

    void followsTheWorkedExample() {
        const auto rust = makeRustMovingAverage(3);
        QVERIFY(rust->process(makeBlock(0, {2, 4})) == nullptr);
        const auto out = rust->process(makeBlock(2, {6, 8}));
        QVERIFY(out != nullptr);
        QCOMPARE(out->startIndex, uint64_t(2));
        QVERIFY(out->samples == (std::vector<double>{4, 6}));
    }

    void aCapacityErrorLeavesTheStageUntouched() {
        FxStage *s = fx_moving_average_new(1);
        const FxBlockMeta in{0, 1000.0, 0};
        FxBlockMeta outMeta{};
        size_t outLen = 99;
        const double data[2] = {1.0, 2.0};
        double out[2] = {0.0, 0.0};

        QCOMPARE(fx_stage_process(s, &in, data, 2, out, 0, &outMeta, &outLen), int32_t(FX_ERR_CAPACITY));
        QCOMPARE(outLen, size_t(0));
        QCOMPARE(fx_stage_process(s, &in, data, 2, out, 2, &outMeta, &outLen), int32_t(FX_OK));   // retry works
        QCOMPARE(outLen, size_t(2));
        QCOMPARE(out[0], 1.0);
        QCOMPARE(out[1], 2.0);
        fx_stage_free(s);
    }

    void nullPointersAreReportedNotCrashed() {
        FxStage *s = fx_moving_average_new(1);
        const FxBlockMeta in{0, 1000.0, 0};
        FxBlockMeta outMeta{};
        size_t outLen = 0;
        const double data[2] = {1.0, 2.0};
        double out[2] = {0.0, 0.0};

        QCOMPARE(fx_stage_process(nullptr, &in, data, 2, out, 2, &outMeta, &outLen), int32_t(FX_ERR_NULL));
        QCOMPARE(fx_stage_process(s, nullptr, data, 2, out, 2, &outMeta, &outLen), int32_t(FX_ERR_NULL));
        QCOMPARE(fx_stage_process(s, &in, nullptr, 2, out, 2, &outMeta, &outLen), int32_t(FX_ERR_NULL));
        QCOMPARE(fx_stage_process(s, &in, data, 2, nullptr, 2, &outMeta, &outLen), int32_t(FX_ERR_NULL));
        QCOMPARE(fx_stage_process(s, &in, data, 2, out, 2, &outMeta, nullptr), int32_t(FX_ERR_NULL));
        QCOMPARE(fx_stage_process(s, &in, nullptr, 0, nullptr, 0, &outMeta, &outLen), int32_t(FX_OK));   // empty is fine
        fx_stage_free(s);
        fx_stage_free(nullptr);   // accepted
        fx_stage_reset(nullptr);  // accepted
    }
};

QTEST_MAIN(RustMovingAverageStageTest)
#include "RustMovingAverageStageTest.moc"