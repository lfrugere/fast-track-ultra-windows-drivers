# ADR 0009 — Separate application signing from driver package signing

**Status** — Proposed · [Decision index](README.md)

## Context

The ASIO adapter runs as a user-mode DLL. libusbK supplies a separate kernel driver. A future Windows audio endpoint driver could introduce kernel code of our own. Each artifact has its own trust boundary. The source license and the signing process answer different questions.

## Proposed release policy

| Artifact | Release decision |
| --- | --- |
| ASIO DLLs, service executable, panel, diagnostics and classic installer | Aim for timestamped Authenticode signatures on project binaries and the final installer. This is a project distribution goal. Local execution depends on Windows policy. Signing does not guarantee SmartScreen reputation. |
| Existing libusbK binding | Prefer a verified, compatible installation. Check the actual hardware match and trust chain before any change. Never replace a working shared binding as a side effect of building. |
| Device-specific Plug and Play package | Verify the catalog against the exact INF and payload. A signed upstream SYS file does not authenticate a new INF for this device. Changing a covered file invalidates the package signature. Resolve the package signing and deployment route before offering automatic binding. |
| Future kernel-mode audio driver | Plan a Microsoft hardware submission and appropriate compatibility tests. Do not assume ordinary application signing or a test attestation provides production certification. |

## Alternatives and consequences

Version 0.1.0 leaves USB setup to the user. [Zadig](https://zadig.akeo.ie/) uses libwdi, which can [create a local certificate and add it to Windows trust stores](https://github.com/pbatard/libwdi/wiki/Certification-Practice-Statement). This signs the device package locally. It cannot guarantee that [Windows driver policy](https://support.microsoft.com/en-us/windows/hardware/drivers/the-windows-driver-policy) will load the kernel binary. ASIO setup and removal never launch Zadig or change trust stores. Measure ASIO changes against the state after USB setup. The [POD HD500X project](https://github.com/wagner-buettner/pod-hd500x) and [BCD2000 project](https://github.com/grazianospinelli/Behringer-BCD2000-Win-11-Driver) illustrate this separation. The latter explicitly documents an unsigned ASIO DLL. Their device bindings are not instructions for the FTU.

Evaluate a publisher certificate or [SignPath Foundation](https://signpath.org/terms) for eligible project-owned user-mode releases. The foundation has eligibility and release-history requirements. No provider is selected. Keep signing credentials outside the repository and ordinary build jobs. Separate unsigned build checks from restricted release approval. Verify each signature and publish checksums for the final artifacts.

## Verification

Test both a clean Windows 11 installation and an existing working USB binding. Check device identity, publisher, catalog integrity and rollback. Validate installation, reboot, reconnection and removal with normal signature enforcement, Secure Boot and memory integrity enabled. Do not require users to trust a project root certificate or enable test mode.

## Microsoft references

- [Application signing options](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/code-signing-options)
- [Plug and Play catalogs](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/catalog-files)
- [Kernel-mode driver signing policy](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-)
- [Driver signing options for testing and distribution](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)
