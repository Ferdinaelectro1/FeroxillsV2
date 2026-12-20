//
// Created by ferdinand on 11/02/2026.
//

#include "Continu.h"
#include <algorithm>

size_t ContinuMode::viewStart(const size_t screenSamples, const size_t windowSize) const {
    // The newest sample sits at window[windowSize - 1]: put it on the right edge of the screen.
    return windowSize > screenSamples ? windowSize - screenSamples : 0;
}

std::optional<ScaleSuggestion> ContinuMode::processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, const size_t window_size) {
    // The most recent samples, right-aligned: the newest one is window[window_size - 1].
    const QVector<double> recent = ringBuf->getRecentWindows(window_size);
    const size_t count = static_cast<size_t>(recent.size());   // never more than window_size
    const size_t padding = window_size - count;
    std::fill_n(window, padding, 0.0);   // nothing there yet: blank, and the trace enters from the right
    std::copy(recent.begin(), recent.end(), window + padding);
    return std::nullopt;
}