//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_CONTINU_H
#define FEROXILLS_CONTINU_H

#include <cstdint>
#include "IDisplayMode.h"

/// Slow scrolling display: the window starts at a cursor that advances by a few samples at
/// every call. The cursor belongs to the mode: reading never alters the buffer.
class ContinuMode final : public IDisplayMode {
public:
    std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) override;

private:
    static constexpr uint64_t kScrollStep = 5;   // samples the window moves by, per call
    uint64_t _cursor = 0;                        // sequence number of the first displayed sample
};

#endif //FEROXILLS_CONTINU_H