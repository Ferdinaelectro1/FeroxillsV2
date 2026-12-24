//
// Created by ferdinand on 12/24/26.
//

#ifndef FEROXILLS_CHANNELBUFFER_H
#define FEROXILLS_CHANNELBUFFER_H

#include <cstdint>
#include "ContinuityTracker.h"
#include "FBuffer.h"
#include "FConstantes.h"
#include "SampleBlock.h"

/**
 * The samples of ONE channel, plus what is needed to keep them trustworthy.
 *
 * Guarantee: everything stored is a contiguous piece of the signal, at one sample rate.
 * When a block does not continue the previous one (samples lost, stream restarted, other
 * sample rate), the old content is dropped and the buffer restarts with the new block,
 * instead of silently gluing two unrelated pieces together.
 * The ring's sequence numbers keep counting across a restart, so readers that remember a
 * position can tell that it is gone.
 */
class ChannelBuffer {
public:
    using Ring = FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE>;

    enum class Outcome {
        Appended,              // the block continued the stream
        RestartedAfterGap,     // samples were lost: old content dropped
        RestartedAfterRewind,  // the stream went back (repeat or restart): old content dropped
        RestartedNewFormat,    // other sample rate: old content dropped
        Rejected               // not for this channel, or an invalid block: nothing changed
    };

    struct Result {
        Outcome  outcome = Outcome::Appended;
        uint64_t lostSamples = 0;   // only for RestartedAfterGap
    };

    explicit ChannelBuffer(const uint32_t channel = 0) : _channel(channel) {}

    Result append(const SampleBlock &block) {
        if (block.channel != _channel || !block.isValid()) return {Outcome::Rejected, 0};

        const auto report = _tracker.observe(block);
        Result result;
        result.lostSamples = report.lost;
        switch (report.status) {
            case ContinuityTracker::Status::First:
            case ContinuityTracker::Status::Contiguous:
                result.outcome = Outcome::Appended;
                break;
            case ContinuityTracker::Status::Gap:
                result.outcome = Outcome::RestartedAfterGap;
                _ring.clear();
                break;
            case ContinuityTracker::Status::Backwards:
                result.outcome = Outcome::RestartedAfterRewind;
                _ring.clear();
                break;
            case ContinuityTracker::Status::FormatChanged:
                result.outcome = Outcome::RestartedNewFormat;
                _ring.clear();
                break;
        }
        _ring.setSampleRate(block.sampleRate);
        _ring.pushBlock(block.samples.data(), block.samples.size());
        return result;
    }

    /// Forget the content, the sample rate and what was expected: used when the source changes.
    void clear() {
        _ring.clear();
        _ring.setSampleRate(0.0);
        _tracker.reset();
    }

    [[nodiscard]] uint32_t channel() const { return _channel; }
    Ring &ring() { return _ring; }
    [[nodiscard]] const Ring &ring() const { return _ring; }

private:
    uint32_t _channel;
    Ring _ring;
    ContinuityTracker _tracker;
};

#endif //FEROXILLS_CHANNELBUFFER_H