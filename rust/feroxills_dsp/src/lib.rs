//! Feroxills DSP: signal-processing stages written in Rust, exposed through a C ABI.
//!
//! The rules that make this boundary safe:
//! - A `FxStage` is created by Rust and released by Rust (`fx_stage_free`).
//! - Sample buffers belong to the caller; Rust only borrows them during a call.
//! - No panic crosses the boundary: every entry point catches it and returns an error code.
//! - A failed call leaves the stage untouched, so the caller may retry.

use std::panic::{catch_unwind, AssertUnwindSafe};
use std::slice;

pub const FX_ABI_VERSION: u32 = 1;
pub const FX_OK: i32 = 0;
pub const FX_ERR_NULL: i32 = -1;
pub const FX_ERR_CAPACITY: i32 = -2;
pub const FX_ERR_PANIC: i32 = -3;

/// Same layout as the C struct `FxBlockMeta`.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct FxBlockMeta {
    pub channel: u32,
    pub sample_rate: f64,
    pub start_index: u64,
}

/// What a stage produced for one block.
pub struct Output {
    pub meta: FxBlockMeta,
    pub len: usize,
}

/// A processing stage. Pure Rust: it knows nothing about C.
pub trait Stage {
    /// Writes the produced samples at the start of `out` and returns them described by an
    /// `Output`, or `None` when there is nothing to pass on yet.
    /// On `Err` the stage must be left exactly as it was.
    fn process(&mut self, meta: &FxBlockMeta, input: &[f64], out: &mut [f64]) -> Result<Option<Output>, i32>;
    fn reset(&mut self);
}

/// Causal moving average: y[n] = mean(x[n-W+1] .. x[n]). Mirrors the C++ MovingAverageStage.
pub struct MovingAverage {
    window: usize,
    history: Vec<f64>, // the last window-1 samples of the previous blocks
    expected_start: Option<u64>,
    channel: u32,
    sample_rate: f64,
}

impl MovingAverage {
    pub fn new(window: usize) -> Self {
        MovingAverage {
            window: window.max(1),
            history: Vec::new(),
            expected_start: None,
            channel: 0,
            sample_rate: 0.0,
        }
    }
}

impl Stage for MovingAverage {
    fn process(&mut self, meta: &FxBlockMeta, input: &[f64], out: &mut [f64]) -> Result<Option<Output>, i32> {
        if input.is_empty() {
            return Ok(None);
        }

        // Is this block the continuation of the stream? If not, the history is worthless.
        let restart = match self.expected_start {
            Some(expected) => {
                meta.start_index != expected
                    || meta.channel != self.channel
                    || meta.sample_rate != self.sample_rate
            }
            None => false,
        };
        let h = if restart { 0 } else { self.history.len() };
        let total = h + input.len();
        let w = self.window;
        let n_out = if total >= w { total - (w - 1) } else { 0 };

        // Check the capacity BEFORE touching any state: a failed call must change nothing.
        if out.len() < n_out {
            return Err(FX_ERR_CAPACITY);
        }

        if restart {
            self.history.clear();
        }
        // c = history followed by the new samples
        let mut c = Vec::with_capacity(total);
        c.extend_from_slice(&self.history);
        c.extend_from_slice(input);

        self.channel = meta.channel;
        self.sample_rate = meta.sample_rate;
        self.expected_start = Some(meta.start_index + input.len() as u64);

        let mut result = None;
        if n_out > 0 {
            for p in (w - 1)..total {
                let mut sum = 0.0;
                for k in (p + 1 - w)..=p {
                    sum += c[k]; // always the same order, so results are reproducible
                }
                out[p - (w - 1)] = sum / (w as f64);
            }
            result = Some(Output {
                meta: FxBlockMeta {
                    channel: meta.channel,
                    sample_rate: meta.sample_rate,
                    start_index: meta.start_index + (w - 1 - h) as u64,
                },
                len: n_out,
            });
        }

        // Keep the last w-1 samples for the next block.
        let keep = total.min(w - 1);
        self.history.clear();
        self.history.extend_from_slice(&c[total - keep..]);
        Ok(result)
    }

    fn reset(&mut self) {
        self.history.clear();
        self.expected_start = None;
    }
}

// ---------------------------------------------------------------------------------------
// C ABI
// ---------------------------------------------------------------------------------------

