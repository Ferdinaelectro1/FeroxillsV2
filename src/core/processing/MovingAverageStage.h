//
// Created by ferdinand on 12/14/26.
//

#ifndef FEROXILLS_MOVINGAVERAGESTAGE_H
#define FEROXILLS_MOVINGAVERAGESTAGE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>
#include "IProcessingStage.h"

/**
 * Causal moving average: y[n] = mean(x[n-W+1] .. x[n]).
 *
 * - It needs W samples before it can output, so early calls may return nullptr.
 * - Output samples keep their position in time: y[n] has index n, on the same timeline
 *   as the input. The first output of a stream therefore starts at index W-1.
 * - It keeps the last W-1 samples between blocks, so the result does not depend on
 *   how the stream was cut into blocks.
 * - It forgets its history when the stream is interrupted (index gap, other channel
 *   or other sample rate), instead of trusting that someone called reset().
 */
class MovingAverageStage final : public IProcessingStage {
public:
    explicit MovingAverageStage(const size_t windowSize) : _window(std::max<size_t>(windowSize, 1)) {}

    SampleBlockPtr process(SampleBlockPtr in) override {
        if (!in || in->samples.empty()) return nullptr;

        // Not the continuation of what we saw: our history would be mixed with unrelated samples.
        if (_expectedStart.has_value() &&
            (in->startIndex != *_expectedStart || in->channel != _channel || in->sampleRate != _sampleRate)) {
            reset();
        }
        _channel = in->channel;
        _sampleRate = in->sampleRate;
        _expectedStart = in->endIndex();

        const size_t h = _history.size();   // always <= W-1
        std::vector<double> c;              // history followed by the new samples
        c.reserve(h + in->samples.size());
        c.insert(c.end(), _history.begin(), _history.end());
        c.insert(c.end(), in->samples.begin(), in->samples.end());
        const size_t total = c.size();

        SampleBlockPtr result;
        if (total >= _window) {
            auto out = std::make_shared<SampleBlock>();
            out->channel = in->channel;
            out->sampleRate = in->sampleRate;
            // c[0] has index (startIndex - h) and the first output is c[W-1].
            out->startIndex = in->startIndex + (_window - 1 - h);
            out->samples.reserve(total - (_window - 1));
            for (size_t p = _window - 1; p < total; ++p) {
                double sum = 0.0;
                for (size_t k = p + 1 - _window; k <= p; ++k) sum += c[k];   // always the same order
                out->samples.push_back(sum / static_cast<double>(_window));
            }
            result = out;
        }

        // Keep the last W-1 samples for the next block.
        const size_t keep = std::min(total, _window - 1);
        _history.assign(c.end() - static_cast<std::ptrdiff_t>(keep), c.end());
        return result;
    }

    void reset() override {
        _history.clear();
        _expectedStart.reset();
    }

private:
    size_t _window;
    std::vector<double> _history;
    std::optional<uint64_t> _expectedStart;
    uint32_t _channel = 0;
    double _sampleRate = 0.0;
};

#endif //FEROXILLS_MOVINGAVERAGESTAGE_H