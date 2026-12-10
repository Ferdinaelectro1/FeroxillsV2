//
// Created by ferdinand on 12/10/26.
//

#include <QTest>
#include <QSignalSpy>
#include <QSettings>
#include <QTemporaryDir>
#include "src/core/FSettings.h"

class FSettingsLimitsTest final : public QObject {
    Q_OBJECT
    QTemporaryDir _settingsDir;

private slots:
    void initTestCase() {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, _settingsDir.path());
    }

    void limitsClampTheTimeDiv() {
        auto *s = FSettings::instance();
        s->setTimeDivLimits(5e-4, 0.5);

        s->setTimeDiv(10.0);
        QCOMPARE(s->getTimeDiv(), 0.5);
        s->setTimeDiv(1e-9);
        QCOMPARE(s->getTimeDiv(), 5e-4);
        s->setTimeDiv(0.01);
        QCOMPARE(s->getTimeDiv(), 0.01);
    }

    void shrinkingTheRangeReclampsTheCurrentValue() {
        auto *s = FSettings::instance();
        s->setTimeDivLimits(1e-9, 5.0);
        s->setTimeDiv(0.1);                       // fine on a slow source

        QSignalSpy changed(s, &FSettings::onTimeDivChanged);
        s->setTimeDivLimits(1e-5, 0.01);          // switch to a fast source

        QCOMPARE(s->getTimeDiv(), 0.01);
        QCOMPARE(changed.count(), 1);
    }

    void limitSignalsFollowTheRange() {
        auto *s = FSettings::instance();
        s->setTimeDivLimits(1e-3, 1e-1);

        QSignalSpy atMax(s, &FSettings::limit_scale_increment);
        QSignalSpy atMin(s, &FSettings::limit_scale_decrement);
        QSignalSpy free (s, &FSettings::unlimit_all_scale);

        s->setTimeDiv(5.0);    QCOMPARE(atMax.count(), 1);
        s->setTimeDiv(0.01);   QCOMPARE(free.count(),  1);
        s->setTimeDiv(1e-9);   QCOMPARE(atMin.count(), 1);
    }

    void invalidRangeIsIgnored() {
        auto *s = FSettings::instance();
        s->setTimeDivLimits(1e-3, 1e-1);
        s->setTimeDivLimits(1.0, 0.001);          // min > max
        s->setTimeDiv(5.0);
        QCOMPARE(s->getTimeDiv(), 1e-1);          // the old range is still in force
    }
};

QTEST_MAIN(FSettingsLimitsTest)
#include "FSettingsLimitsTest.moc"