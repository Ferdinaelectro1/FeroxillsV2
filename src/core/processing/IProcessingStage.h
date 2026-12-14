//
// Created by ferdinand on 12/13/26.
//

#ifndef FEROXILLS_IPROCESSINGSTAGE_H
#define FEROXILLS_IPROCESSINGSTAGE_H

#include "../SampleBlock.h"

/**
 * One step of the signal pipeline: takes a block of one channel, gives one back.
 * Used for time-domain transformations (filter, gain, decimation...).
 */
class IProcessingStage {
public:
    virtual ~IProcessingStage() = default;

    /// Transforms one block.
    /// Returns the block to pass on, or nullptr when there is nothing to pass on yet
    /// A stage that changes nothing may return its input as is, without copying.
    /// It must never modify `in`: blocks are shared and immutable, build a new one instead.
    [[nodiscard]] virtual SampleBlockPtr process(SampleBlockPtr in) = 0;

    /// Forget everything learned from previous blocks (filter memory, partial groups...).
    /// Called when the stream is interrupted (lost samples, source change).
    virtual void reset() {}
};

#endif //FEROXILLS_IPROCESSINGSTAGE_H