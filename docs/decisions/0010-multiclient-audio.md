# ADR 0010 — Share the Fast Track Ultra between ASIO and Windows Audio

**Status** — Accepted goal for v1.0.0, engine placement open · [Decision index](README.md)

**Supersedes** the timing deferral in [ADR 0008](0008-windows-audio.md). The choice of Windows driver model remains open.

## Context

The separate prototype demonstrated ASIO and MIDI together. It did not expose Windows audio endpoints. The initial ASIO engine runs inside the DAW, which means closing the DAW would stop any Windows stream that relied on that engine.

## Decision

Make simultaneous ASIO and Windows Audio a release criterion for v1.0.0. The reference setup uses one ASIO host at 48 kHz with 96 samples per channel, multiple Windows shared-mode applications and active MIDI. Users must be able to record, monitor and play an accompaniment on the same interface without changing drivers or opening the control panel.

- Mix ASIO and Windows playback on the same selected output pair. Distribute physical inputs independently to ASIO and Windows capture.
- Give one engine exclusive control of the device clock, alternate settings and USB audio schedule. Keep the hardware session alive until the last client leaves. Support either startup order.
- Isolate client timing and failures. Preserve the active stream on an incompatible format request. Keep audio data off the control pipe.
- Test multiple ASIO hosts separately and report the result. The v1.0.0 release criterion covers one ASIO host alongside Windows shared-mode clients. Windows exclusive access cannot be assumed to share the same endpoint. See [Microsoft's shared and exclusive stream model](https://learn.microsoft.com/en-us/windows/win32/coreaudio/exclusive-mode-streams).

## Alternatives and consequences

Keeping a single exclusive ASIO owner would prevent Windows applications from joining. Opening a second independent USB playback path could create competing packet schedules. Both approaches miss the target.

Evaluate a dedicated user-mode engine with bounded shared audio buffers and a driver-managed stream with client adapters. Compare latency, failure isolation, deployment requirements and the ability to preserve MIDI access. Keep the direct ASIO path as the benchmark. A change to engine placement requires a follow-up decision with measured results.

## Verification

The [multiclient qualification matrix](../testing/strategy.md#multiclient-audio) covers signal routing, concurrent capture, application lifetime, MIDI, rate conflicts and device recovery. Record results for each combination in the release support table. A successful build or separate ASIO and Windows tests cannot establish concurrent operation.
