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
        _samplesRingBuf.clear();
        _displaySamples.fill(0.0);   // blank screen until the new source sends enough samples
        _nextExpectedIndex.clear();   // a new provider starts counting from 0 again
        _samplesRingBuf.setSampleRate(0.0);   // unknown again until the new source sends its first block
        _chain.reset();   // a new source: stages must not carry the old signal's memory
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


bool Backend::checkContinuity(const SampleBlock &block) {
    bool contiguous = true;
    const auto it = _nextExpectedIndex.find(block.channel);
    if (it != _nextExpectedIndex.end()) {
        const uint64_t expected = it->second;
        if (block.startIndex > expected) {
            contiguous = false;
            qWarning() << "Lost" << (block.startIndex - expected)
                       << "samples on channel" << block.channel;
        } else if (block.startIndex < expected) {
            contiguous = false;
            qWarning() << "Stream went backwards on channel" << block.channel
                       << "(expected" << expected << "got" << block.startIndex << ")";
        }
    }
    _nextExpectedIndex[block.channel] = block.endIndex();
    return contiguous;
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
    // Continuity is a property of the SOURCE, so we check the raw block, and we make
    // the stages forget their memory if the stream was interrupted.
    if (!checkContinuity(*block)) _chain.reset();

    const SampleBlockPtr processed = _chain.process(block);
    if (!processed || processed->samples.empty()) return;   // a stage needs more input first

    // From here on, only the processed block counts (a stage may change the rate).
    _samplesRingBuf.setSampleRate(processed->sampleRate);
    updateTimeDivLimits(processed->sampleRate);
    _samplesRingBuf.pushBlock(processed->samples.data(), processed->samples.size());
    setMaxVoltage(processed->samples);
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
        applyScaleSuggestion(_display_context.processDisplaySamples(
            &_samplesRingBuf, _displaySamples.data(), Feroxills::Constants::MAX_WINDOWS_SIZE));

        // Read the time/div AFTER the suggestion was applied: Auto may have changed it.
        // While the sample rate is unknown, this yields 0 and the view skips the frame.
        const size_t screenSamples = Feroxills::TimeBase::samplesPerScreen(
            FSettings::instance()->getTimeDiv(), _samplesRingBuf.sampleRate());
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