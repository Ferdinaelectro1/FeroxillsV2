//
// Created by ferdinand on 12/15/26.
//

#ifndef FEROXILLS_DSP_H
#define FEROXILLS_DSP_H

/*
 * C interface of the Feroxills DSP library (written in Rust).
 *
 * Ownership rules:
 *  - An FxStage is created by a fx_*_new function and MUST be released with
 *    fx_stage_free. Never call free()/delete on it.
 *  - Sample buffers belong to the caller. The library only borrows them during a
 *    call and keeps no pointer to them afterwards.
 *  - `in` and `out` must not overlap.
 *  - An FxStage is not thread-safe: use it from one thread at a time.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bump it whenever this interface changes; compare with fx_abi_version() at start-up. */
#define FX_ABI_VERSION 1u

#define FX_OK            0
#define FX_ERR_NULL     (-1)   /* a required pointer was null                      */
#define FX_ERR_CAPACITY (-2)   /* `out` is too small; the stage was left untouched   */
#define FX_ERR_PANIC    (-3)   /* internal error; the stage should be discarded      */

typedef struct FxStage FxStage;   /* opaque */

/* Same layout as SampleBlock's metadata. */
typedef struct FxBlockMeta {
    uint32_t channel;
    double   sample_rate;   /* Hz */
    uint64_t start_index;   /* absolute index of the first sample of the block */
} FxBlockMeta;

uint32_t fx_abi_version(void);

/* Causal moving average over `window` samples (same behaviour as MovingAverageStage). */
FxStage *fx_moving_average_new(size_t window);

void fx_stage_free(FxStage *stage);   /* accepts NULL */
void fx_stage_reset(FxStage *stage);

/*
 * Processes one block.
 *  - on FX_OK, *out_len is the number of samples written at the start of `out`;
 *    0 means "nothing to pass on yet". When it is > 0, *out_meta describes the output block.
 *  - a stage never writes more than out_capacity samples. The moving average never
 *    outputs more samples than it receives, so out_capacity = in_len is always enough.
 *  - any error leaves the stage unchanged and sets *out_len to 0.
 */
int32_t fx_stage_process(FxStage *stage,
                         const FxBlockMeta *in_meta, const double *in, size_t in_len,
                         double *out, size_t out_capacity,
                         FxBlockMeta *out_meta, size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* FEROXILLS_DSP_H */