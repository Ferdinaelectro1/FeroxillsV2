//
// Created by ferdinand on 08/02/2026.
//

#include "Backend.h"
#include "core/FConstantes.h"
#include "core/FSettings.h"
#include "core/event/EventBus.h"
#include "io/SoftwareProvider.h"

static void printSamplesParameter(const SamplesParameter& param) {
    constexpr double ech_freq = (1.0/44100.0);
    qDebug() << "*******Parameters*******";
    qDebug() << "**Voltage Max = "<< param.voltage_max;
    qDebug() << "**Voltage Min = "<< param.voltage_min;
    qDebug() << "**First rising pos = "<<param._first_rising_pos;
    qDebug() << "**Second rising pos = "<<param._second_rising_pos;
    qDebug() << "**Period Samples = " << param.periodSamples;
    qDebug() << "**Period = "<<param.periodSamples * ech_freq;
    qDebug() << "**Frequency = "<<1/(param.periodSamples * ech_freq);
}

Backend::Backend(QObject *parent) : QObject(parent),_maxVoltage(0),_display_context(this,std::make_unique<ContinuMode>()) {
    qDebug() << "App launch";
    auto s = SoftwareProviderSettings();
    s.set_interval_ms(10);
    s.set_frequency(150);
    s.set_voltage(4);
    s.set_phase(0);
    s.set_type(SignalType::SINUS);
    _source_controller = new ProviderSourceController(ProviderType::SOFTWARE_SOURCE,&s,this);
    _displaySamples.resize(Feroxills::Constants::MAX_WINDOWS_SIZE, 0.0);
    connect(_source_controller,&ProviderSourceController::samplesAvailable,this,&Backend::dataAvailable);
    /*Re-emit the signal coming from the event bus in the backend so the trigger parameters can be retrieved from QML*/
    connect(EventBus::getInstance(),&EventBus::TriggerModeDisplayInvoked,this,&Backend::triggerModeDisplayInvoked);
    _timer = new QTimer(this);
    connect(_timer,&QTimer::timeout,this,&Backend::onTimeOut); //timer d'affichage de chaque frame (on peut regler le fps ici)
    _timer->setInterval(50);
    _timer->start();
    connect(_source_controller, &ProviderSourceController::currentProviderTypeChanged,
    this, [this](ProviderType::Type) {
        // Reset the display buffer on provider switch, otherwise the
        // previous provider's last frame stays frozen on screen until
        // the new provider emits its first samples.
        _samplesRingBuf.fillAllWith(0);
});
}

double Backend::getMaxVoltage() const {
    return  _maxVoltage;
}

void Backend::setMaxVoltage(const QVector<double>& voltageSamples) {
    for (const double voltage :  voltageSamples) {
        if (voltage > _maxVoltage) {
            _maxVoltage = voltage;
            emit MaxVoltageChanged();
        }
    }
}

bool Backend::get_run() const {
    return  _run;
}

void Backend::setRun(const bool run) {
    _run = run;
}

void Backend::dataAvailable(SampleBlockPtr block) {
    if (!block || !block->isValid()) {
        qWarning() << "Dropped an invalid SampleBlock";
        return;
    }
    // Temporary bridge: the rest of Backend still works with QVector<double>.
    // This goes away in step 1c.
    _samples = QVector<double>(block->samples.begin(), block->samples.end());
    for (const double ech : _samples)
        _samplesRingBuf.push(ech);

    setMaxVoltage(_samples);
}

void Backend::onTimeOut() {
    static bool analyse = false;
    static unsigned long count = 0;
    if (_run) {
        count++;
        if (!analyse && count > 200) {
            const QVector<double> analyseVec = _samplesRingBuf.getRecentWindows(512);
            const SamplesParameter param = _analyser.getSamplesParameter(analyseVec);
            if (param.isPeriodic)
              printSamplesParameter(param);
            else
                qWarning() << "This signal is not a periodic signal";
            analyse = true;
        }
        // Send the data to the display-processing system to decide how to render it
        // using the circular buffer
        _display_context.processDisplaySamples(&_samplesRingBuf,_displaySamples.data(),Feroxills::Constants::MAX_WINDOWS_SIZE);
        emit  displaySamplesReady(_displaySamples);
    }
}


ProviderSourceController * Backend::getProviderSourceController() const {
    return  _source_controller;
}