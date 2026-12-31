# ADR 0003 — Derive playback packet sizes from capture

**Status** — Accepted · [Decision index](README.md)

## Context

The device clock determines how many frames arrive in each USB microframe. A fixed ASIO buffer size does not imply a fixed USB packet length. The explicit feedback endpoint `0x82` did not yield a reliable playback strategy in the prototype. The [Linux USB audio driver](https://github.com/torvalds/linux/blob/master/sound/usb/implicit.c#L53) identifies `0x81` on capture interface 2 for this device.

## Decision

Keep capture active during playback. Validate packet status, offset, length and whole 24-byte PCM frames. Use each valid capture length to build the corresponding `0x01` output layout. Silence consists of zero-valued samples in a correctly sized payload. On invalid input, prevent the affected transfer from being submitted, report the fault and transition to a controlled stop.

Start with 48 kHz, 96 samples per channel, 2 ms USB blocks and a 4 ms scheduling lead. Treat those settings as a regression baseline. Preserve frame order across host-buffer boundaries.

## Alternatives and consequences

Nominal packet sizes are simpler but ignore device clock variation. Switching to `0x82` requires new evidence. Implicit feedback makes capture mandatory even when the host only plays sound. There must be no empty OUT submissions.

## Verification

Replay variable packet lengths and corrupt descriptors in simulation. On hardware, check scheduling continuity and measure analog latency separately. See [test strategy](../testing/strategy.md) and [external references](../references/open-source-projects.md).
