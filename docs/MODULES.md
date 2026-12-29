# Modules and key files

Where to look when changing something.

## Data path — `src/core`
- `SampleBlock.h` — the data contract (channel, sample rate, start index, samples); `SampleBlockPtr`.
- `ContinuityTracker.h` — does this block continue the previous one? (gap, backwards, format change)
- `FBuffer.*` — `FRingBuf`: ring buffer with sequence numbers, `getRecentWindows`, `tryRead`.
- `ChannelBuffer.h` — the buffer of one channel; keeps its content contiguous.
- `ChannelPipeline.h` — one channel: raw continuity → processing chain → channel buffer.
- `ChannelHub.h` — the pipelines of all channels, created on demand, routing by channel.
- `TimeBase.h` — samples per screen and time/div limits as functions of the sample rate.
- `ScaleSuggestion.h`, `TriggerConfig.h` — small data types exchanged with the display modes.
- `FConstantes.h` — scale tables and buffer/window sizes.
- `analyser/SamplesAnalyser.*` — stateless helpers: min/max voltage, rising edges, period, adapted scales.

## Display modes — `src/core/display`
- `IDisplayMode.h` — interface (`processDisplaySamples`, `viewStart`).
- `Auto.*`, `Continu.*` (roll), `Trigger.*` — the three modes.

## Processing stages — `src/core/processing`
- `IProcessingStage.h`, `ProcessingChain.h` — the interface and the chain.
- `MovingAverageStage.h`, `DecimateStage.h` — C++ stages.
- `RustStage.h` — adapter to stages implemented in Rust.

## Rust — `rust/feroxills_dsp`
- `src/lib.rs` — stages and the C ABI; `include/feroxills_dsp.h` — the C interface (hand-written).
- Built by CMake when `FEROXILLS_WITH_RUST` is on (default: on if `cargo` is found).
  `Cargo.lock` is version 4: it needs cargo 1.78 or newer.

## Providers — `src/io`
- `ISampleProvider.h`, `ProviderSettings.h`, `ProviderType.h`, `Factory.h` — interface, settings, type enum, factory.
- `ProviderSourceController.*` — creates/switches providers, threading, settings propagation.
- `SoftwareProvider.*` — real-time signal generator. `SerialProvider.*` — UART provider (`QSerialPort`).
- `SerialPortUtils.h` — serial port helpers exposed to QML.

## Application layer
- `src/Backend.*` — owns the hub, the display timer and the glue between pipelines, display and settings.
- `src/ui/DisplayContext.h` — builds the modes, holds the trigger configuration, QML-facing.
- `src/ui/DisplayModeEnum.h` — the mode identifiers, registered to QML as `FDisplayMode`.
- `src/ui/FViewModel.*` — turns a slice of the window into points for QML.
- `src/core/FSettings.*` — settings singleton (persisted, exposed to QML; owns the time/div limits).
- `src/core/debug/*` — message handler. `src/main.cpp` — QML registration and start-up.

## QML — `qml`
- `Main.qml`, `FerroGridPannel.qml`, `FerroHeaderPannel.qml`, `FerroFooterPannel.qml`, `FerroMenuBar.qml`.
- `FerroRightPannel.qml` — right panel; loads the provider panels (`SoftwareRightPanel.qml`,
  `SerialRightPanel.qml`) and opens the trigger popups.
- `components/` — shared widgets.

## Tests — `test`
- `test/core/*` — data path, buffers, modes, stages, hub, analyser, Rust boundary.
- `test/ui/FViewModelTest.cpp`, `test/FSettingsTest.cpp`.
- `CMakeLists.txt` — `feroxills_add_test(...)` registers one executable per test class.
