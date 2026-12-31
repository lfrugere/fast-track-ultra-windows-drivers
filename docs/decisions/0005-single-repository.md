# ADR 0005 — Keep one repository with a shared source tree

**Status** — Accepted · [Decision index](README.md)

## Context

ASIO, MIDI, hardware controls and diagnostics all depend on the same USB device behavior. A change to packet timing or a corrected device request can affect multiple consumers and their regression tests.

## Decision

Maintain one Windows repository for the desktop Fast Track Ultra. Put shared libraries under `src/libs/`, host and OS adapters under `src/drivers/`, background processes under `src/services/` and user-facing tools under `src/apps/`. Use a root Cargo workspace for the Rust packages. Keep tests, documentation, installation and build tooling outside the product source tree.

## Alternatives and consequences

Separate repositories would require coordinated releases for protocol changes. A top-level `crates/` folder would emphasize the Rust build system over the role of each component. The adopted layout keeps both languages discoverable and supports atomic changes. Shared location does not grant every component access to every device resource.

## Verification

A contributor should be able to locate the sole implementation of each device rule using the [repository map](../architecture/repository-structure.md). Keep new features within this hardware and platform scope unless a later ADR revises it.
