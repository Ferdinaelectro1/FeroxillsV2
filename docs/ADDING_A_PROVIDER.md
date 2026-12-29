# Adding a new provider

Follow this checklist when adding a new acquisition provider. Reference implementation: `SerialProvider` (`src/io/SerialProvider.*`).

1) Settings
- [ ] Create `XxxSettings : public ProviderSettings`, `Q_OBJECT`.
- [ ] Add a `Q_PROPERTY` for every user-configurable field (READ/WRITE/NOTIFY).
- [ ] Each setter must emit its own `xChanged()` signal and `anyFieldChanged()`.
- [ ] Hardware-fixed characteristics (non-configurable) should remain private, without `Q_PROPERTY`.
- [ ] Implement `ProviderSettings::clone()` to return a heap-allocated copy of the concrete settings (field-by-field).

2) Provider implementation
- [ ] Create `XxxProvider : public ISampleProvider`, `Q_OBJECT`.
- [ ] Implement `doStartAcquisition(const ProviderSettings*)`, `doModifyAcquisitionSettings(const ProviderSettings*)`, `doStopAcquisition()`.
- [ ] In `doStartAcquisition` / `doModifyAcquisitionSettings`, `dynamic_cast` the incoming `ProviderSettings*` to `XxxSettings*` and `qWarning()` + return on failure.
- [ ] Store an owned `std::unique_ptr<const XxxSettings>` inside the provider for settings used by async handlers.
- [ ] Do not access `_settings` in the provider constructor — the settings object is supplied at start time.
- [ ] Any async handlers (e.g., readyRead) must be connected once (constructor) and must check `m_settings` is non-null inside the handler before using.

3) Samples: emit `SampleBlock`s (`src/core/SampleBlock.h`)
- [ ] Emit `samplesAvailable(SampleBlockPtr)`; build each block with `std::make_shared<SampleBlock>()`.
- [ ] `sampleRate` must be the **true** rate in Hz, and the data must arrive at that rate: the
      display time base, the time/div limits and every stage rely on it. A source that produces
      more or less data than it declares will look wrong (or frozen) in roll mode.
- [ ] `startIndex` is the index of the first sample of the block on the source's timeline, counted
      per channel. Consecutive blocks must be contiguous: `next.startIndex == previous.endIndex()`.
      A gap is detected and the display buffer restarts.
- [ ] Set `channel` (0 = CH1). One block carries one channel only.
- [ ] Never modify a block after emitting it.

4) Factory
- [ ] Add creation logic to `ProviderFactory::createProvider` (and `getDefaultProviderSettings`) in `src/io/Factory.h`.

5) ProviderType enum and QML
- [ ] If adding a new provider type, add an entry to `ProviderType::Type` (see `src/io/ProviderType.h`).
- [ ] Ensure the QML registration in `main.cpp` still covers the type via `qmlRegisterUncreatableType`.

6) QML panel
- [ ] Create `XxxRightPanel.qml` mirroring the style of existing panels. Bind fields to `backend.sourceController.currentProviderSettings.<field>`.
- [ ] Add the panel to the `Loader` switch in `qml/FerroRightPannel.qml`.

7) Verification
- [ ] The provider compiles and instantiates without requiring changes to `ProviderSourceController` or `Backend` beyond the factory switch.
- [ ] With the new source, the time base is right: a signal of known frequency shows the expected number of periods for the chosen time/div.
- [ ] Manual test: switch to the new provider via the UI and verify samples appear and settings are applied.
