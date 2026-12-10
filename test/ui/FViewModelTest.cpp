//
// Created by ferdinand on 12/10/26.
//

// test/ui/FViewModelTest.cpp
#include <QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QSettings>
#include "src/ui/FViewModel.h"
#include "src/core/FSettings.h"

class FViewModelTest final : public QObject {
    Q_OBJECT
    QTemporaryDir _settingsDir;   // lives as long as the test

private slots:
    void initTestCase() {
        // Keep the test away from the developer's real settings.
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, _settingsDir.path());
        FSettings::instance()->setTimeDiv(0.001);   // 1 ms/div -> 10 ms on screen
    }

    void sameTimeDivShowsDifferentPointCountsPerRate() {
        const QVector<double> window(7000, 0.0);
        FViewModel vm;

        vm.setWindow(window, 44100.0);
        QCOMPARE(vm.displayValues().size(), qsizetype(441));   // 10 ms at 44.1 kHz

        vm.setWindow(window, 960.0);
        QCOMPARE(vm.displayValues().size(), qsizetype(10));    // 10 ms at 960 Hz (9.6 rounded)
    }

    void xAxisSpansZeroToOne() {
        const QVector<double> window(7000, 0.0);
        FViewModel vm;
        vm.setWindow(window, 44100.0);
        const auto pts = vm.displayValues();
        QCOMPARE(pts.first().x(), 0.0);
        QCOMPARE(pts.last().x(), 1.0);
    }

    void unknownSampleRateKeepsPreviousFrame() {
        const QVector<double> window(7000, 0.0);
        FViewModel vm;
        QSignalSpy spy(&vm, &FViewModel::displayValuesChanged);

        vm.setWindow(window, 0.0);
        QCOMPARE(spy.count(), 0);
        QVERIFY(vm.displayValues().isEmpty());
    }
};

QTEST_MAIN(FViewModelTest)
#include "FViewModelTest.moc"