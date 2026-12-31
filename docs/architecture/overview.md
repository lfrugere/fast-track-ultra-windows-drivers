# Architecture overview

[Project home](../../README.md) · [Roadmap](../../ROADMAP.md) · [Component contracts](components.md) · [Repository layout](repository-structure.md) · [Decision records](../decisions/README.md)

**In development.** This document describes the intended product. A separate prototype demonstrated the audio and MIDI paths on one PC. The initial [ASIO implementation](../build.md) is under development. Hardware validation and packaging are pending.

## What happens when a musician turns the interface on?

After a one-time installation, powering on the **desktop Fast Track Ultra** should make its ASIO channels and MIDI ports usable without running a command, opening the control panel or starting a tray application. Closing the panel must leave recording, playback, routing and MIDI intact. For v1.0.0 the same interface should support an ASIO session and Windows shared-mode playback and recording at the same time.

The first target is Windows 11 x64 and a single USB device with VID `0763` and PID `2080`. The prototype ran on firmware 1.51. A different firmware revision needs verification. Exclude the Ultra 8R, other Fast Track models, firmware updates and other operating systems.

| Capability | Evidence from the separate prototype | Remaining work |
| --- | --- | --- |
| ASIO | Waveform exposed eight inputs and eight outputs at 48 kHz. Guitar capture, monitoring through an effect and headphone playback worked. | Reproduce the result from a clean build and check every physical route. |
| MIDI | A manually started bridge exchanged DIN messages during ASIO playback. | Prove automatic port creation and teardown across Windows sessions. |
| Hardware monitoring | A direct input-to-headphone route worked. Gain readback was unreliable. | Establish safe control ownership and reliable recovery. |
| Windows sound settings | No standard Windows endpoints were demonstrated. | Select and qualify a signed driver architecture. |

## Initial ASIO and MIDI architecture

This diagram covers v0.1.0 through v0.5.0. The first release includes only the ASIO path through libusbK. The service and MIDI bridge follow in v0.2.0, and the optional panel in v0.3.0. Each USB arrow identifies a responsibility. The two processes share library code, while each owns its own handles. The dashed link carries control messages and telemetry only.

```mermaid
flowchart TB
    subgraph host["Audio application process"]
        daw["Waveform or another ASIO host"] <--> asio["C++ ASIO adapter"]
        asio <--> audio["Rust audio engine"]
    end
    subgraph background["Proposed device service"]
        lifecycle["Device lifecycle"]
        midi["MIDI bridge"]
        mixer["Mixer and DSP"]
        lifecycle --> midi
        lifecycle --> mixer
    end
    pnp["Windows Plug and Play"] --> lifecycle
    client["Windows MIDI application"] <--> ports["Windows MIDI ports"]
    ports <--> midi
    panel["Optional control panel"] --> lifecycle
    cli["Diagnostics"] --> lifecycle
    audio -.-> lifecycle
    audio <-->|"Audio interfaces 1 and 2"| usb["libusbK on MI_00"]
    midi <-->|"MIDI interface 3"| usb
    mixer <-->|"Control interface 0"| usb
    usb <--> hardware["Fast Track Ultra 0763:2080"]
```

The host loads the ASIO adapter on demand. The adapter runs the engine in the host process. Audio samples never cross the service boundary. The service manages device presence, MIDI and hardware controls. The panel and diagnostics are clients. There is no second audio stream for meters. See [component contracts](components.md) for access rules.

## Multiclient audio target for v1.0.0

A guitarist monitors input 1 through an effect in Waveform while a browser plays a backing track. The two signals meet on headphones 1. A Windows recorder can read input 1 without recording the backing track. A MIDI device can exchange messages throughout, even with the panel closed.

```mermaid
flowchart TB
    daw["ASIO host"] <--> asio["ASIO adapter"]
    apps["Windows applications"] <--> win["Windows Audio shared mode"]
    win <--> endpoints["Playback and recording endpoints"]
    asio <--> owner["One audio engine per device"]
    endpoints <--> owner
    owner <-->|"One duplex stream"| device["Fast Track Ultra"]
    midi["MIDI bridge"] <-->|"Interface 3"| device
```

The diagram shows logical ownership. A DAW may exit while a browser keeps playing, so the shared engine must survive the loss of either client. [ADR 0010](../decisions/0010-multiclient-audio.md) defines the release goal and the [component contracts](components.md#multiclient-session) define how clients share the device. Engine placement and the Windows driver model remain open.

## Device lifecycle

| Event | Expected behavior |
| --- | --- |
| Installation | Register the ASIO adapter and the proposed service separately. Detect existing USB bindings and registrations. Preserve anything the installer does not own. |
| Cold boot with the interface on, or hot plug | Enumerate devices and reconcile notifications by instance identity. Validate the USB function before publishing availability. Repeated notifications must not create duplicate ports. |
| A DAW opens ASIO | In the initial design, claim the audio stream directly. In the multiclient design, join the active engine or start it on first use. MIDI can run independently. |
| The panel opens or closes | Fetch a state snapshot or drop the client connection. Leave the service, audio and MIDI running. |
| A component fails | Report audio, MIDI and control health separately. A MIDI failure must not stop ASIO. A failed control connection must not block an audio callback. |
| Power off or unplug | Reject new operations for this connection, stop submissions, cancel and drain pending transfers, invalidate mixer state and remove only owned MIDI ports. Report loss to the host. |
| Reconnect or resume | Re-enumerate and start a fresh session. Discard stale callbacks. Let the host reopen the stream if needed. Never promise automatic recovery of a DAW recording. |
| Uninstall | Stop owned processes, withdraw owned endpoints and remove only registrations and files created by this installation. Preserve shared dependencies. |

An ASIO registration may remain listed while the device is off. Opening it must report that the hardware is unavailable. The project will not change the user's default Windows playback or recording device.

## What to validate first

1. Reproduce the ASIO portion of the [prototype baseline](../testing/strategy.md) independently of MIDI before changing scheduling or sample levels.
2. Prove simultaneous access to audio, MIDI and mixer controls without a panel. Test service startup, port visibility in the user session and physical disconnects.
3. Qualify routing and analog round-trip latency with physical cables. Add the optional panel against the same control interface as diagnostics.
4. Verify [package signing and installation](../decisions/0009-windows-signing.md) on a clean Windows 11 system. Qualify [Windows endpoints](../decisions/0008-windows-audio.md) separately, then run the [v1.0.0 multiclient tests](../testing/strategy.md#multiclient-audio).

The [decision index](../decisions/README.md) distinguishes accepted constraints from proposals and deferred implementation choices. [External references](../references/open-source-projects.md) explain which findings came from other projects.
