# ADR 0006 — Make audio and MIDI available without opening a panel

**Status** — Accepted requirement, proposed service · [Decision index](README.md)

## Context

The prototype required manual MIDI activation. Users expect the interface to work when powered on, even if the device was present at boot, the panel has never run or the DAW is closed. A manually launched bridge established that MIDI and ASIO can run together on the reference machine.

## Decision

Make device availability independent of the control panel. Keep ASIO registration separate from hardware presence. Let the DAW open the ASIO engine on demand. Provide MIDI ports independently of an audio host. No activation scripts, tray application or interactive prompts belong in normal operation.

## Proposed mechanism

Use a Windows service triggered by the device interface. On startup, register for arrival and removal notifications, enumerate present interfaces and reconcile the two sources by identity. Start the bridge once for the matching device. On removal, drain transfers and remove only ports owned by that session. An old callback must not remove ports created after a reconnect.

The service should own the control channel. ASIO should continue to exchange PCM directly with libusbK. Use least privilege and restrict local control requests to authorized callers.

## Alternatives and consequences

A tray application starts too late for pre-login initialization and makes device lifetime depend on a desktop process. A permanently running service would wait while the hardware is absent. A device-triggered service still has a persistent registration and must be installed and removed cleanly.

The prototype's Windows MIDI Services COM calls are version-sensitive. A service may behave differently from an interactive user process. If clients cannot see the ports, evaluate a supported MIDI transport or an automatically managed per-session component. Keep the optional-panel requirement in either case.

## Verification

Test boot with hardware present, plug after login, session switch, service restart, sleep, resume and repeated disconnects. Check both MIDI directions from a standard user account while ASIO plays. Verify that no duplicate or orphaned ports survive and closing the panel does not interrupt sound.

[Windows service triggers](https://learn.microsoft.com/en-us/windows/win32/services/service-trigger-events) · [Device notifications and initial enumeration](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_register_notification) · [Windows MIDI Services](https://github.com/microsoft/MIDI)
