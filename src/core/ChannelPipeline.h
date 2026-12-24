//
// Created by ferdinand on 12/24/26.
//

#ifndef FEROXILLS_CHANNELPIPELINE_H
#define FEROXILLS_CHANNELPIPELINE_H

#include <cstdint>
#include "ChannelBuffer.h"
#include "ContinuityTracker.h"
#include "SampleBlock.h"
#include "processing/ProcessingChain.h"

/// Everything that belongs to ONE channel between the provider and the display:
/// the continuity of its raw stream, its processing stages, and the buffer of the
/// processed samples. Nothing here is shared with another channel.
class ChannelPipeline {
public:
    struct Result {
        bool rejected = false;            // not for this channel, or an invalid block
        ContinuityTracker::Report raw;    // continuity of the raw stream
        SampleBlockPtr processed;         // what came out of the stages (null: nothing yet)
        ChannelBuffer::Result buffer;     // what the buffer did with it (only if processed)
    };

    explicit ChannelPipeline(const uint32_t channel) : _channel(channel), _buffer(channel) {}

    Result push(const SampleBlockPtr &block) {
        Result result;
        if (!block || !block->isValid() || block->channel != _channel) {
            result.rejected = true;
            return result;
        }
        // Continuity of the RAW stream: if samples were lost, the stages must forget their memory.
        result.raw = _rawContinuity.observe(*block);
        if (result.raw.status != ContinuityTracker::Status::First &&
            result.raw.status != ContinuityTracker::Status::Contiguous) {
            _chain.reset();
        }

        const SampleBlockPtr processed = _chain.process(block);
        if (!processed || processed->samples.empty()) return result;   // a stage needs more input first

        result.processed = processed;
        result.buffer = _buffer.append(*processed);   // keeps the buffer contiguous
        return result;
    }

    /// The source changed: forget content, sample rate, expectations and the memory of the stages.
    void reset() {
        _buffer.clear();
        _rawContinuity.reset();
        _chain.reset();
    }

    [[nodiscard]] uint32_t channel() const { return _channel; }
    ProcessingChain &chain() { return _chain; }
    ChannelBuffer &buffer() { return _buffer; }
    [[nodiscard]] const ChannelBuffer &buffer() const { return _buffer; }

private:
    uint32_t _channel;
    ChannelBuffer _buffer;
    ContinuityTracker _rawContinuity;
    ProcessingChain _chain;
};

#endif //FEROXILLS_CHANNELPIPELINE_H