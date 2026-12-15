//
// Created by ferdinand on 12/15/26.
//

#ifndef FEROXILLS_RUSTSTAGE_H
#define FEROXILLS_RUSTSTAGE_H

#include <memory>
#include <utility>
#include <vector>
#include "IProcessingStage.h"
#include "feroxills_dsp.h"

/**
 * Adapter between IProcessingStage and a stage living in the Rust library.
 *
 * - It OWNS the FxStage handle and releases it with fx_stage_free (RAII).
 * - It converts a SampleBlock into pointers + lengths for the call, and the result back
 *   into a new SampleBlock. Nothing else in the application knows Rust is involved.
 * - Plain C++ (no Qt): errors are reported through lastError(), not logged here.
 *
 * It assumes the stage never outputs more samples than it receives (true for filters
 * and decimators); a stage that could would report FX_ERR_CAPACITY.
 */
class RustStage final : public IProcessingStage {
public:
    /// Takes ownership of `handle` (may be null if the library failed to create it).
    explicit RustStage(FxStage *handle) : _stage(handle) {}
    ~RustStage() override { fx_stage_free(_stage); }

    RustStage(const RustStage &) = delete;
    RustStage &operator=(const RustStage &) = delete;

    SampleBlockPtr process(SampleBlockPtr in) override {
        if (!in || in->samples.empty()) return nullptr;
        if (!_stage) { _lastError = FX_ERR_NULL; return nullptr; }

        const FxBlockMeta inMeta{in->channel, in->sampleRate, in->startIndex};
        std::vector<double> out(in->samples.size());
        FxBlockMeta outMeta{};
        size_t outLen = 0;

        _lastError = fx_stage_process(_stage, &inMeta, in->samples.data(), in->samples.size(),
                                      out.data(), out.size(), &outMeta, &outLen);
        if (_lastError != FX_OK || outLen == 0) return nullptr;

        auto block = std::make_shared<SampleBlock>();
        block->channel = outMeta.channel;
        block->sampleRate = outMeta.sample_rate;
        block->startIndex = outMeta.start_index;
        out.resize(outLen);
        block->samples = std::move(out);
        return block;
    }

    void reset() override { fx_stage_reset(_stage); }

    /// FX_OK, or the error code of the last call to process().
    [[nodiscard]] int lastError() const { return _lastError; }

private:
    FxStage *_stage;
    int _lastError = FX_OK;
};

/// Moving average implemented in Rust. Returns nullptr if the library is not usable.
inline std::unique_ptr<IProcessingStage> makeRustMovingAverage(const size_t window) {
    if (fx_abi_version() != FX_ABI_VERSION) return nullptr;   // header and library out of sync
    FxStage *handle = fx_moving_average_new(window);
    if (!handle) return nullptr;
    return std::make_unique<RustStage>(handle);
}

#endif //FEROXILLS_RUSTSTAGE_H