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

Backend::Backend(QObject *parent) : QObject(parent),_maxVoltage(0),_display_context(this, DisplayModeEnum::CONTINU),_hub(&Backend::setupStages) {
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
        _hub.resetAll();             // every channel: content, rate, continuity, stage memory
});
    QTimer::singleShot(5000, this, [this] { setDisplayedChannel(1); });
    QTimer::singleShot(10000, this, [this] { setDisplayedChannel(0); });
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
    const auto result = _hub.push(block);
    if (result.rejected) {
        qWarning() << "Dropped an invalid SampleBlock";
        return;
    }

    using Status = ContinuityTracker::Status;
    if (result.raw.status != Status::First && result.raw.status != Status::Contiguous) {
        qWarning() << "Source discontinuity on channel" << block->channel
                   << ContinuityTracker::name(result.raw.status) << "lost" << result.raw.lost;
    }
    if (!result.processed) return;   // a stage needs more input first
    if (result.buffer.outcome != ChannelBuffer::Outcome::Appended) {
        qDebug() << "Buffer of channel" << block->channel << "restarted after a discontinuity";
    }

    // Only the displayed channel drives the display and the settings that depend on it.
    if (block->channel != _displayedChannel) return;
    if (result.buffer.outcome == ChannelBuffer::Outcome::RestartedNewFormat) {
        _displaySamples.fill(0.0);   // the old picture used another time base
    }
    updateTimeDivLimits(result.processed->sampleRate);
    setMaxVoltage(result.processed->samples);
}

void Backend::onTimeOut() {
    static bool analyse = false;
    static unsigned long count = 0;
    if (_run) {
        count++;
        if (!analyse && count > 200) {
            const QVector<double> analyseVec = displayedRing().getRecentWindows(512);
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
            &displayedRing(), _displaySamples.data(), Feroxills::Constants::MAX_WINDOWS_SIZE));

        // Read the time/div AFTER the suggestion was applied: Auto may have changed it.
        // While the sample rate is unknown, this yields 0 and the view skips the frame.
        const size_t screenSamples = Feroxills::TimeBase::samplesPerScreen(
            FSettings::instance()->getTimeDiv(), displayedRing().sampleRate());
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

void Backend::setupStages(ProcessingChain &chain, const uint32_t channel) {
    Q_UNUSED(chain);
    Q_UNUSED(channel);
    // The processing stages of every channel are configured here (none yet).
}

ChannelBuffer::Ring &Backend::displayedRing() {
    return _hub.pipeline(_displayedChannel).buffer().ring();   // created on first use, never null
}

void Backend::setDisplayedChannel(const int channel) {
    if (channel < 0 || static_cast<uint32_t>(channel) == _displayedChannel) return;
    _displayedChannel = static_cast<uint32_t>(channel);
    _displaySamples.fill(0.0);            // the old picture belongs to another channel
    _display_context.resetMode();         // the modes remember positions in the previous buffer
    const double rate = displayedRing().sampleRate();
    if (rate > 0.0) updateTimeDivLimits(rate);
    emit displayedChannelChanged();
}