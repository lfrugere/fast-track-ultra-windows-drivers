# ADR 0011 — Build natively with portable Windows tools

**Status** — Accepted · [Decision index](README.md)

**Supersedes** [ADR 0004](0004-containerized-builds.md).

## Context

The source tree and test hosts live on Windows. The first cross-build confirmed that both DLLs compile. Running Linux tools over a mounted Windows checkout adds a filesystem boundary to each build. [Microsoft's filesystem guidance](https://learn.microsoft.com/windows/wsl/filesystems#file-storage-and-performance-across-file-systems) recommends keeping sources on the filesystem of the operating system running the tools.

## Decision

Run the build and automated tests on Windows x64. Use a portable GNU Rust toolchain, MinGW-w64 for C++20 and the pinned ASIO headers. Keep tool paths local to the build process. Store generated files and Cargo caches in ignored directories. Build from the workspace lockfile and check SDK hashes before compilation. Use a Windows runner in CI.

## Consequences and verification

Developers can build and run the test host from Command Prompt without a Linux VM. They must provide the Windows toolchain. End users need no developer tools. Follow the [build guide](../build.md) from a clean checkout and confirm that the checks create no driver registrations, services or trust entries. Keep installation and physical tests separate.
