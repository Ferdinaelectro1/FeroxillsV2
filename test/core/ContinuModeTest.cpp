//
// Created by ferdinand on 12/20/26.
//

#include <QTest>
#include <vector>
#include "src/core/display/Continu.h"

namespace {
using Buffer = FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE>;

// Pushes `count` samples; the n-th sample ever pushed has the value n (the first one is 1).
void pushRamp(Buffer &buf, const size_t count) {
    std::vector<double> v(count);
    const uint64_t first = buf.endSeq();
    for (size_t i = 0; i < count; ++i) v[i] = static_cast<double>(first + i + 1);
    buf.pushBlock(v.data(), v.size());
}
}

class ContinuModeTest final : public QObject {
    Q_OBJECT
private slots:
    void showsTheMostRecentSamplesWithTheNewestOnTheRight() {
        Buffer buf;
        pushRamp(buf, 1000);
        std::vector<double> window(100, -1.0);
        const ContinuMode constMode;
        ContinuMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(window[99], 1000.0);   // newest
        QCOMPARE(window[0], 901.0);     // 100 samples back
        // A screen of 30 samples starts at 70: it ends on the newest sample.
        QCOMPARE(constMode.viewStart(30, 100), size_t(70));
        QCOMPARE(window[constMode.viewStart(30, 100)], 971.0);
    }

    void scrollsAtTheSpeedOfTheSource() {
        Buffer buf;
        pushRamp(buf, 1000);
        std::vector<double> window(100, -1.0);
        ContinuMode mode;
        (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        pushRamp(buf, 10);   // 10 new samples arrive
        (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(window[99], 1010.0);   // the picture moved by exactly 10 samples
        QCOMPARE(window[0], 911.0);
    }

    void fillsFromTheRightWhenThereIsNotEnoughData() {
        Buffer buf;
        pushRamp(buf, 30);
        std::vector<double> window(100, -1.0);
        ContinuMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(window[99], 30.0);   // newest on the right
        QCOMPARE(window[70], 1.0);    // oldest of the 30 samples
        QCOMPARE(window[69], 0.0);    // blank, not the -1 we pre-filled
        QCOMPARE(window[0], 0.0);
    }

    void viewStartNeverUnderflows() {
        const ContinuMode mode;
        QCOMPARE(mode.viewStart(441, 7000), size_t(6559));
        QCOMPARE(mode.viewStart(7000, 7000), size_t(0));
        QCOMPARE(mode.viewStart(9000, 7000), size_t(0));   // screen wider than the window
    }

    void readingNeverChangesWhatOtherReadersSee() {
        Buffer buf;
        pushRamp(buf, 1000);
        std::vector<double> window(100, 0.0);
        ContinuMode mode;

        for (int i = 0; i < 10; ++i) (void) mode.processDisplaySamples(&buf, window.data(), window.size());

        QCOMPARE(buf.size(), 1000UL);
        QVERIFY(buf.getRecentWindows(3) == (QVector<double>{998, 999, 1000}));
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