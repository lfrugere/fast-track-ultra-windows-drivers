# Verification strategy

[Architecture](../architecture/overview.md) · [Decision records](../decisions/README.md) · [Reference projects](../references/open-source-projects.md)

## Evidence from the separate prototype

These results describe a single desktop Fast Track Ultra on Windows 11. They are comparison points for the migration. No tests in this repository have run yet.

| Observation | Result | Limit |
| --- | --- | --- |
| Host enumeration | Waveform exposed 8 inputs and 8 outputs at 48 kHz with 96 samples per channel. | Enumeration alone cannot establish electrical routing. |
| Instrument monitoring | Guitar recording, software effects and headphone playback worked. | The prototype includes about 12 dB of output attenuation. |
| USB timing | During a 40-second monitoring trial, the reported mean was 7.999 ms, spanning 7.979–8.021 ms, with 19,986 contiguous OUT transfers and no detected capture scheduling gap. | Derived from USB frame numbers and nominal sample position. It excludes analog conversion and cannot establish headphone latency. |
| Audio and DIN together | During playback, 555 of 555 MIDI clock messages and 80 of 80 numbered short test sequences returned through a DIN cable. | The bridge ran interactively. Long SysEx and service-session visibility remain unverified. |

## Checks without hardware

| Layer | Reproducible checks |
| --- | --- |
| Pure Rust logic | Decode descriptors, reject a different PID, encode mixer requests, handle unknown gains, round-trip signed PCM edge values and verify channel order. |
| Simulated transfers | Vary valid packet sizes, inject zero lengths, short frames, invalid offsets and status errors. Check exact OUT offsets, bounded writes, frame-number wrap and cancellation. |
| Host contract | Deliver variable USB payloads over fixed 96-sample callbacks. Verify double-buffer order, muted channels, channel subsets, ABI mismatch handling and stop during a callback. |
| MIDI | Round-trip notes, clock, fragmented SysEx and interleaved real-time bytes. Keep the conservative four-byte USB event writes until longer transfers are qualified. |
| Lifecycle | Feed duplicate arrival notifications, stale completions and rapid removal/reconnect. Verify idempotent cleanup and rejection of obsolete mixer commands. |

Run pure logic checks in the container. Cross-compile the Windows artifacts there. Run Windows-specific loader, registration and host checks in an isolated Windows environment. Keep installation tests off routine developer builds.

## Physical qualification

Begin with silent payloads and monitor levels down. Use line-level inputs for analog loopback, disable phantom power on the test inputs and prevent a direct or software feedback loop. Disconnect external MIDI instruments before loopback testing.

| Test | Procedure | Evidence required |
| --- | --- | --- |
| Discovery | Connect the target, power cycle it and try a nonmatching device. | Only the intended function is selected. Record Windows build, USB speed, power source and firmware. |
| Stream stability | Start silent duplex, then replay a generated signal. Repeat after stopping the host. | Record duration, packet errors, gaps, underruns, scheduling lead and successful restarts. Confirm no empty OUT submissions. |
| Physical routing | Test each analog line pair and both headphone mixes independently. Use a known digital source for S/PDIF. | Record a channel-by-channel result. Mark unconnected paths untested. |
| Round-trip latency | Connect one line output to a line input. Correlate a low-level test burst with its return across independent starts. | Record the lag in samples, sample rate, median, worst case and dropouts. At 48 kHz divide samples by 48 for milliseconds. Keep headphone monitoring claims separate. |
| Mixer | Apply known attenuation and mute, change monitoring, close the panel and stop streaming. | Verify actual signal levels, including after interrupted writes. Reject unintended jumps to unity. |
| MIDI and audio | Loop MIDI OUT to IN. Exchange clock, notes and fragmented SysEx while playing audio. Repeat after service restart. | Compare bytes, counts and order. Record stale ports, losses, duplicates and audio faults separately. |
| Automatic availability | Power on before boot and after login. Repeat with no panel, then close the panel mid-stream. Test resume and unplug. | Both directions available to a normal user without manual activation. No duplicate ports, host crash or forced volume change. |
| Reversibility | On a dedicated test system, compare registrations, services, ports and shared drivers before installation and after uninstall. | Confirm cleanup of owned state and preservation of pre-existing components and security settings. |

## Multiclient audio

For [v1.0.0](../../ROADMAP.md), run these checks on Windows 11 x64 at 48 kHz with a 96-sample ASIO buffer. Start with the panel closed. Use distinct low-level test signals and a physical input source. Keep DIN loopback traffic running throughout normal playback and capture.

| Scenario | Pass criteria |
| --- | --- |
| DAW first, then Windows apps | Monitor input 1 in Waveform and play a backing track in a browser. Both signals reach headphones 1. Adding and removing a second Windows player leaves the DAW recording intact. |
| Windows first, then DAW | Start Windows playback and recording before ASIO. Both recorders receive the intended input. No backing track enters either recording through unintended software routing. |
| Client failure | Stall and close each client individually, including the first to open. Surviving clients keep their stream and rate. A fresh client can rejoin without power cycling. |
| Conflicting format or exclusive access | Request a different rate, then request exclusive access separately. Record conversion or refusal. Neither attempt may interrupt an existing shared session or silently change its rate. |
| Sustained playback and capture | Run for at least 30 minutes. Check for uninterrupted audio, no clipping at the specified test levels and no lost or duplicated MIDI messages. Compare physical round-trip latency with ASIO alone using the same cabling and build. |
| Recovery | Open and close the panel, suspend and resume, then unplug and reconnect. Verify clean device-loss reporting, no stale ports and successful reopening in either order. |

Record the Windows build, driver revision, applications, formats, signal levels, measured latency and error counters. List two simultaneous ASIO hosts as a separate compatibility case. Report the supported combinations explicitly.

## Reporting

Associate results with a build revision, host application, configuration, test duration and observed errors. Use **passed**, **failed** or **untested** for each case. Publish sanitized reports separately from automated build badges. Keep raw recordings, device instance paths, traces and private keys out of Git.
