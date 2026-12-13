//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <algorithm>
#include <cmath>
#include <vector>
#include "src/core/display/Trigger.h"

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr size_t kWindow = 500;
using Buffer = FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE>;

void pushSine(Buffer &buf, const int count) {
    std::vector<double> v(count);
    for (int i = 0; i < count; ++i) v[i] = std::sin(2.0 * kPi * i / 100.0 + 0.1);
    buf.pushBlock(v.data(), v.size());
}
void pushConstant(Buffer &buf, const int count, const double value) {
    const std::vector<double> v(count, value);
    buf.pushBlock(v.data(), v.size());
}
}

class TriggerModeTest final : public QObject {
    Q_OBJECT
private slots:
    void withoutALevelTheScreenStaysBlank() {
        Buffer buf;
        std::vector<double> window(kWindow, -1.0);
        TriggerMode mode;   // default config: no level
        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);
        for (const double v : window) QCOMPARE(v, 0.0);
    }

    void triggerSampleSitsInTheMiddleWithRealHistoryBeforeIt() {
        Buffer buf;
        pushSine(buf, 3000);
        std::vector<double> window(kWindow, -1.0);
        TriggerMode mode(TriggerConfig{TriggerType::CONTINUOUS_TRIGGER, 0.0});

        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);

        const size_t trig = kWindow / 2;
        QVERIFY(std::abs(window[trig]) < 0.07);     // the trigger sample
        QVERIFY(window[trig + 1] > window[trig]);   // rising edge right after it
        QVERIFY(window[trig - 1] < window[trig]);   // the real signal before it, not blank
        const bool leftIsNotBlank = std::any_of(window.begin(), window.begin() + 50,
                                                [](const double v) { return std::abs(v) > 0.5; });
        QVERIFY(leftIsNotBlank);
    }

    void screenIsCenteredOnTheTriggerAtAnyZoom_data() {
        QTest::addColumn<int>("screenSamples");
        for (const int n : {10, 101, 250, 499, 500})
            QTest::newRow(qPrintable(QString::number(n))) << n;
    }

    void screenIsCenteredOnTheTriggerAtAnyZoom() {
        // Regression: the screen shows window[start .. start+N). Its middle must be the
        // trigger sample, whatever N is. This checks that filling the window and placing
        // the screen agree with each other.
        QFETCH(int, screenSamples);
        Buffer buf;
        pushSine(buf, 3000);
        std::vector<double> window(kWindow, -1.0);
        TriggerMode mode(TriggerConfig{TriggerType::CONTINUOUS_TRIGGER, 0.0});
        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);

        const size_t n = static_cast<size_t>(screenSamples);
        const size_t start = mode.viewStart(n, kWindow);
        QVERIFY(start + n <= kWindow);                          // the screen fits in the window
        QVERIFY(std::abs(window[start + n / 2]) < 0.07);        // middle of the screen = trigger
        QVERIFY(window[start + n / 2 + 1] > window[start + n / 2]);
    }

    void viewStartNeverUnderflows() {
        const TriggerMode mode;
        QCOMPARE(mode.viewStart(900, kWindow), size_t(0));   // screen wider than the window
    }

    void singleShotFreezesThenRearmsOnConfigChange() {
        Buffer buf;
        pushSine(buf, 3000);
        std::vector<double> window(kWindow, 0.0);
        const TriggerConfig config{TriggerType::SINGLE_SHOOT_TRIGGER, 0.0};
        TriggerMode mode(config);

        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);
        const std::vector<double> captured = window;
        QVERIFY(std::any_of(captured.begin(), captured.end(), [](double v) { return v != 0.0; }));

        // New data without any rising edge, and a dirty caller buffer:
        // the frozen frame must still come back, from the mode's own memory.
        pushConstant(buf, 3000, 5.0);
        std::fill(window.begin(), window.end(), -1.0);
        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);
        QVERIFY(window == captured);

        // Reconfiguring re-arms the trigger: it now looks at the new data (no edge -> blank).
        mode.setConfig(config);
        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);
        for (const double v : window) QCOMPARE(v, 0.0);
    }
};

QTEST_MAIN(TriggerModeTest)
#include "TriggerModeTest.moc"