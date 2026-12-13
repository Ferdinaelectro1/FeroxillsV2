//
// Created by ferdinand on 11/02/2026.
//

#include "Trigger.h"
#include <algorithm>
#include "../analyser/SamplesAnalyser.h"

namespace {
    // How many samples we scan to find a rising edge.
    constexpr size_t kSearchSize = 2000;
}

TriggerMode::TriggerMode(const TriggerConfig &config) : _config(config) {}

size_t TriggerMode::triggerIndex(const size_t windowSize) {
    return windowSize / 2;
}

size_t TriggerMode::viewStart(const size_t screenSamples, const size_t windowSize) const {
    const size_t trigger = triggerIndex(windowSize);
    const size_t halfScreen = screenSamples / 2;
    return trigger > halfScreen ? trigger - halfScreen : 0;   // never underflow
}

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
    if (ringBuf->size() < window_size + kSearchSize) return std::nullopt;

    // Single shot already captured: show the frozen frame, copied from our own memory
    // (we must not rely on what the caller left in `window`).
    if (_config.type == TriggerType::SINGLE_SHOOT_TRIGGER && _captured) {
        std::copy(_capturedWindow.begin(), _capturedWindow.end(), window);
        return std::nullopt;
    }

    // Work on a snapshot: new samples may be pushed while we analyse.
    const size_t trigger = triggerIndex(window_size);
    const QVector<double> snapshot = ringBuf->getRecentWindows(window_size + kSearchSize);

    // Only look for edges that have a full half-window of history before them,
    // so the left part of the screen can show the real signal.
    const QVector<double> searchRegion = snapshot.mid(static_cast<qsizetype>(trigger),
                                                      static_cast<qsizetype>(kSearchSize));
    const auto risingPos = SamplesAnalyser::getFirstRisingPos(searchRegion, *_config.level);
    if (!risingPos.has_value()) {
        std::fill_n(window, window_size, 0.0);
        return std::nullopt;
    }

    // The edge sits at snapshot[trigger + risingPos], and must land on window[trigger]:
    // the window therefore starts at snapshot[risingPos].
    const size_t first = *risingPos;
    if (first + window_size > static_cast<size_t>(snapshot.size())) {   // cannot happen today
        std::fill_n(window, window_size, 0.0);
        return std::nullopt;
    }
    for (size_t i = 0; i < window_size; ++i) {
        window[i] = snapshot[static_cast<qsizetype>(first + i)];
    }

    if (_config.type == TriggerType::SINGLE_SHOOT_TRIGGER) {
        _capturedWindow.assign(window, window + window_size);
        _captured = true;
    }
    return std::nullopt;
}