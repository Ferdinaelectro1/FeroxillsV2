//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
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

    void windowStartsOnTheRisingEdge() {
        Buffer buf;
        pushSine(buf, 3000);
        std::vector<double> window(kWindow, -1.0);
        TriggerMode mode(TriggerConfig{TriggerType::CONTINUOUS_TRIGGER, 0.0});

        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);

        QVERIFY(std::abs(window[0]) < 0.07);   // the trigger sample
        QVERIFY(window[1] > window[0]);        // rising edge
    }

    void firstSamplesAreNeverBlank() {
        // Regression: the screen shows window[0..N) where N can be tiny (high zoom).
        // The signal must be visible there, not only in the middle of the window.
        Buffer buf;
        pushSine(buf, 3000);
        std::vector<double> window(kWindow, 0.0);
        TriggerMode mode(TriggerConfig{TriggerType::CONTINUOUS_TRIGGER, 0.0});

        (void) mode.processDisplaySamples(&buf, window.data(), kWindow);

        const bool visible = std::any_of(window.begin(), window.begin() + 50,
                                         [](const double v) { return std::abs(v) > 0.5; });
        QVERIFY(visible);   // 50 samples = half a period: the sine reaches its peak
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