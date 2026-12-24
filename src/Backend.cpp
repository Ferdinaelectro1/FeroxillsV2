//
// Created by ferdinand on 08/02/2026.
//

#include "Backend.h"
#include "core/FConstantes.h"
#include "core/FSettings.h"
#include "io/SoftwareProvider.h"
#include "core/TimeBase.h"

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

Backend::Backend(QObject *parent) : QObject(parent),_maxVoltage(0),_display_context(this, DisplayModeEnum::CONTINU) {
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
    _timer = new QTimer(this);
    connect(_timer,&QTimer::timeout,this,&Backend::onTimeOut); //timer d'affichage de chaque frame (on peut regler le fps ici)
    _timer->setInterval(50);
    _timer->start();
    connect(_source_controller, &ProviderSourceController::currentProviderTypeChanged,
    this, [this](ProviderType::Type) {
        // Reset the display buffer on provider switch, otherwise the
        // previous provider's last frame stays frozen on screen until
        // the new provider emits its first samples.
        _displaySamples.fill(0.0);   // blank screen until the new source sends enough samples
        _chain.reset();   // a new source: stages must not carry the old signal's memory
        _channelBuffer.clear();      // content, sample rate and continuity expectations
        _rawContinuity.reset();
        _displaySamples.fill(0.0);   // (already there) blank screen until the new source sends enough
        _chain.reset();              // (already there)
});
}

double Backend::getMaxVoltage() const {
    return  _maxVoltage;
}

void Backend::setMaxVoltage(const std::vector<double>& voltageSamples) {
    // Scan the whole block first, then notify QML at most once per block
    // (the old version could emit once per sample).
    double blockMax = _maxVoltage;
    for (const double v : voltageSamples)
        blockMax = std::max(blockMax, v);
    if (blockMax > _maxVoltage) {
        _maxVoltage = blockMax;
        emit MaxVoltageChanged();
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

    // Continuity of the RAW stream: if samples were lost, the stages must forget their memory.
    const auto raw = _rawContinuity.observe(*block);
    if (raw.status != ContinuityTracker::Status::First &&
        raw.status != ContinuityTracker::Status::Contiguous) {
        qWarning() << "Source discontinuity on channel" << block->channel
                   << ContinuityTracker::name(raw.status) << "lost" << raw.lost;
        _chain.reset();
        }

    const SampleBlockPtr processed = _chain.process(block);
    if (!processed || processed->samples.empty()) return;   // a stage needs more input first

    // The channel buffer keeps its content contiguous (see ChannelBuffer).
    const auto result = _channelBuffer.append(*processed);
    if (result.outcome == ChannelBuffer::Outcome::Rejected) return;
    if (result.outcome == ChannelBuffer::Outcome::RestartedNewFormat) {
        _displaySamples.fill(0.0);   // the old picture used another time base
    }
    if (result.outcome != ChannelBuffer::Outcome::Appended) {
        qDebug() << "Display buffer restarted after a discontinuity of the stream";
    }

    updateTimeDivLimits(processed->sampleRate);
    setMaxVoltage(processed->samples);
}

void Backend::onTimeOut() {
    static bool analyse = false;
    static unsigned long count = 0;
    if (_run) {
        count++;
        if (!analyse && count > 200) {
            const QVector<double> analyseVec = _channelBuffer.ring().getRecentWindows(512);
            const SamplesParameter param = _analyser.getSamplesParameter(analyseVec);
            if (param.isPeriodic)
              printSamplesParameter(param);
            else
                qWarning() << "This signal is not a periodic signal";
            analyse = true;
        }
        // Send the data to the display-processing system to decide how to render it
        // using the circular buffer
        applyScaleSuggestion(_display_context.processDisplaySamples(
            &_channelBuffer.ring(), _displaySamples.data(), Feroxills::Constants::MAX_WINDOWS_SIZE));

        // Read the time/div AFTER the suggestion was applied: Auto may have changed it.
        // While the sample rate is unknown, this yields 0 and the view skips the frame.
        const size_t screenSamples = Feroxills::TimeBase::samplesPerScreen(
            FSettings::instance()->getTimeDiv(), _channelBuffer.ring().sampleRate());
        const size_t viewStart = _display_context.viewStart(screenSamples, Feroxills::Constants::MAX_WINDOWS_SIZE);

        emit displaySamplesReady(_displaySamples,
                                 static_cast<qsizetype>(viewStart),
                                 static_cast<qsizetype>(screenSamples));
    }
}

void Backend::updateTimeDivLimits(const double sampleRate) {
    if (sampleRate == _limitsSampleRate) return;   // same source speed: nothing to do
    _limitsSampleRate = sampleRate;
    const auto limits = Feroxills::TimeBase::horizontalScaleLimits(sampleRate);
    FSettings::instance()->setTimeDivLimits(limits.min, limits.max);
}


ProviderSourceController * Backend::getProviderSourceController() const {
    return  _source_controller;
}

void Backend::applyScaleSuggestion(const std::optional<ScaleSuggestion>& suggestion) {
    if (!suggestion) return;
    auto *settings = FSettings::instance();
    if (suggestion->timeDiv) settings->setTimeDiv(*suggestion->timeDiv);   // clamped by FSettings
    if (suggestion->voltDiv) settings->setCh1VoltDiv(*suggestion->voltDiv);
}