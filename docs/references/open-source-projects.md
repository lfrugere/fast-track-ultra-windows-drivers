# Open-source references

[Architecture](../architecture/overview.md) · [Decision records](../decisions/README.md) · [Test strategy](../testing/strategy.md)

These projects helped explain device behavior or suggest tests. The table distinguishes evidence about the desktop Fast Track Ultra from analogies with other hardware. License notes identify the files or repository notices examined. They are not blanket permission to copy a project.

## Hardware and audio

| Reference | What it contributes | Reuse review |
| --- | --- | --- |
| [Linux ALSA implicit feedback](https://github.com/torvalds/linux/blob/master/sound/usb/implicit.c#L53) and [endpoint handling](https://github.com/torvalds/linux/blob/master/sound/usb/endpoint.c#L1810) | Identifies `0763:2080` with endpoint `0x81` on interface 2. The warning about empty packets informs the playback invariant in [ADR 0003](../decisions/0003-implicit-feedback.md). | The two named files carry `GPL-2.0-or-later`. Check each file independently. |
| [bbatarelo / FastTrackUltra-AppleSilicon](https://github.com/bbatarelo/FastTrackUltra-AppleSilicon/blob/main/docs/ARCHITECTURE.md#timing-and-ownership) | Rust engine on the desktop model. Preallocated transfer slots, connection generations and [physical loopback tests](https://github.com/bbatarelo/FastTrackUltra-AppleSilicon/blob/main/docs/LOOPBACK-QUALIFICATION.md) inform shutdown and timing checks. | [MIT](https://github.com/bbatarelo/FastTrackUltra-AppleSilicon/blob/main/LICENSE). Its CoreAudio boundary is specific to macOS. |
| [altucor / open-ftu](https://github.com/altucor/open-ftu/blob/master/core/PROTOCOL.md) | Matrix requests, stream startup and [channel-level test analysis](https://github.com/altucor/open-ftu/blob/master/tools/ftu-loopback/analysis.h). Validate 8R findings separately on the desktop unit. | [GPLv3 text](https://github.com/altucor/open-ftu/blob/master/LICENSE). |
| [vjustov / macOS driver](https://github.com/vjustov/m-audio-fast-track-ultra-macos-driver/blob/main/docs/protocol.md#get-behavior) | Reports unreliable gain queries on firmware 1.51 and [MIDI transfer issues](https://github.com/vjustov/m-audio-fast-track-ultra-macos-driver/blob/main/README.md#known-issues). Test long SysEx with small USB writes. A transfer limit is different from a message length limit. | [GPLv3 text](https://github.com/vjustov/m-audio-fast-track-ultra-macos-driver/blob/main/LICENSE). Distinguish reported measurements from inferred controls. |
| [rogerkl / ftu-spdif-capture](https://github.com/rogerkl/ftu-spdif-capture/blob/master/ftu_spdif_capture.c#L4-L20) | Suggests capture alternate 2 selects the external S/PDIF clock. Verify lock, loss of signal and return to the internal clock on Windows. | [Unlicense](https://github.com/rogerkl/ftu-spdif-capture/blob/master/LICENSE). |
| [jghouali / ftu-rust-mixer](https://github.com/jghouali/ftu-rust-mixer) | Separates direct monitoring, software returns and effects in a Linux mixer. Useful for panel design. | License unconfirmed. Reference only. |
| [wagner-buettner / pod-hd500x](https://github.com/wagner-buettner/pod-hd500x/blob/master/PROTOCOL.md#L37-L38) | A different Windows ASIO device using implicit feedback and libusbK. Its [diagnostic settings](https://github.com/wagner-buettner/pod-hd500x/blob/master/README.md#L134-L145) distinguish USB queue depth, safety margin and late scheduling. Its endpoint addresses do not apply to the FTU. | [GPLv3 text](https://github.com/wagner-buettner/pod-hd500x/blob/master/LICENSE). |

## Windows interfaces and dependencies

- [Zadig](https://zadig.akeo.ie/) is an external USB setup tool. The [libwdi INF generator](https://github.com/pbatard/libwdi/blob/v1.5.1/libwdi/libwdi.c) can assign a new GUID for a device. The [libusbK INF template](https://github.com/pbatard/libwdi/blob/v1.5.1/libwdi/libusbk.inf.in) writes it to `DeviceInterfaceGUIDs`. See the [certificate policy](https://github.com/pbatard/libwdi/wiki/Certification-Practice-Statement). Neither Zadig nor libwdi is bundled.
- [Steinberg ASIO SDK terms used by the prototype](https://github.com/audiosdk/asio/blob/496a0765b8bb9c26f764f22f9a9712a937177db2/common/LICENSE.txt). Use the GPLv3 option for applicable SDK files. Check embedded notices and trademark guidance at the selected revision.
- [libusbK 3.1.0.0 BSD terms](https://github.com/mcuee/libusbk/blob/V3.1.0.0/libusbK/license/LICENSE-bsd.txt). The reference DLL and the installed USB driver are separate artifacts. Check the exact versions, component exceptions and redistribution notices before packaging.
- [Microsoft MIDI](https://github.com/microsoft/MIDI). Check the API version and lifecycle of virtual ports. A working desktop bridge does not prove service-session compatibility.
- [Microsoft SysVAD](https://github.com/microsoft/Windows-driver-samples/tree/main/audio/sysvad). Reference for the [Windows audio design](../decisions/0008-windows-audio.md). Check sample-specific terms before reuse.

## Before importing code or assets

Record the upstream repository, exact commit, paths, authors, license headers, intended modifications and redistribution obligations. Check compatibility with the destination license and retain required notices. If terms are unclear, keep the reference and exclude the material. Distinguish acknowledgments for ideas from legal notices for distributed components. Keep the corresponding sources and build instructions available for each release.
