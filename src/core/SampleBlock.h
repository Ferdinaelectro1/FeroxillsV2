//
// Created by ferdinand on 12/10/26.
//

#ifndef FEROXILLS_SAMPLEBLOCK_H
#define FEROXILLS_SAMPLEBLOCK_H
#include <cstdint>
#include <vector>
#include <cstddef>
#include <memory>

/**
 * A chunk of consecutive samples from ONE channel, with the metadata
 * needed to interpret it (sample rate, position in the stream).
 * Pure C++ (no Qt) so it can be unit tested and shared with other languages.
 * Treat it as immutable once emitted: stages produce new blocks, never edit old ones.
 */
struct SampleBlock {
    uint32_t            channel    = 0;
    double              sampleRate = 0.0;  // in Hz, 0 means "unknown / not set"
    uint64_t            startIndex = 0;    // absolute index of samples[0], per channel
    std::vector<double> samples;

    [[nodiscard]] size_t   size() const { return samples.size(); }
    [[nodiscard]] uint64_t endIndex() const { return startIndex + samples.size(); } // one past the last
    [[nodiscard]] bool     isValid() const { return sampleRate > 0.0 && !samples.empty(); }
};

using SampleBlockPtr = std::shared_ptr<const SampleBlock>;

#endif //FEROXILLS_SAMPLEBLOCK_H