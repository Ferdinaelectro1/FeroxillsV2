# Architecture

This document explains how Feroxills is structured and **why**. It describes the code as it is
today; the last section lists what is known to be unfinished.

## Runtime flow

```
 provider thread                         GUI thread
┌──────────────────┐  samplesAvailable  ┌────────────────────────────────────────────────┐
│ SoftwareProvider │  (SampleBlockPtr,  │ ProviderSourceController                        │
│ SerialProvider   │──queued signal───► │   └► Backend::dataAvailable                     │
└──────────────────┘                    │        └► ChannelHub ── one ChannelPipeline     │
                                        │                         per channel:            │
                                        │            1. ContinuityTracker (raw stream)    │
                                        │            2. ProcessingChain   (stages)        │
                                        │            3. ChannelBuffer     (ring buffer)   │
                                        │                                                 │
                                        │ every 50 ms: Backend::onTimeOut                 │
                                        │   DisplayContext ► IDisplayMode                 │
                                        │       (Auto | Continu | Trigger)                │
                                        │     ├► ScaleSuggestion ► FSettings (time/div…)  │
                                        │     └► displaySamplesReady(window, viewStart,   │
                                        │                            screenSamples)       │
                                        │            ► FViewModel ► QML                   │
                                        └────────────────────────────────────────────────┘
```

## The data contract: `SampleBlock` (`src/core/SampleBlock.h`)

Every sample travels inside a `SampleBlock`: a run of consecutive samples of **one channel**.

| Field | Meaning |
|---|---|
| `channel` | 0 = CH1, 1 = CH2, … |
| `sampleRate` | samples per second (Hz) |
| `startIndex` | absolute index, on the source's timeline, of `samples[0]` |
| `samples` | the values, in volts |

- The time of a sample is `index / sampleRate`. This stays true after any stage (a decimation
  divides the rate **and** renumbers the indices on the same timeline).
- Blocks are passed as `std::shared_ptr<const SampleBlock>` (`SampleBlockPtr`): shared by all
  readers, never modified. A stage builds a new block instead of editing its input.
- `SampleBlock` is plain C++ with no Qt, so it can be handed to other languages.

## Invariants (what you can rely on)

1. **A `ChannelBuffer` is contiguous.** When a block does not continue the stream (samples lost,
   stream going back, other sample rate), the old content is dropped and the buffer restarts.
   Readers never see two unrelated pieces glued together.
