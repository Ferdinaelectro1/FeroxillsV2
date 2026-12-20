//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_CONTINU_H
#define FEROXILLS_CONTINU_H

#include "IDisplayMode.h"

/// Roll mode: the screen always shows the most recent samples, the newest one on the right
/// edge. The scrolling speed is the real time: it follows the source, not a fixed step.
/// Stateless: it only reads the latest samples.
class ContinuMode final : public IDisplayMode {
public:
    std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) override;

    [[nodiscard]] size_t viewStart(size_t screenSamples, size_t windowSize) const override;
};

#endif //FEROXILLS_CONTINU_H