//
// Created by ferdinand on 12/20/26.
//

#include <QTest>
#include <vector>
#include "src/core/display/Continu.h"

namespace {
using Buffer = FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE>;

// Pushes `count` samples whose value is their own sequence number.
void pushRamp(Buffer &buf, const size_t count) {
    std::vector<double> v(count);
    const uint64_t first = buf.endSeq();
    for (size_t i = 0; i < count; ++i) v[i] = static_cast<double>(first + i);
    buf.pushBlock(v.data(), v.size());
}
}

class ContinuModeTest final : public QObject {
    Q_OBJECT
private slots:
    void scrollsByFiveSamplesPerCall() {
        Buffer buf;
        pushRamp(buf, 1000);
        std::vector<double> window(100, -1.0);
        ContinuMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        QCOMPARE(window[0], 5.0);
        QCOMPARE(window[99], 104.0);

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        QCOMPARE(window[0], 10.0);
    }

    void padsWithZerosWhenThereIsNotEnoughData() {
        Buffer buf;
        pushRamp(buf, 30);
        std::vector<double> window(100, -1.0);
        ContinuMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(window[0], 5.0);
        QCOMPARE(window[24], 29.0);    // 25 samples available: 5..29
        QCOMPARE(window[25], 0.0);     // blank, not the -1 we pre-filled
        QCOMPARE(window[99], 0.0);
    }

    void restartsFromTheOldestStoredSampleWhenItFellBehind() {
        Buffer buf;
        pushRamp(buf, 30000);          // capacity is 20000: samples 10000.. are stored
        std::vector<double> window(100, -1.0);
        ContinuMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        QCOMPARE(window[0], 10005.0);  // oldest stored (10000) plus one scroll step

        pushRamp(buf, 20000);          // the samples under the cursor are overwritten
        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        QCOMPARE(window[0], 30005.0);  // oldest stored is now 30000
    }

    void readingNeverChangesWhatOtherReadersSee() {
        Buffer buf;
        pushRamp(buf, 1000);
        std::vector<double> window(100, 0.0);
        ContinuMode mode;

        for (int i = 0; i < 10; ++i) (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(buf.size(), 1000UL);   // before, each call shrank it
        QVERIFY(buf.getRecentWindows(3) == (QVector<double>{997, 998, 999}));
    }

    void screenGoesBlankWhenTheBufferIsCleared() {
        Buffer buf;
        pushRamp(buf, 500);
        std::vector<double> window(100, -1.0);
        ContinuMode mode;
        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        QVERIFY(window[0] != 0.0);

        buf.clear();
        (void) mode.processDisplaySamples(&buf, window.data(), window.size());
        for (const double v : window) QCOMPARE(v, 0.0);
    }
};

QTEST_MAIN(ContinuModeTest)
#include "ContinuModeTest.moc"