2. **Sequence numbers are the buffer's own coordinates.** The ring buffer numbers every sample it
   receives 0, 1, 2, … and these numbers never go back, not even after `clear()`.
   They are **not** the `startIndex` of the blocks (the source's timeline); the two only coincide
   for an unprocessed, gap-free stream.
3. **The buffer only stores; readers keep their own position.** There is no read pointer.
   `getRecentWindows(n)` reads the latest samples, `tryRead(from, n, out)` reads an exact range
   if all of it is still stored. Reading never changes what another reader sees.
4. **Display convention.** A mode fills a window of `MAX_WINDOWS_SIZE` samples and tells where the
   screen starts in it (`viewStart`). The screen shows `screenSamples` samples from there, where
   `screenSamples = TimeBase::samplesPerScreen(timeDiv, sampleRate)` is computed **once**, in
   `Backend`. `FViewModel` only draws that slice.
5. **The time/div range depends on the source.** `TimeBase::horizontalScaleLimits(sampleRate)`
   gives the usable range; `Backend` pushes it to `FSettings::setTimeDivLimits`, which re-clamps
   the current time/div.

## Display modes (`src/core/display`)

Plain C++ classes implementing `IDisplayMode`: no `QObject`, no signals, no singletons. Everything
comes in through arguments; what a mode wants to change goes out through its return value
(`ScaleSuggestion`), which `Backend` applies.

- **Auto** — looks for a rising edge at mid-level in the last 2000 samples, builds a window that
  starts on it, and suggests time/div and volt/div once per mode instance. With no edge it falls
  back to a roll display.
- **Continu (roll)** — the most recent samples, newest on the right edge. The scrolling speed is
  real time: it follows the source, so it is only readable at slow time bases.
- **Trigger** — the trigger sample sits in the middle of the window, with the real signal before
  it, and `viewStart` centers the screen on it at any zoom. Single shot freezes the frame (copied
  in the mode) and any change of configuration re-arms it. The configuration (`TriggerConfig`) is
  owned by `DisplayContext` and survives mode switches.

`DisplayContext` is the QML-facing adapter: it builds the modes, remembers the trigger
configuration and tells QML when to open the trigger popups. `DisplayModeEnum` only carries the
enum to QML (registered as `FDisplayMode`).

## Processing stages (`src/core/processing`)

A stage turns a block into a block (`IProcessingStage::process`), returns `nullptr` when it has
nothing to pass on yet, and `reset()`s when the stream is interrupted. Available stages:
`MovingAverageStage`, `DecimateStage`, and `RustStage` (an adapter to a stage written in Rust).
Each channel has its own `ProcessingChain`, otherwise interleaved channels would reset every stage
that has a memory. Stages are configured in `Backend::setupStages` (none yet). See
`ADDING_A_STAGE.md`.

### The Rust boundary (`rust/feroxills_dsp`)

Rust is reached through a C interface (`include/feroxills_dsp.h`): only pointers, lengths, numbers
and an opaque handle cross it. The rules are written at the top of the header; in short:
Rust creates and frees its objects, buffers belong to the caller, no panic crosses the boundary,
and a failed call changes nothing. The C names carry **no types**, so the linker cannot check a
signature: keep `feroxills_dsp.h` and `lib.rs` in sync by hand, bump `FX_ABI_VERSION` when the
interface changes, and rely on the tests that compare Rust and C++ output. The Rust build is
optional (`FEROXILLS_WITH_RUST`, on by default when `cargo` is found).

## Providers (`src/io`)

Contract (`ISampleProvider`): public slots `startAcquisition`, `modifyAcquisitionSettings`,
`stopAcquisition` forward to private virtual `doXxx` methods; signals `samplesAvailable(SampleBlockPtr)`
and `providerStopped(ProviderState)`. `ProviderSettings` is an abstract `QObject`-based settings
container with `clone()` (needed to move settings across threads).

`ProviderSourceController` holds the current provider and settings, moves providers to a dedicated
`QThread`, and re-emits `samplesAvailable` to `Backend`. Never call provider methods directly from
the GUI thread: queue them with `QMetaObject::invokeMethod`.

- **SoftwareProvider** — generates samples **in real time**: at each tick it produces as many
  samples as `elapsed time × sample rate` requires, so the data rate always equals the declared
  sample rate (`intervalMs` only sets how often blocks are delivered).
- **SerialProvider** — one byte = one 8-bit sample, no framing, one channel. The sample rate is
  provisional (`baudRate / 10`).

## Threading

Providers run on their own thread. Everything after `samplesAvailable` runs on the **GUI thread**:
the pipelines (including the processing stages), the display timer, the modes and the view-model.
The mutex in `FRingBuf` is kept for a possible future multi-threaded reader but today nothing
accesses a buffer from two threads. A heavy stage (long FIR, FFT) would therefore block the UI.

## Settings

`FSettings` is an application-scoped singleton exposed to QML and persisted with `QSettings`.
Display modes, stages and buffers do not use it; only the application layer (`Backend`,
`DisplayContext`, `FViewModel`, `main.cpp`) does.

## Logging

A custom message handler (`src/core/debug`) is installed in `main.cpp` with `qInstallMessageHandler`.

## Build and tests

- Qt 6.5 or newer; C++17.
- One executable per test class (QtTest gives each its own `main()`); all are registered with
  CTest: `ctest --test-dir build --output-on-failure`.
- Test code that needs other `.cpp` files lists them in `feroxills_add_test(...)`. A mode test that
  does not list `FSettings.cpp` also proves, at link time, that the mode does not depend on it.

## Known limitations (backlog)

- `ProviderSourceController`: a change request is silently ignored while a stop is in progress;
  the logic would be clearer as an explicit state machine.
- Serial protocol: no framing or channel number, so no resynchronisation and no second channel.
- Processing runs on the GUI thread (see Threading).
- `Backend` still orchestrates providers, timer, settings glue and scales.
- `src/core` still depends on Qt containers and `QMutex`, and contains `FSettings`.
- Stages and the displayed channel cannot be chosen from the UI yet; only one trace is drawn.
