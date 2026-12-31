# ADR 0008 — Provide standard Windows audio endpoints

**Status** — Accepted goal, driver model open · [Decision index](README.md)

## Context

ASIO hosts use the project adapter directly. Ordinary Windows playback and recording applications need endpoints visible to the Windows audio system. The separate prototype established only the ASIO and MIDI paths.

## Decision

Reserve `src/drivers/windows-audio/` for a future implementation. Standard playback and capture should follow device presence and work without the panel. The original decision deferred the choice of driver and the scheduling of simultaneous use. **Superseded by** [ADR 0010](0010-multiclient-audio.md) for scheduling only. The [roadmap](../../ROADMAP.md) targets standalone Windows endpoints in v0.6.0 and concurrent ASIO and Windows Audio in v1.0.0. Select a driver model after verifying timing, ownership and signing feasibility.

## Options to evaluate

- A virtual WDM/WaveRT adapter with a user-mode engine could reuse transport logic. It would add another boundary for audio transfer, buffering and failure handling.
- A hardware-facing driver would change the current libusbK binding assumptions and could affect MIDI and ASIO.
- Exclusive access can isolate endpoint tests in v0.6.0. The v1.0.0 goal requires one clock owner, negotiated formats and a defined strategy for competing streams.

## Consequences and verification

The current direct ASIO path remains the baseline. A future adapter must define who starts and stops the physical stream, how endpoints appear and disappear, and how applications recover on device loss. Test shared and exclusive clients, rate changes, sleep, latency and uninstall. Verify the supported Windows build and signing route with normal signature enforcement and memory integrity enabled.

Use [Microsoft's SysVAD sample](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/sample-audio-drivers) to study endpoints and [driver signing policy](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-) to assess deployment. SysVAD is an example, not a selected dependency.
