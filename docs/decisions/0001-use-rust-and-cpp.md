# ADR 0001 — Keep the Rust engine and a thin C++ ASIO adapter

**Status** — Accepted · [Decision index](README.md)

## Context

The prototype ran in Waveform and OpenMPT with a C++ adapter and a Rust engine. Its C++ render loop also handles PCM conversion, and the two languages declare the same callback structure separately. Changing either layout without checking its counterpart risks a crash inside the host.

## Decision

Keep COM, Steinberg interfaces and host callbacks in C++20. Use Rust for USB access, audio processing, MIDI and control logic. Retain the two tested DLL boundaries for the initial migration. Document a versioned C ABI with explicit buffer lifetimes and a single contract for both builds.

## Alternatives and consequences

A complete Rust rewrite would also replace the tested host interface. An all-C++ implementation would duplicate the existing Rust transport. Keeping both languages costs a second toolchain and requires ABI tests. A future consolidation must preserve host behavior.

## Verification

Check structure layout, calling conventions, callback order, start and stop, and safe rejection of an incompatible engine. Compare sample conversion against the original before moving it. See [audio path](../architecture/components.md#audio-path).
