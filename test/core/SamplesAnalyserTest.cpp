//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <cmath>
#include "../../src/core/analyser/SamplesAnalyser.h"

namespace {
    constexpr double kPi = 3.14159265358979323846;

    // Sine with a period of exactly 100 samples. The phase offset keeps the zero
    // crossings between two samples (the detector wants one < 0 then one > 0).
    QVector<double> makeSine100(const int count) {
        QVector<double> v;
        v.reserve(count);
        for (int i = 0; i < count; ++i)
            v.append(std::sin(2.0 * kPi * i / 100.0 + 0.1));
        return v;
    }
}

class SamplesAnalyserTest final : public QObject {
    Q_OBJECT
private slots:
    void periodScalesWithSampleRate() {
        const auto sine = makeSine100(350);
        const auto slow = SamplesAnalyser::getPeriod(sine, 1000.0);
        const auto fast = SamplesAnalyser::getPeriod(sine, 44100.0);
        QVERIFY(slow.has_value());
        QVERIFY(fast.has_value());
        QCOMPARE(slow.value(), 0.1);                 // 100 samples at 1 kHz
        QCOMPARE(fast.value(), 100.0 / 44100.0);     // same samples, faster clock
    }

    void noPeriodWithoutAValidSampleRate() {
        const auto sine = makeSine100(350);
        for (const double bad : {0.0, -1.0, std::nan("")})
            QVERIFY(!SamplesAnalyser::getPeriod(sine, bad).has_value());
    }

    void noPeriodInAFlatSignal() {
        const QVector<double> flat(350, 0.0);
        QVERIFY(!SamplesAnalyser::getPeriod(flat, 44100.0).has_value());
    }
};

QTEST_MAIN(SamplesAnalyserTest)
#include "SamplesAnalyserTest.moc"