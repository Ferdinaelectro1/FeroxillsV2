//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_AUTO_H
#define FEROXILLS_AUTO_H

#include <cstdint>
#include "IDisplayMode.h"

class AutoMode final : public IDisplayMode {
public:
    std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) override;

private:
    [[nodiscard]] std::optional<ScaleSuggestion> computeAutoScale(const QVector<double>& snapshot, double sampleRate);
    bool _scaled = false;
    float _currentHorizontalScale = 0.0;
    bool _holdoffActive = true;
    uint64_t _triggerSeq = 0;   // sequence number of the trigger sample
};


#endif //FEROXILLS_AUTO_H