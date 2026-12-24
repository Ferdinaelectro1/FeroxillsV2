#include "Auto.h"
#include "../analyser/SamplesAnalyser.h"
#include "../FConstantes.h"

std::optional<ScaleSuggestion> AutoMode::computeAutoScale(const QVector<double>& snapshot, const double sampleRate) {
    if (_scaled) return std::nullopt;   // auto-scale happens once per mode instance

    const auto [min, max] = SamplesAnalyser::getMinMaxVoltage(snapshot);
    const auto vPerDiv = static_cast<float>((max - min) / Feroxills::Constants::VERTICAL_DIVISIONS);

    ScaleSuggestion suggestion;
    suggestion.voltDiv = SamplesAnalyser::getVerticalAdaptedScale(vPerDiv);

    if (const auto signalPeriod = SamplesAnalyser::getPeriod(snapshot, sampleRate)) {
        const double secondsPerDiv = (*signalPeriod * Feroxills::Constants::NUMBER_OF_PERIOD_PRINT_IN_AUTO)
                                     / Feroxills::Constants::HORIZONTAL_DIVISIONS;
        suggestion.timeDiv = SamplesAnalyser::getHorizontalAdaptedScale(
            static_cast<float>(secondsPerDiv), _currentHorizontalScale);
    }
    _scaled = true;
    return suggestion;
}

std::optional<ScaleSuggestion> AutoMode::processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, const size_t window_size) {
    constexpr size_t kSearchSize = 2000;   // how many recent samples are scanned for a rising edge
    if (ringBuf->size() < kSearchSize + window_size) return std::nullopt;

    if (_holdoffActive) {
        // "search" state: look for a new trigger among the most recent samples.
        const size_t snapshotSize = kSearchSize + window_size;
        const uint64_t snapshotStart = ringBuf->endSeq() - snapshotSize;
        QVector<double> snapshot;
        if (!ringBuf->tryRead(snapshotStart, snapshotSize, snapshot)) return std::nullopt;

        const auto [min, max] = SamplesAnalyser::getMinMaxVoltage(snapshot);
        const auto trigger = (min + max) / 2;
        // The research region is the last kSearchSize samples of the snapshot.
        const QVector<double> researchBuffer = snapshot.mid(static_cast<qsizetype>(window_size),
                                                            static_cast<qsizetype>(kSearchSize));
        const auto firstRisingPos = SamplesAnalyser::getFirstRisingPos(researchBuffer, trigger);

        if (firstRisingPos.has_value()) {
            // Sequence number of the trigger sample: start of the snapshot, then the research
            // region, then its position inside the region.
            _triggerSeq = snapshotStart + window_size + *firstRisingPos;
            _holdoffActive = false;
            return std::nullopt;
        }

        // No trigger found: fall back to roll mode (most recent samples, un-synchronized).
        for (size_t i = 0; i < window_size; i++) {
            window[i] = snapshot[static_cast<qsizetype>(kSearchSize + i)];
        }
        return computeAutoScale(snapshot, ringBuf->sampleRate());
    }

    // "filling" state: wait until a full window exists after the accepted trigger.
    if (_triggerSeq < ringBuf->beginSeq()) {
        _holdoffActive = true;   // the trigger sample is gone (buffer cleared or overwritten)
        return std::nullopt;
    }
    if (ringBuf->endSeq() < _triggerSeq + window_size) {
        return std::nullopt;     // not enough samples yet; the caller keeps the previous frame
    }

    QVector<double> fullWindow;
    if (!ringBuf->tryRead(_triggerSeq, window_size, fullWindow)) {
        _holdoffActive = true;   // defensive: the range changed under our feet
        return std::nullopt;
    }
    _holdoffActive = true;       // next call searches a new trigger
    for (size_t i = 0; i < window_size; i++) {
        window[i] = fullWindow[static_cast<qsizetype>(i)];
    }
    return computeAutoScale(fullWindow, ringBuf->sampleRate());
}