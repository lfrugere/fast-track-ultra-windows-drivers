# Repository layout

[Architecture](overview.md) · [Component contracts](components.md) · [ADR 0005](../decisions/0005-single-repository.md)

**Target layout.** The first implementation covers the ASIO adapter, streaming engine, audio and USB libraries. The tree also shows planned components. See the [build guide](../build.md) for current commands.

```text
fast-track-ultra-windows-drivers/
├── src/
│   ├── libs/
│   │   ├── protocol/
│   │   ├── usb/
│   │   ├── audio/
│   │   ├── mixer/
│   │   ├── midi/
│   │   └── ipc/
│   ├── drivers/
│   │   ├── asio/
│   │   │   ├── adapter/
│   │   │   └── engine/
│   │   └── windows-audio/       (planned for v0.6.0)
│   ├── services/
│   │   └── device-service/
│   └── apps/
│       ├── control-panel/
│       └── diagnostics/
├── tests/
│   ├── integration/
│   ├── fixtures/
│   └── hardware/
├── scripts/
├── installer/
├── .github/
│   └── workflows/
├── docs/
│   ├── architecture/
│   ├── assets/
│   ├── decisions/
│   ├── references/
│   ├── testing/
│   └── LICENSE
├── Cargo.toml
├── Cargo.lock
├── README.md
├── ROADMAP.md
└── LICENSE
```

## Where does a change belong?

| Change | Target under `src/` | Starting point in the separate prototype |
| --- | --- | --- |
| USB identifiers, descriptors, requests and gain encoding | `libs/protocol/` | Constants and request builders in `libusbk_transport.rs` and `asio/engine.rs` |
| Device discovery, libusbK bindings, handles, transfer submission and cancellation | `libs/usb/` | `libusbk_transport.rs` and discovery in `asio/driver.cpp` and `midi_bridge.rs` |
| Packet sizing, PCM conversion, buffering, clock tracking and metering | `libs/audio/` | `output_layout`, `stream` and the ASIO render loop |
| Routing, effect parameters, presets and monitoring policy | `libs/mixer/` | `mixer_gain`, `without_direct_monitor` and the direct-monitor diagnostic |
| MIDI encoding, parsing, SysEx and Windows port adapters | `libs/midi/` | `midi_loopback.rs`, `midi_ports.rs` and `winmm.rs` |
| Versioned control messages and telemetry snapshots | `libs/ipc/` | New boundary. Keep messages independent of UI widgets and hardware handles. |
| C++ COM and ASIO entry points | `drivers/asio/adapter/` | `asio/driver.cpp` and `asio/ftu-timing.h` |
| Rust engine entry points and C ABI checks | `drivers/asio/engine/` | `asio/engine.rs` |
| Device arrival, service lifecycle, MIDI bridge and mixer ownership | `services/device-service/` | Session logic from `midi_bridge.rs`. Replace manual activation with device events. |
| Optional UI and diagnostic CLI | `apps/control-panel/` and `apps/diagnostics/` | Metering UI behavior from `ftu-meters.ps1` and test modes from `libusbk-silent.rs` |
| Standard Windows audio endpoints | `drivers/windows-audio/` | No prototype implementation. See [ADR 0008](../decisions/0008-windows-audio.md). |
| Shared playback mixing, input distribution and client timing | `libs/audio/` | Extend the direct engine under [ADR 0010](../decisions/0010-multiclient-audio.md). |

These references identify behavior to preserve or review. Keep private recordings, local paths and machine-specific state out of the public repository.

## Dependency rules

- The root Cargo workspace coordinates Rust packages. Each Rust package owns a manifest and its own internal `src/` directory. For example, `src/libs/audio/src/lib.rs` would be the Rust library entry point. The C++ adapter builds separately against the agreed C ABI.
- `protocol` contains pure data and encoding logic. It has no dependency on Windows, libusbK, ASIO or a user interface.
- `usb` owns the native USB calls. Audio scheduling, mixer rules and MIDI codecs should accept simulated inputs in tests. Keep platform calls out of their calculations.
- Drivers, services and applications compose libraries. Libraries never import applications. Only the ASIO adapter consumes Steinberg headers. Keep device-service lifecycle policy out of the ASIO DLL.
- The panel uses the control interface. A diagnostic command must declare whether it observes a live session or needs exclusive hardware access.

## Build, test and distribution

| Path | Intended contents |
| --- | --- |
| `tests/` | Cross-component simulations, synthetic fixtures and physical test procedures. Keep unit tests next to their modules. |
| `scripts/` | Native Windows toolchain checks and repeatable build, check and packaging steps. |
| `installer/` | Registration, ownership tracking, upgrade, rollback and uninstall logic. Keep development builds separate from installation. |
| `.github/workflows/` | Tests on branch pushes and pull requests. Build and attach the package when a release is published. |
| `.local/`, `target/` and `dist/` | Private traces, compiler output and release staging respectively. Exclude all three from version control when introduced. |

Use `scripts\check.cmd --tests-only` for routine tests, `scripts\check.cmd` for a local DLL build and `scripts\package.cmd` for release packaging. Installation is separate. Everyday use requires no activation or deactivation scripts.

Project code falls under [GPL-3.0-only](../../LICENSE). Project documentation and artwork fall under [CC BY 4.0](../LICENSE). Track upstream licenses separately as described in the [reference register](../references/open-source-projects.md).
