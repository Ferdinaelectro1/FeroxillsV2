//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <cstddef>
#include "../../src/core/TimeBase.h"

using namespace Feroxills;

class TimeBaseTest final : public QObject {
    Q_OBJECT
private slots:
    void samplesPerScreenRoundsInsteadOfTruncating() {
        // 0.01f is stored as 0.00999999977..., so 10 * 0.01f * 44100 = 4409.9999
        QCOMPARE(TimeBase::samplesPerScreen(0.01f, 44100.0), std::size_t(4410));
        QCOMPARE(TimeBase::samplesPerScreen(0.5f, 960.0),    std::size_t(4800));
    }

    void floorAndCeilHitExactTableValues() {
        QCOMPARE(static_cast<float>(TimeBase::floorToScale(0.001)), 1e-3f);  // needs the tolerance
        QCOMPARE(static_cast<float>(TimeBase::ceilToScale(0.001)),  1e-3f);
        QCOMPARE(static_cast<float>(TimeBase::floorToScale(0.0159)), 1e-2f);
        QCOMPARE(static_cast<float>(TimeBase::ceilToScale(9.07e-6)), 1e-5f);
    }

    void limitsFollowTheSampleRate() {
        const auto soft = TimeBase::horizontalScaleLimits(44100.0);
        QCOMPARE(static_cast<float>(soft.min), 1e-5f);
        QCOMPARE(static_cast<float>(soft.max), 1e-2f);

        const auto serial = TimeBase::horizontalScaleLimits(960.0);
        QCOMPARE(static_cast<float>(serial.min), 5e-4f);
        QCOMPARE(static_cast<float>(serial.max), 0.5f);
    }

    void limitsKeepWindowsInsideBounds_data() {
        QTest::addColumn<double>("rate");
        for (const double r : {1.0, 10.0, 100.0, 960.0, 9600.0, 44100.0, 1e6})
            QTest::newRow(qPrintable(QString::number(r))) << r;
    }

    void limitsKeepWindowsInsideBounds() {
        QFETCH(double, rate);
        const auto l = TimeBase::horizontalScaleLimits(rate);
        QVERIFY(l.min <= l.max);
        QVERIFY(TimeBase::samplesPerScreen(l.min, rate) >= Constants::MIN_WIDOWS_SIZE);
        QVERIFY(TimeBase::samplesPerScreen(l.max, rate) <= Constants::MAX_WINDOWS_SIZE);
    }

    void invalidSampleRateFallsBackToTheWholeTable() {
        for (const double bad : {0.0, -5.0, std::nan("")}) {
            const auto l = TimeBase::horizontalScaleLimits(bad);
            QCOMPARE(static_cast<float>(l.min), 1e-9f);
            QCOMPARE(static_cast<float>(l.max), 5.0f);
        }
    }
};

QTEST_MAIN(TimeBaseTest)
#include "TimeBaseTest.moc"