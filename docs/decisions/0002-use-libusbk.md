# ADR 0002 — Use libusbK on the desktop interface function

**Status** — Accepted · [Decision index](README.md)

## Context

On the reference machine, WinUSB captured a clean WAV file but playback remained distorted. The successful libusbK experiment controlled each isochronous packet offset and used the captured frame counts to size playback packets.

## Decision

Use libusbK for the first Windows implementation. Match `VID_0763&PID_2080&MI_00` and verify the actual interface layout before streaming. Keep the composite parent unchanged. Limit native handle management and unsafe USB bindings to `src/libs/usb/`. Treat the kernel driver and user-mode DLL as separate deployment dependencies.

For v0.1.0, [Zadig](../installation.md#set-up-usb-with-zadig) is the external tool for initial USB setup. Skip this step when libusbK already works. The MSI and ASIO adapter share [read-only discovery](../../src/libs/usb/ftu-discovery.h). Each check enumerates present USB functions and requires exactly one desktop FTU on `MI_00`, a started libusbK service and no device problem. Read the hardware key's `DeviceInterfaceGUIDs` and query active paths for that instance only. Reject missing or ambiguous paths. Never cache a GUID across sessions. The ASIO COM class ID is independent of the USB interface GUID.

## Alternatives and consequences

Repeating the original WinUSB path would reintroduce the packet scheduling uncertainty. A custom kernel USB driver would add a separate deployment and signing effort. libusbK keeps the working transport but still requires a compatible USB binding and library. A build must never change that binding.

## Verification

Test the exact identifiers, missing and duplicate devices, missing DLL, unexpected descriptors, concurrent MIDI access and cancellation during unplug. Revisit the transport if it cannot meet the [hardware tests](../testing/strategy.md) under normal Windows security settings.
