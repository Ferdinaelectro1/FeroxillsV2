//
// Created by ferdinand on 12/14/26.
//

#ifndef FEROXILLS_PROCESSINGCHAIN_H
#define FEROXILLS_PROCESSINGCHAIN_H

#include <memory>
#include <vector>
#include "IProcessingStage.h"

/// Runs stages one after the other. Single-threaded: call it from one thread only.
class ProcessingChain {
public:
    void append(std::unique_ptr<IProcessingStage> stage) {
        _stages.push_back(std::move(stage));
    }

    /// Returns the block that comes out of the last stage,
    /// or nullptr when some stage had nothing to pass on yet.
    [[nodiscard]] SampleBlockPtr process(SampleBlockPtr block) {
        for (auto &stage : _stages) {
            if (!block) return nullptr;
            block = stage->process(std::move(block));
        }
        return block;   // an empty chain returns the very same block
    }

    void reset() {
        for (auto &stage : _stages) stage->reset();
    }

    [[nodiscard]] size_t size() const { return _stages.size(); }

private:
    std::vector<std::unique_ptr<IProcessingStage>> _stages;
};

#endif //FEROXILLS_PROCESSINGCHAIN_H