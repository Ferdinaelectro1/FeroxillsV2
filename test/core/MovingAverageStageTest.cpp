//
// Created by ferdinand on 12/14/26.
//

#include <QTest>
#include <algorithm>
#include <cmath>
#include <vector>
#include "src/core/processing/MovingAverageStage.h"

namespace {
SampleBlockPtr makeBlock(const uint64_t start, std::vector<double> samples,
                         const double rate = 1000.0, const uint32_t channel = 0) {
    auto b = std::make_shared<SampleBlock>();
    b->channel = channel;
    b->sampleRate = rate;
    b->startIndex = start;
    b->samples = std::move(samples);
    return b;
}

// Reference straight from the definition, no state: y[n] is valid for n >= w-1.
std::vector<double> naiveAverage(const std::vector<double> &x, const size_t w) {
    std::vector<double> y(x.size(), 0.0);
    for (size_t n = w - 1; n < x.size(); ++n) {
        double sum = 0.0;
        for (size_t k = n + 1 - w; k <= n; ++k) sum += x[k];
        y[n] = sum / static_cast<double>(w);
    }
    return y;
}
}

class MovingAverageStageTest final : public QObject {
    Q_OBJECT
private slots:
    void waitsUntilItHasAFullWindow() {
        MovingAverageStage stage(4);
        QVERIFY(stage.process(makeBlock(0, {1, 2, 3})) == nullptr);   // only 3 samples: no window yet

        const auto out = stage.process(makeBlock(3, {4, 5, 6}));
        QVERIFY(out != nullptr);
        QCOMPARE(out->startIndex, uint64_t(3));   // y[3] sits at the time of x[3]
        QVERIFY(out->samples == (std::vector<double>{2.5, 3.5, 4.5}));
    }

    void resultDoesNotDependOnHowTheStreamIsCut_data() {
        QTest::addColumn<int>("chunk");
        for (const int c : {1, 2, 3, 7, 50, 1000})
            QTest::newRow(qPrintable(QString::number(c))) << c;
    }

    void resultDoesNotDependOnHowTheStreamIsCut() {
        QFETCH(int, chunk);
        constexpr size_t W = 5;
        std::vector<double> signal(1000);
        for (size_t i = 0; i < signal.size(); ++i)
            signal[i] = std::sin(0.37 * static_cast<double>(i)) + 0.001 * static_cast<double>(i % 13);

        MovingAverageStage stage(W);
        std::vector<double> got(signal.size(), 0.0);
        std::vector<bool> seen(signal.size(), false);
        uint64_t nextOutputStart = W - 1;   // outputs must follow each other without gap or overlap

        for (size_t pos = 0; pos < signal.size(); pos += static_cast<size_t>(chunk)) {
            const size_t n = std::min<size_t>(static_cast<size_t>(chunk), signal.size() - pos);
            const auto out = stage.process(makeBlock(
                pos, std::vector<double>(signal.begin() + static_cast<std::ptrdiff_t>(pos),
                                         signal.begin() + static_cast<std::ptrdiff_t>(pos + n))));
            if (!out) continue;
            QCOMPARE(out->startIndex, nextOutputStart);
            for (size_t k = 0; k < out->size(); ++k) {
                got[out->startIndex + k] = out->samples[k];
                seen[out->startIndex + k] = true;
            }
            nextOutputStart = out->endIndex();
        }

        const auto expected = naiveAverage(signal, W);
        for (size_t n = W - 1; n < signal.size(); ++n) {
            QVERIFY(seen[n]);
            // Exact equality is legitimate: both sides add the same numbers in the same order.
            QVERIFY(got[n] == expected[n]);
        }
        QCOMPARE(nextOutputStart, uint64_t(signal.size()));
    }

    void aGapInTheStreamMakesItForgetItsHistory() {
        MovingAverageStage stage(3);
        const auto a = stage.process(makeBlock(0, {3, 3, 3}));
        QVERIFY(a != nullptr);
        QCOMPARE(a->startIndex, uint64_t(2));
        QVERIFY(a->samples == (std::vector<double>{3.0}));

        const auto b = stage.process(makeBlock(10, {9, 9, 9}));   // 7 samples were lost
        QVERIFY(b != nullptr);
        QCOMPARE(b->startIndex, uint64_t(12));
        QVERIFY(b->samples == (std::vector<double>{9.0}));        // not contaminated by the old 3s
    }

    void resetDropsTheHistory() {
        MovingAverageStage stage(3);
        QVERIFY(stage.process(makeBlock(0, {1, 2})) == nullptr);
        stage.reset();
        QVERIFY(stage.process(makeBlock(2, {3, 4})) == nullptr);   // 1 and 2 were forgotten

        const auto out = stage.process(makeBlock(4, {5}));
        QVERIFY(out != nullptr);
        QCOMPARE(out->startIndex, uint64_t(4));
        QVERIFY(out->samples == (std::vector<double>{4.0}));       // mean(3, 4, 5)
    }

    void keepsMetadataAndNeverTouchesItsInput() {
        MovingAverageStage stage(2);
        const auto in = makeBlock(100, {1, 2, 3, 4}, 44100.0, 1);

        const auto out = stage.process(in);

        QVERIFY(out != in);
        QCOMPARE(out->channel, uint32_t(1));
        QCOMPARE(out->sampleRate, 44100.0);
        QVERIFY(in->samples == (std::vector<double>{1, 2, 3, 4}));
    }

    void aWindowOfOneChangesNothing() {
        MovingAverageStage stage(1);
        const auto out = stage.process(makeBlock(7, {4, 5, 6}));
        QCOMPARE(out->startIndex, uint64_t(7));
        QVERIFY(out->samples == (std::vector<double>{4, 5, 6}));
    }
};

QTEST_MAIN(MovingAverageStageTest)
#include "MovingAverageStageTest.moc"