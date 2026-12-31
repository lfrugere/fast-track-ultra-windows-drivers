# ADR 0002 — Use libusbK on the desktop interface function

**Status** — Accepted · [Decision index](README.md)

## Context

On the reference machine, WinUSB captured a clean WAV file but playback remained distorted. The successful libusbK experiment controlled each isochronous packet offset and used the captured frame counts to size playback packets.

## Decision

Use libusbK for the first Windows implementation. Match `VID_0763&PID_2080&MI_00` and verify the actual interface layout before streaming. Keep the composite parent unchanged. Limit native handle management and unsafe USB bindings to `src/libs/usb/`. Treat the kernel driver and user-mode DLL as separate deployment dependencies.

## Alternatives and consequences

Repeating the original WinUSB path would reintroduce the packet scheduling uncertainty. A custom kernel USB driver would add a separate deployment and signing effort. libusbK keeps the working transport but still requires a compatible USB binding and library. A build must never change that binding.

## Verification

Test the exact identifiers, missing and duplicate devices, missing DLL, unexpected descriptors, concurrent MIDI access and cancellation during unplug. Revisit the transport if it cannot meet the [hardware tests](../testing/strategy.md) under normal Windows security settings.