/// Opaque handle seen from C as `FxStage`. One handle type for every kind of stage:
/// only the constructors differ.
pub struct FxStage(Box<dyn Stage>);

#[no_mangle]
pub extern "C" fn fx_abi_version() -> u32 {
    FX_ABI_VERSION
}

#[no_mangle]
pub extern "C" fn fx_moving_average_new(window: usize) -> *mut FxStage {
    catch_unwind(|| Box::into_raw(Box::new(FxStage(Box::new(MovingAverage::new(window))))))
        .unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// `stage` must be null, or a pointer returned by a `fx_*_new` function and not freed yet.
#[no_mangle]
pub unsafe extern "C" fn fx_stage_free(stage: *mut FxStage) {
    if !stage.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| drop(Box::from_raw(stage))));
    }
}

/// # Safety
/// `stage` must be null, or a valid pointer returned by a `fx_*_new` function.
#[no_mangle]
pub unsafe extern "C" fn fx_stage_reset(stage: *mut FxStage) {
    if !stage.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| (*stage).0.reset()));
    }
}

/// # Safety
/// - `stage` must be a valid pointer returned by a `fx_*_new` function.
/// - `in_meta`, `out_meta` and `out_len` must be valid.
/// - `input` must be valid for reading `in_len` doubles and `out` valid for writing
///   `out_capacity` doubles (either may be null when its length is 0).
/// - `input` and `out` must not overlap.
#[no_mangle]
pub unsafe extern "C" fn fx_stage_process(
    stage: *mut FxStage,
    in_meta: *const FxBlockMeta,
    input: *const f64,
    in_len: usize,
    out: *mut f64,
    out_capacity: usize,
    out_meta: *mut FxBlockMeta,
    out_len: *mut usize,
) -> i32 {
    if out_len.is_null() {
        return FX_ERR_NULL;
    }
    *out_len = 0;
    if stage.is_null()
        || in_meta.is_null()
        || out_meta.is_null()
        || (input.is_null() && in_len > 0)
        || (out.is_null() && out_capacity > 0)
    {
        return FX_ERR_NULL;
    }

    let result = catch_unwind(AssertUnwindSafe(|| {
        let stage = &mut *stage;
        let meta = &*in_meta;
        // from_raw_parts must never see a null pointer, even for an empty slice.
        let input: &[f64] = if in_len == 0 { &[] } else { slice::from_raw_parts(input, in_len) };
        let out: &mut [f64] = if out_capacity == 0 { &mut [] } else { slice::from_raw_parts_mut(out, out_capacity) };
        stage.0.process(meta, input, out)
    }));

    match result {
        Ok(Ok(Some(o))) => {
            *out_meta = o.meta;
            *out_len = o.len;
            FX_OK
        }
        Ok(Ok(None)) => FX_OK,
        Ok(Err(code)) => code,
        Err(_) => FX_ERR_PANIC,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn meta(start: u64) -> FxBlockMeta {
        FxBlockMeta { channel: 0, sample_rate: 1000.0, start_index: start }
    }

    #[test]
    fn follows_the_worked_example() {
        // window 3, blocks of 2: nothing, then [4, 6] at index 2, then [8, 10] at index 4
        let mut ma = MovingAverage::new(3);
        let mut out = [0.0; 2];

        assert!(ma.process(&meta(0), &[2.0, 4.0], &mut out).unwrap().is_none());

        let o = ma.process(&meta(2), &[6.0, 8.0], &mut out).unwrap().unwrap();
        assert_eq!((o.meta.start_index, o.len, out), (2, 2, [4.0, 6.0]));

        let o = ma.process(&meta(4), &[10.0, 12.0], &mut out).unwrap().unwrap();
        assert_eq!((o.meta.start_index, o.len, out), (4, 2, [8.0, 10.0]));
    }

    #[test]
    fn a_capacity_error_changes_nothing() {
        let mut ma = MovingAverage::new(1);
        let mut small: [f64; 0] = [];
        assert_eq!(ma.process(&meta(0), &[1.0, 2.0], &mut small).err(), Some(FX_ERR_CAPACITY));

        let mut out = [0.0; 2];
        let o = ma.process(&meta(0), &[1.0, 2.0], &mut out).unwrap().unwrap();
        assert_eq!((o.meta.start_index, o.len, out), (0, 2, [1.0, 2.0]));
    }
}