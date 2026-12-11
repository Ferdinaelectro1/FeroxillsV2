//
// Created by ferdinand on 11/02/2026.
//

#include "Trigger.h"
#include <algorithm>
#include "../../core/analyser/SamplesAnalyser.h"

TriggerMode::TriggerMode(const TriggerConfig &config) : _config(config) {}

void TriggerMode::setConfig(const TriggerConfig &config) {
    _config = config;
    _captured = false;          // any change re-arms a single shot
    _capturedWindow.clear();
}

std::optional<ScaleSuggestion> TriggerMode::processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, const size_t window_size) {

    if (!_config.level.has_value()) {
        std::fill_n(window, window_size, 0.0);
        return std::nullopt;
    }
    if (ringBuf->size() < 2000 + window_size) return std::nullopt;

    // Single shot already captured: show the frozen frame, copied from our own memory
    // (we must not rely on what the caller left in `window`).
    if (_config.type == TriggerType::SINGLE_SHOOT_TRIGGER && _captured) {
        std::copy(_capturedWindow.begin(), _capturedWindow.end(), window);
        return std::nullopt;
    }

    // Work on a snapshot: new samples may be pushed while we analyse.
    const QVector<double> snapshot = ringBuf->getRecentWindows(2000 + window_size);
    const QVector<double> researchBuffer = snapshot.mid(0, 2000);
    const auto firstRisingPos = SamplesAnalyser::getFirstRisingPos(researchBuffer, *_config.level);

    if (!firstRisingPos.has_value()) {
        std::fill_n(window, window_size, 0.0);
        return std::nullopt;
    }

    // The viewport always starts at window[0] (same convention as AutoMode and FViewModel),
    // so the window begins on the trigger sample and continues with what follows it.
    const size_t idx = *firstRisingPos;
    if (idx + window_size > static_cast<size_t>(snapshot.size())) {
        std::fill_n(window, window_size, 0.0);
        return std::nullopt;
    }
    for (size_t i = 0; i < window_size; ++i) {
        window[i] = snapshot[static_cast<qsizetype>(idx + i)];
    }

    if (_config.type == TriggerType::SINGLE_SHOOT_TRIGGER) {
        _capturedWindow.assign(window, window + window_size);
        _captured = true;
    }
    return std::nullopt;
}