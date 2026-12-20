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
    if (ringBuf->size() < 2000 + window_size) return std::nullopt;
    constexpr qsizetype size_of_researchBuffer_in_recent_window = 2000;

    if (_holdoffActive) {
        // "search" state: looking for a new trigger
        uint64_t pushCountAtSnapshot = 0;
        const QVector<double> snapshot = ringBuf->getRecentWindowsWithCount(2000 + window_size, pushCountAtSnapshot);
        const auto [min, max] = SamplesAnalyser::getMinMaxVoltage(snapshot);
        const auto trigger = (min + max) / 2;
        const QVector<double> researchBuffer = snapshot.mid((snapshot.size() - 1) - size_of_researchBuffer_in_recent_window,
                                                            size_of_researchBuffer_in_recent_window);
        const auto firstRisingPos = SamplesAnalyser::getFirstRisingPos(researchBuffer, trigger);

        if (firstRisingPos.has_value()) {
            const auto idx = firstRisingPos.value();
            // account for the samples already elapsed since the trigger, within the small research window
            _pushCountAtTrigger = pushCountAtSnapshot - (size_of_researchBuffer_in_recent_window - idx);
            _holdoffActive = false;
            return std::nullopt;
        }
        // no trigger found: fall back to roll mode (most recent samples, un-synchronized)
        const auto offset = static_cast<qsizetype>(snapshot.size() - window_size);
        for (size_t i = 0; i < window_size; i++) {
            window[i] = snapshot[offset + static_cast<qsizetype>(i)];
        }
        return computeAutoScale(snapshot, ringBuf->sampleRate());
    }

    // "filling" state: ignore any new trigger candidate, just count elapsed samples since the accepted trigger
    const uint64_t currentTotalPushed = ringBuf->totalPushed();
    const size_t currentCount = currentTotalPushed - _pushCountAtTrigger;
    if (currentCount < window_size) {
        return std::nullopt;   // caller keeps the previous stable frame
    }

    QVector<double> fullWindow;
    if (!ringBuf->tryGetWindowSinceTrigger(_pushCountAtTrigger, window_size, fullWindow)) {
        // The samples since the trigger are no longer all stored (buffer cleared or
        // overwritten): start looking for a new trigger.
        _holdoffActive = true;
        return std::nullopt;
    }
    _holdoffActive = true;
    for (size_t i = 0; i < window_size; i++) {
        window[i] = fullWindow[static_cast<qsizetype>(i)];
    }
    return computeAutoScale(fullWindow, ringBuf->sampleRate());
}