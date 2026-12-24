//
// Created by ferdinand on 12/24/26.
//

#ifndef FEROXILLS_CHANNELHUB_H
#define FEROXILLS_CHANNELHUB_H

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include "ChannelPipeline.h"

/// The pipelines of all channels, created on demand, and the routing of blocks to them.
class ChannelHub {
public:
    /// Called once for every new pipeline, to give it its own processing stages.
    using StageSetup = std::function<void(ProcessingChain &chain, uint32_t channel)>;

    explicit ChannelHub(StageSetup setup = {}) : _setup(std::move(setup)) {}

    /// The pipeline of a channel; it is created (and its stages set up) on first use.
    ChannelPipeline &pipeline(const uint32_t channel) {
        auto it = _pipelines.find(channel);
        if (it == _pipelines.end()) {
            auto created = std::make_unique<ChannelPipeline>(channel);
            if (_setup) _setup(created->chain(), channel);
            it = _pipelines.emplace(channel, std::move(created)).first;
        }
        return *it->second;
    }

    [[nodiscard]] bool has(const uint32_t channel) const { return _pipelines.count(channel) > 0; }

    /// Channels seen so far, in increasing order.
    [[nodiscard]] std::vector<uint32_t> channels() const {
        std::vector<uint32_t> list;
        for (const auto &entry : _pipelines) list.push_back(entry.first);
        return list;
    }

    /// Routes a block to the pipeline of its channel. An invalid block creates nothing.
    ChannelPipeline::Result push(const SampleBlockPtr &block) {
        if (!block || !block->isValid()) {
            ChannelPipeline::Result result;
            result.rejected = true;
            return result;
        }
        return pipeline(block->channel).push(block);
    }

    void resetAll() {
        for (auto &entry : _pipelines) entry.second->reset();
    }

private:
    StageSetup _setup;
    // unique_ptr: a pipeline holds a mutex and a large array, it must never move.
    std::map<uint32_t, std::unique_ptr<ChannelPipeline>> _pipelines;
};

#endif //FEROXILLS_CHANNELHUB_H