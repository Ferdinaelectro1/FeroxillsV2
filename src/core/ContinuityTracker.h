//
// Created by ferdinand on 12/24/26.
//

#ifndef FEROXILLS_CONTINUITYTRACKER_H
#define FEROXILLS_CONTINUITYTRACKER_H

#include <cstdint>
#include "SampleBlock.h"

/// Watches the blocks of ONE stream and tells whether each block continues the previous one.
class ContinuityTracker {
public:
    enum class Status {
        First,           // nothing seen before (or just after reset())
        Contiguous,      // starts exactly where the previous block ended
        Gap,             // starts later: samples were lost
        Backwards,       // starts earlier: a repeated block, or a stream that restarted
        FormatChanged    // another channel or another sample rate
    };

    struct Report {
        Status   status = Status::First;
        uint64_t lost   = 0;   // number of missing samples, only meaningful for Gap
    };

    /// Compares the block with what was expected, then expects the block that follows it.
    Report observe(const SampleBlock &block) {
        Report report;
        if (_seen) {
            if (block.channel != _channel || block.sampleRate != _sampleRate) {
                report.status = Status::FormatChanged;
            } else if (block.startIndex == _expected) {
                report.status = Status::Contiguous;
            } else if (block.startIndex > _expected) {
                report.status = Status::Gap;
                report.lost = block.startIndex - _expected;
            } else {
                report.status = Status::Backwards;
            }
        }
        _seen = true;
        _channel = block.channel;
        _sampleRate = block.sampleRate;
        _expected = block.endIndex();
        return report;
    }

    void reset() { _seen = false; }

    [[nodiscard]] static const char *name(const Status status) {
        switch (status) {
            case Status::First:         return "first";
            case Status::Contiguous:    return "contiguous";
            case Status::Gap:           return "gap";
            case Status::Backwards:     return "backwards";
            case Status::FormatChanged: return "format changed";
        }
        return "?";
    }

private:
    bool _seen = false;
    uint32_t _channel = 0;
    double _sampleRate = 0.0;
    uint64_t _expected = 0;   // start index of the next contiguous block
};

#endif //FEROXILLS_CONTINUITYTRACKER_H