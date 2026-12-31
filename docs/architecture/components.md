# Component contracts

[Architecture](overview.md) · [Layout](repository-structure.md) · [Verification](../testing/strategy.md)

These are design boundaries. The names describe future modules and artifacts, not files that users can install today.

## Ownership of the USB function

The reference unit exposes five interfaces grouped under `USB\VID_0763&PID_2080&MI_00`. Target this function only. Keep the composite parent and unrelated devices untouched. A USB interface number, a libusbK associated-interface index and an endpoint address are different identifiers.

| USB interface | Prototype access | Responsibility in the target design |
| --- | --- | --- |
| 0, control | Root handle, default control pipe | Service serializes mixer, routing and effect writes. |
| 1, playback | Associated index 0, alternate 1, OUT `0x01` | Audio engine schedules PCM. The descriptor also exposes `0x82`. |
| 2, capture | Associated index 1, alternate 1, IN `0x81` | Audio engine captures PCM and obtains packet lengths for playback. Alternate 2 requires separate digital clock tests. |
| 3, MIDI | Associated index 2, alternate 0, OUT `0x07` and IN `0x87` | Bridge exchanges USB-MIDI events. It must not reset audio interfaces. |
| 4, firmware | Unused | Out of scope. Never select a firmware update mode. |

The audio engine alone sets audio alternate settings and endpoint sample rates. Those requests also use the default control pipe. Coordinate configuration and teardown with service control operations outside the real-time loop. Use distinct ownership per device and function. In the initial ASIO-only design, return busy to a competing audio host. For v1.0.0, independent clients join one engine while a second hardware owner remains prohibited. Diagnostics may claim an idle interface for an explicit test only after acquiring the same ownership rights.

## Audio path

This sequence describes the initial ASIO path. In the shared design, the first audio client starts the hardware stream and the last client to leave triggers shutdown.

1. A DAW loads `ftu-asio.dll`. The C++ adapter owns COM and ASIO object lifetimes, host callbacks and ASIO buffer negotiation. It rejects unsupported rates and buffer sizes.
2. The adapter loads `ftu-asio-engine.dll` through a narrow C ABI. Specify structure sizes, ABI version, pointer ownership, callback thread, error codes and shutdown order. Neither Rust panics nor C++ exceptions may cross that boundary.
3. The engine verifies both endpoints at 48 kHz. Start capture even for playback-only use. Each valid IN packet determines the corresponding OUT packet length. See [ADR 0003](../decisions/0003-implicit-feedback.md).
4. The prototype adapter converts interleaved USB PCM to per-channel ASIO buffers. Retain the tested conversion during migration. Move the conversion into the audio library only after bit-exact tests. Keep host callbacks in C++.
5. On stop, stop scheduling, cancel outstanding requests and wait for completion before releasing buffers, callbacks or DLLs. Give each new connection a generation identifier so a late completion cannot affect the next stream.

| Quantity | Initial value | Interpretation |
| --- | --- | --- |
| USB frame of PCM | 8 channels × 3 bytes = 24 bytes | One simultaneous sample across the channels. |
| ASIO sample | Signed 32-bit little-endian | The 24 input bits occupy the high bits. |
| Host buffer | 96 samples per channel | 2 ms at 48 kHz. |
| USB scheduling block | 2 ms, 16 high-speed microframes | Actual frame counts come from capture. The host still receives fixed buffers. |
| Output scheduling lead | 4 ms | Independent of host buffer size and total latency. |

Preallocate the request pool and sample buffers. Use bounded counters for transfer errors, discontinuities, late submissions and underruns. Publish snapshots off the audio thread. Avoid heap growth, blocking locks, console output, file I/O and synchronous service requests in the render callback.

**Output gain needs a deliberate decision.** The prototype shifts signed 32-bit output right by ten bits. Eight bits account for the format conversion and two add about 12 dB of attenuation. Preserve that margin for the first comparison. Measure level before changing it and make the policy explicit to users. Removing the extra shift can cause a sudden volume increase.

## Multiclient session

The target is one active hardware timeline shared by the ASIO adapter and the Windows endpoint adapter. The Windows audio engine may already combine several application streams. The FTU engine sees the Windows endpoint mix and the ASIO buffers. The control pipe still carries no PCM.

| Operation | Required behavior |
| --- | --- |
| First client starts | Establish the device rate once, start capture for implicit feedback and create one playback schedule. The first client does not own the lifetime of the hardware session. |
| Another client joins | Check format compatibility without resetting the device. Adapt different buffer periods with bounded, preallocated queues. Keep 96 samples per ASIO channel at the 48 kHz baseline. |
| Playback | Combine mapped outputs with documented headroom and saturate safely on conversion to 24-bit PCM. Feed each output pair once. Adding a client must not enable an extra direct-monitor route. |
| Capture | Publish the requested physical channels to each authorized client independently. Keep playback out of capture unless the user explicitly selects a loopback route. |
| Rate conflict or exclusive request | Keep the current device rate. Accept compatible formats, use conversion where supported or return an explicit error. Never retune a live ASIO session to admit another client. |
| Client stalls or exits | Silence a late playback contribution and count the event. Bound capture backlog per client. Remove only the departing client and drain USB requests after the last audio user leaves. |
| Device disappears | Invalidate all client bindings to that device generation. Notify both adapters, cancel and drain transfers once, then allow a clean reopen. |

Preserve the [capture-derived packet schedule](../decisions/0003-implicit-feedback.md). Neither adapter may start its own competing USB stream. Measure the extra buffering cost against the direct path before choosing where the shared engine runs.

## MIDI and control paths

The prototype runs USB MIDI reads and writes independently of ASIO. Keep message encoding and SysEx assembly separate from Windows port discovery and publication. The present bridge uses WinMM and a version-sensitive Windows MIDI Services COM interface. A service running outside the interactive desktop must demonstrate that ordinary user applications can see and use both ports. See [ADR 0006](../decisions/0006-plug-and-play.md).

The mixer maps eight hardware inputs and eight software returns to eight destinations. The service owns the 16 × 8 routing state and all writes. Distinguish requested values, successfully sent values, measurements and unknown state. A zero returned by a gain query does not prove that the route is at unity. See [ADR 0007](../decisions/0007-mixer-ownership.md).

For the first control interface, evaluate a local, access-controlled Windows named pipe with versioned messages. Expose status, levels, explicit mixer changes and diagnostics. Validate the caller, active device generation and allowed parameter ranges. Do not expose raw USB requests to clients. Send peak snapshots at UI rates. Consider shared memory only if measurement justifies it.

## Failure boundaries

- **ASIO host exits.** Release its client resources. Keep the stream running for remaining Windows clients. Keep MIDI and device controls available. Reconcile stale ownership before another host opens.
- **Control service restarts.** Preserve any running audio stream. Re-enumerate hardware and owned ports. Treat unverified mixer values as unknown.
- **Panel exits.** Drop its subscriptions. Do not reset the device, mixer, stream or ports.
- **Unsupported MIDI backend.** Report MIDI unavailable with a diagnostic reason. Do not install a runtime automatically or prevent ASIO from opening.
- **Hardware disappears.** Terminate the affected session safely. Never reuse stale handles or replay old gain writes on a new connection.
