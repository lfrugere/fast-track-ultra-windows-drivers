# ADR 0004 — Build in disposable Podman containers

**Status** — Superseded by [ADR 0011](0011-native-windows-builds.md) · [Decision index](README.md)

## Context

The development PC also hosts unrelated projects. The prototype cross-compiled Rust and C++ for Windows x64, then ran the resulting programs on the Windows host. Previous experiments showed the cost of installing toolchains and shared runtimes on that machine.

## Decision

Use disposable Podman containers for the Rust and MinGW-w64 build. Pin toolchains and dependency revisions, verify external downloads and keep a workspace lockfile. Separate dependency preparation from compilation so a prepared image can build with networking disabled. Mount sources read-only where practical and direct output to disposable build directories.

Run Windows integration and hardware tests on Windows. Keep installer actions explicit and separate from compilation. A local console mode may exercise the service logic without registering a service. End users must never need Podman.

## Alternatives and consequences

Native developer toolchains simplify some debugging tasks but leave persistent dependencies. Containers improve repeatability at the cost of cross-compilation and a separate Windows test stage. A future kernel driver may require a dedicated Windows build and signing environment. That decision remains open.

## Verification

Rebuild from a clean checkout and documented inputs on a machine without a host Rust toolchain. Check that the build leaves the source tree clean and changes no driver, registry entry, service or trust store. Keep automated and physical test results separate.
