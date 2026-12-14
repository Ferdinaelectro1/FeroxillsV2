//
// Created by ferdinand on 12/14/26.
//

#include <QTest>
#include <algorithm>
#include <cmath>
#include <vector>
#include "src/core/processing/DecimateStage.h"
#include "src/core/processing/MovingAverageStage.h"
#include "src/core/processing/ProcessingChain.h"

namespace {
constexpr double kPi = 3.14159265358979323846;

SampleBlockPtr makeBlock(const uint64_t start, std::vector<double> samples, const double rate = 44100.0) {
    auto b = std::make_shared<SampleBlock>();
    b->sampleRate = rate;
    b->startIndex = start;
    b->samples = std::move(samples);
    return b;
}

// A block whose sample values are their own absolute index: easy to check what was kept.
SampleBlockPtr indexBlock(const uint64_t start, const size_t count) {
    std::vector<double> v(count);
    for (size_t i = 0; i < count; ++i) v[i] = static_cast<double>(start + i);
    return makeBlock(start, std::move(v));
}

std::vector<double> sliceOf(const std::vector<double> &x, const size_t pos, const size_t n) {
    return {x.begin() + static_cast<std::ptrdiff_t>(pos), x.begin() + static_cast<std::ptrdiff_t>(pos + n)};
}

// Feeds `x` through the chain in blocks of `chunk` samples; returns the peak of the output
// once the first `skip` output samples (start-up transient) are ignored.
double peakAfterTransient(ProcessingChain &chain, const std::vector<double> &x, const size_t chunk,
                          const size_t skip, double *outRate = nullptr) {
    std::vector<double> out;
    for (size_t pos = 0; pos < x.size(); pos += chunk) {
        const size_t n = std::min(chunk, x.size() - pos);
        const auto y = chain.process(makeBlock(pos, sliceOf(x, pos, n)));
        if (!y) continue;
        if (outRate) *outRate = y->sampleRate;
        out.insert(out.end(), y->samples.begin(), y->samples.end());
    }
    double peak = 0.0;
    for (size_t i = skip; i < out.size(); ++i) peak = std::max(peak, std::abs(out[i]));
    return peak;
}
}

class DecimateStageTest final : public QObject {
    Q_OBJECT
private slots:
    void keepsEveryNthSampleAndDividesTheSampleRate() {
        DecimateStage stage(3);
        const auto out = stage.process(indexBlock(0, 12));
        QVERIFY(out != nullptr);
        QCOMPARE(out->startIndex, uint64_t(0));
        QCOMPARE(out->sampleRate, 44100.0 / 3.0);
        QVERIFY(out->samples == (std::vector<double>{0, 3, 6, 9}));
    }

    void phaseComesFromTheAbsoluteIndex() {
        DecimateStage stage(4);
        const auto out = stage.process(indexBlock(5, 6));   // indices 5..10: only 8 is a multiple of 4
        QVERIFY(out != nullptr);
        QCOMPARE(out->startIndex, uint64_t(2));             // 8 / 4
        QVERIFY(out->samples == (std::vector<double>{8}));
    }

    void aBlockWithoutAMultipleGivesNothing() {
        DecimateStage stage(4);
        QVERIFY(stage.process(indexBlock(5, 3)) == nullptr);   // indices 5, 6, 7
    }

    void timeIsConservedAcrossTheStage() {
        for (const size_t m : {2, 3, 5, 8}) {
            for (const uint64_t start : {0, 1, 7, 100}) {
                DecimateStage stage(m);
                const auto in = indexBlock(start, 64);
                const auto out = stage.process(in);
                QVERIFY(out != nullptr);
                for (size_t k = 0; k < out->size(); ++k) {
                    const uint64_t outIndex = out->startIndex + k;
                    const uint64_t inIndex = outIndex * m;
                    QCOMPARE(out->samples[k], static_cast<double>(inIndex));   // same sample as the input
                    QCOMPARE(static_cast<double>(outIndex) / out->sampleRate,  // same instant
                             static_cast<double>(inIndex) / in->sampleRate);
                }
            }
        }
    }

    void resultDoesNotDependOnHowTheStreamIsCut_data() {
        QTest::addColumn<int>("chunk");
        for (const int c : {1, 2, 3, 4, 5, 7, 1000})
            QTest::newRow(qPrintable(QString::number(c))) << c;
    }

    void resultDoesNotDependOnHowTheStreamIsCut() {
        QFETCH(int, chunk);
        constexpr size_t M = 4, N = 1000;
        std::vector<double> x(N);
        for (size_t i = 0; i < N; ++i) x[i] = 0.5 * static_cast<double>(i);

        DecimateStage stage(M);
        std::vector<double> got;
        uint64_t nextExpected = 0;   // output blocks must follow each other: no gap, no overlap
        for (size_t pos = 0; pos < N; pos += static_cast<size_t>(chunk)) {
            const size_t n = std::min<size_t>(static_cast<size_t>(chunk), N - pos);
            const auto out = stage.process(makeBlock(pos, sliceOf(x, pos, n)));
            if (!out) continue;
            QCOMPARE(out->startIndex, nextExpected);
            nextExpected = out->endIndex();
            got.insert(got.end(), out->samples.begin(), out->samples.end());
        }

        QCOMPARE(got.size(), N / M);   // 250 outputs, from input indices 0, 4, ..., 996
        for (size_t j = 0; j < got.size(); ++j) QVERIFY(got[j] == x[j * M]);
    }

    void aFactorOfOneIsATransparentPassThrough() {
        DecimateStage stage(1);
        const auto in = indexBlock(10, 8);
        QVERIFY(stage.process(in) == in);
    }

    void decimatingWithoutFilteringAliasesAndFilteringFirstTamesIt() {
        // 8 kHz sampled at 44.1 kHz, then decimated by 4: the new rate is 11.025 kHz,
        // so the new Nyquist limit is 5.5 kHz and 8 kHz cannot be represented any more.
        std::vector<double> x(40000);
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = std::sin(2.0 * kPi * 8000.0 * static_cast<double>(i) / 44100.0);

        ProcessingChain bare;
        bare.append(std::make_unique<DecimateStage>(4));
        const double bareRate = 0.0;
        double rate = bareRate;
        const double peakBare = peakAfterTransient(bare, x, 512, 100, &rate);
        QCOMPARE(rate, 11025.0);
        QVERIFY(peakBare > 0.95);    // alias: full strength, appearing as a 3.025 kHz tone

        ProcessingChain filtered;
        filtered.append(std::make_unique<MovingAverageStage>(4));
        filtered.append(std::make_unique<DecimateStage>(4));
        const double peakFiltered = peakAfterTransient(filtered, x, 512, 100, &rate);
        QCOMPARE(rate, 11025.0);
        QVERIFY(peakFiltered > 0.30);
        QVERIFY(peakFiltered < 0.40);   // reduced to about 35 %
    }
};

QTEST_MAIN(DecimateStageTest)
#include "DecimateStageTest.moc"