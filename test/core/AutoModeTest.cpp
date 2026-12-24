//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <cmath>
#include <vector>
#include "src/core/display/Auto.h"
#include <type_traits>
#include <QObject>
static_assert(!std::is_base_of_v<QObject, IDisplayMode>, "display modes must stay plain C++");

namespace {
constexpr double kPi = 3.14159265358979323846;
using Buffer = FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE>;

    void pushSine(Buffer &buf, const int count, const int periodInSamples) {
        std::vector<double> v(count);
        for (int i = 0; i < count; ++i)
            v[i] = std::sin(2.0 * kPi * i / periodInSamples + 0.1);   // amplitude 1 V
        buf.pushBlock(v.data(), v.size());
    }
    // Locks onto a trigger, lets `extra` more samples arrive, then asks for the window.
    std::vector<double> autoWindowWithExtraData(const int extra) {
        constexpr size_t windowSize = 500;
        Buffer buf;
        buf.setSampleRate(10000.0);
        pushSine(buf, 5000, 80);
        std::vector<double> window(windowSize, 0.0);
        AutoMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), windowSize);   // locks onto a trigger
        if (extra > 0) pushSine(buf, extra, 80);                              // new data arrives meanwhile
        (void) mode.processDisplaySamples(&buf, window.data(), windowSize);   // builds the window
    return window;
}
}

class AutoModeTest final : public QObject {
    Q_OBJECT
private slots:
    void suggestsScalesOnceAndAlignsTheWindow() {
        constexpr size_t windowSize = 500;
        Buffer buf;
        buf.setSampleRate(10000.0);
        pushSine(buf, 5000, 80);   // 80 samples per period = 8 ms at 10 kHz
        std::vector<double> window(windowSize, 0.0);
        AutoMode mode;

        // 1st call: only locks onto a trigger, nothing to suggest yet.
        QVERIFY(!mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());

        // 2nd call: the window is complete and the scales are suggested.
        const auto suggestion = mode.processDisplaySamples(&buf, window.data(), windowSize);
        QVERIFY(suggestion.has_value());
        QVERIFY(suggestion->timeDiv.has_value());
        QVERIFY(suggestion->voltDiv.has_value());
        // 2 periods = 16 ms over 10 divisions = 1.6 ms/div -> next table step is 2 ms/div
        QCOMPARE(static_cast<float>(*suggestion->timeDiv), 2e-3f);
        // ~2 V peak to peak over 8 divisions = 0.25 V/div -> next table step is 0.5 V/div
        QCOMPARE(static_cast<float>(*suggestion->voltDiv), 0.5f);

        // The window starts exactly on the trigger sample: the last sample at or below the
        // trigger level, followed by the first one above it.
        QVERIFY(window[0] <= 1e-9);
        QVERIFY(window[1] > 1e-9);

        // Auto-scale is offered once per mode instance.
        QVERIFY(!mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());
        QVERIFY(!mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());
    }

    void noTimeSuggestionWhenSampleRateIsUnknown() {
        constexpr size_t windowSize = 500;
        Buffer buf;                       // sample rate left at 0
        pushSine(buf, 5000, 80);
        std::vector<double> window(windowSize, 0.0);
        AutoMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), windowSize);
        const auto suggestion = mode.processDisplaySamples(&buf, window.data(), windowSize);

        QVERIFY(suggestion.has_value());
        QVERIFY(!suggestion->timeDiv.has_value());   // no rate, no period in seconds
        QVERIFY(suggestion->voltDiv.has_value());    // the amplitude does not need it
    }

    void screenStartsAtTheBeginningOfTheWindowByDefault() {
        const AutoMode mode;
        QCOMPARE(mode.viewStart(441, 7000), size_t(0));
    }

    void recoversAfterTheBufferWasCleared() {
        constexpr size_t windowSize = 500;
        Buffer buf;
        buf.setSampleRate(10000.0);
        pushSine(buf, 5000, 80);
        std::vector<double> window(windowSize, 0.0);
        AutoMode mode;

        (void) mode.processDisplaySamples(&buf, window.data(), windowSize);   // locks onto a trigger
        buf.clear();                                                          // e.g. the provider changed
        pushSine(buf, 5000, 80);

        // The old trigger position points at samples that no longer exist: no crash, no garbage.
        QVERIFY(!mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());   // notices
        QVERIFY(!mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());   // new trigger
        QVERIFY(mode.processDisplaySamples(&buf, window.data(), windowSize).has_value());    // suggestion
    }

    void windowStaysAnchoredOnTheTriggerWhileDataArrives() {
        const auto reference = autoWindowWithExtraData(0);
        QVERIFY(reference[1] != 0.0);                           // the window was really built
        for (const int extra : {1, 777, 4000})
            QVERIFY(autoWindowWithExtraData(extra) == reference);   // same window, not shifted
    }
};

QTEST_MAIN(AutoModeTest)
#include "AutoModeTest.moc"