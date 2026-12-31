# Roadmap

[Project home](README.md) · [Architecture](docs/architecture/overview.md) · [Decisions](docs/decisions/README.md) · [Test strategy](docs/testing/strategy.md)

**In development.** The [first release](docs/releases/v0.1.0.md) covers the ASIO driver alone. The [prototype results](docs/testing/strategy.md#evidence-from-the-separate-prototype) are our baseline. No release has shipped yet.

**v1.0.0 goal — multiclient audio.** Record guitar in Waveform through ASIO and hear it alongside a browser backing track on the same headphones. Keep MIDI running and the optional panel closed. Starting or stopping one application must leave the others playing.

## From ASIO to the community release

- [ ] **v0.1.0 — ASIO driver only.** Verify [Zadig setup](docs/installation.md#set-up-usb-with-zadig) and detection of existing libusbK installations. Build with [native Windows tools](docs/decisions/0011-native-windows-builds.md). In Waveform, verify 8 inputs and 8 outputs at 48 kHz with 96 samples per channel, [0x81 synchronization](docs/decisions/0003-implicit-feedback.md) and the existing safety margin. Record, monitor through an effect and replay without a service, MIDI bridge or panel.
- [ ] **v0.2.0 — Automatic MIDI.** Verify [port availability](docs/decisions/0006-plug-and-play.md) at boot, hot plug, resume and reconnect in a standard user session. Run DIN loopback during playback. Confirm that MIDI failure leaves ASIO running.
- [ ] **v0.3.0 — Optional panel and mixer.** Test meters, direct monitoring, independent headphone mixes, the 16 × 8 matrix, effects, presets and [safe gain restoration](docs/decisions/0007-mixer-ownership.md). Close the panel without interrupting audio or MIDI.
- [ ] **v0.4.0 — Hardware qualification.** Test analog routes, S/PDIF clock recovery and 44.1, 48, 88.2 and 96 kHz. Publish supported configurations, physical round-trip latency and sustained duplex results. Evaluate Windows endpoint and signing options early.
- [ ] **v0.5.0 — ASIO and MIDI community release.** Test on additional units. Verify [signing](docs/decisions/0009-windows-signing.md), clean installation, upgrade, rollback and removal with Windows protections enabled. Publish packages, sources, build instructions, notices and test results.

## From Windows endpoints to multiclient audio

- [ ] **v0.6.0 — Windows playback and recording.** Select the [endpoint design](docs/decisions/0008-windows-audio.md) and signing path. Verify that ordinary Windows applications can play and record without a DAW. Test endpoint arrival, removal and reconnection.
- [ ] **v0.7.0 — One hardware stream.** Connect ASIO and Windows shared mode to [one audio engine](docs/decisions/0010-multiclient-audio.md) at 48 kHz. Mix both playback paths to headphones 1 and deliver input 1 to both capture clients. Open the clients in either order.
- [ ] **v0.8.0 — Independent client lifetimes.** Add a second Windows playback application. Test rate conflicts, slow clients and application crashes. Check for clipping, leaked playback in recordings, dropped MIDI events and interruptions to surviving clients.
- [ ] **v0.9.0 — Release candidate.** Run the [multiclient tests](docs/testing/strategy.md#multiclient-audio) on additional units. Compare physical latency and dropout counts against the ASIO-only baseline. Verify installation, update and rollback of the complete package.
- [ ] **v1.0.0 — Stable multiclient release.** Publish the verified installer, corresponding sources, support matrix and test reports. Require simultaneous ASIO and Windows shared playback and capture at 48 kHz, a 96-sample ASIO buffer and working MIDI without manual activation. Document unsupported combinations.

## Tracking progress

Start automated builds and regression tests with v0.1.0. Link live checks from the [README](README.md#project-status). Check off each milestone only when its release and test evidence are linked here. Report hardware results separately from automated checks.
