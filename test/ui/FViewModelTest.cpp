//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QSettings>
#include "src/ui/FViewModel.h"
#include "src/core/FSettings.h"

class FViewModelTest final : public QObject {
    Q_OBJECT
    QTemporaryDir _settingsDir;

    static QVector<double> ramp(const int size) {   // sample i has value i
        QVector<double> w(size);
        for (int i = 0; i < size; ++i) w[i] = i;
        return w;
    }

private slots:
    void initTestCase() {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, _settingsDir.path());
        FSettings::instance()->setCh1VoltDiv(1.0);   // y range = 1 V/div * 8 div / 2 = 4 V
    }

    void showsExactlyTheRequestedSliceOfTheWindow() {
        FViewModel vm;
        vm.setWindow(ramp(7000), 100, 5);

        const auto pts = vm.displayValues();
        QCOMPARE(pts.size(), qsizetype(5));
        QCOMPARE(pts.first().x(), 0.0);
        QCOMPARE(pts.last().x(), 1.0);
        QCOMPARE(pts.first().y(), 100.0 / 4.0);   // sample 100 is the first point
        QCOMPARE(pts.last().y(), 104.0 / 4.0);    // sample 104 is the last point
    }

    void tooFewPointsKeepThePreviousFrame() {
        FViewModel vm;
        QSignalSpy spy(&vm, &FViewModel::displayValuesChanged);
        vm.setWindow(ramp(7000), 0, 1);   // a line needs two points
        vm.setWindow(ramp(7000), 0, 0);   // unknown time base
        QCOMPARE(spy.count(), 0);
        QVERIFY(vm.displayValues().isEmpty());
    }

    void aSliceOutsideTheWindowIsRejected() {
        FViewModel vm;
        QSignalSpy spy(&vm, &FViewModel::displayValuesChanged);
        vm.setWindow(ramp(100), 90, 20);   // ends past the window
        vm.setWindow(ramp(100), -1, 10);   // starts before the window
        QCOMPARE(spy.count(), 0);
    }
};

QTEST_MAIN(FViewModelTest)
#include "FViewModelTest.moc"