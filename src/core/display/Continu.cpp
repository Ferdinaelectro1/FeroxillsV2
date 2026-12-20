//
// Created by ferdinand on 11/02/2026.
//

#include "Continu.h"
#include <algorithm>

std::optional<ScaleSuggestion> ContinuMode::processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, const size_t window_size) {
    const uint64_t begin = ringBuf->beginSeq();
    const uint64_t end = ringBuf->endSeq();

    // First call, or the samples under the cursor were overwritten (the source is faster
    // than the scrolling): restart from the oldest sample still stored.
    if (_cursor < begin || _cursor > end) _cursor = begin;
    _cursor = std::min(_cursor + kScrollStep, end);

    const size_t available = static_cast<size_t>(std::min<uint64_t>(end - _cursor, window_size));
    QVector<double> samples;
    if (!ringBuf->tryRead(_cursor, available, samples)) {
        std::fill_n(window, window_size, 0.0);   // defensive: the buffer changed under our feet
        return std::nullopt;
    }
    std::copy(samples.begin(), samples.end(), window);
    std::fill(window + available, window + window_size, 0.0);   // no data yet: blank, not stale
    return std::nullopt;
}