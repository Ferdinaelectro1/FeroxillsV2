//
// Created by ferdinand on 12/14/26.
//

#ifndef FEROXILLS_DECIMATESTAGE_H
#define FEROXILLS_DECIMATESTAGE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include "IProcessingStage.h"

/**
 * Keeps one sample out of `factor` and divides the sample rate by `factor`.
 *
 * Output sample j is the input sample at absolute index j * factor, so the output
 * stays on the same timeline: time = index / sampleRate holds before and after.
 * Because the phase comes from the absolute index, the stage needs no memory, and
 * the result does not depend on how the stream is cut into blocks.
 *
 * It does NOT filter. Frequencies above the new Nyquist limit (rate / 2 / factor)
 * would fold back into the band (aliasing): put a low-pass stage before it.
 */
class DecimateStage final : public IProcessingStage {
public:
    explicit DecimateStage(const size_t factor) : _factor(std::max<size_t>(factor, 1)) {}

    SampleBlockPtr process(SampleBlockPtr in) override {
        if (!in || in->samples.empty()) return nullptr;
        if (_factor == 1) return in;   // nothing to do, and nothing to copy

        const uint64_t m = _factor;
        // Output indices j such that start <= j*m < end, i.e. ceil(start/m) <= j < ceil(end/m).
        const uint64_t firstOut = (in->startIndex + m - 1) / m;
        const uint64_t endOut   = (in->endIndex() + m - 1) / m;
        if (firstOut >= endOut) return nullptr;   // this block contains no multiple of m

        auto out = std::make_shared<SampleBlock>();
        out->channel    = in->channel;
        out->sampleRate = in->sampleRate / static_cast<double>(m);
        out->startIndex = firstOut;
        out->samples.reserve(endOut - firstOut);
        for (uint64_t j = firstOut; j < endOut; ++j) {
            out->samples.push_back(in->samples[j * m - in->startIndex]);
        }
        return out;
    }

private:
    size_t _factor;
};

#endif //FEROXILLS_DECIMATESTAGE_H