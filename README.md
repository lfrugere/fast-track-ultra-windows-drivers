# M-Audio Fast Track Ultra for Windows

[![Windows x64 ASIO tests on main](https://github.com/lfrugere/fast-track-ultra-windows-drivers/actions/workflows/build.yml/badge.svg?branch=main&event=push)](https://github.com/lfrugere/fast-track-ultra-windows-drivers/actions/workflows/build.yml?query=branch%3Amain+event%3Apush)
[![Code license GPL-3.0-only](https://img.shields.io/badge/Code-GPL--3.0--only-blue)](LICENSE)
[![Documentation and images license CC BY 4.0](https://img.shields.io/badge/Docs%20%26%20images-CC%20BY%204.0-00796B)](docs/LICENSE)

An independent community project to keep the **original Fast Track Ultra** working on Windows 11 x64. Our goal is to let musicians record, monitor through effects, and use external MIDI gear in the same session.

![Front panel of the desktop Fast Track Ultra with four inputs, four gain knobs and two headphone outputs](docs/assets/fast-track-ultra.svg)

![Rear panel with power controls, six line outputs, USB, MIDI, S/PDIF, six line inputs and two inserts](docs/assets/fast-track-ultra-rear.svg)

*Desktop model · USB `0763:2080`*

> **In development.** An experimental Windows x64 installer can be built from source. No release has shipped yet. The [prototype results](#prototype-results) below come from a separate Windows 11 setup.

## Is this your interface?

In Windows Device Manager, open the device's **Properties → Details → Hardware Ids**. Look for an entry starting with `USB\VID_0763&PID_2080`.

This project covers only the **desktop Fast Track Ultra**. The rackmount Ultra 8R, Fast Track Pro, C400 and C600 are outside its scope. Windows 11 x64 is the first target. Support for other Windows versions is undecided. Linux and macOS are outside the project scope.

## Install the experimental ASIO build

Read the [installation guide](docs/installation.md) first. For first-time USB setup, [download Zadig from its official site](https://zadig.akeo.ie/). This portable tool is distributed separately. Run it directly to install **libusbK on Interface 0 only** (USB ID `0763 / 2080 / 00`). Skip Zadig if libusbK already works. Leave the USB composite parent unchanged.

Extract the test ZIP and double-click **Install.cmd**. Setup checks the device and x64 libusbK runtime. It leaves USB drivers and trust stores unchanged. Select **Fast Track Ultra ASIO 0.1.0** in your 64-bit audio app. No development tools are required.

## Project status

**[v0.1.0](docs/releases/v0.1.0.md) is in development and focuses on ASIO.** MIDI follows in v0.2.0. The [roadmap](ROADMAP.md) targets a community release in v0.5.0 and simultaneous ASIO and Windows Audio in v1.0.0.

| Area | Status |
| --- | --- |
| Windows x64 build | [Native Windows build instructions](docs/build.md) and [GitHub Actions workflow](.github/workflows/build.yml) |
| Automated tests | Rust packet and ABI tests, Windows ASIO adapter, USB discovery and installer checks |
| Hardware testing | [Separate prototype tested in Waveform](#prototype-results) |
| Releases | No release yet. Publishing a release or pre-release triggers the Windows build and attaches the installer ZIP and SHA-256 checksum. |

## Prototype results

On one Windows 11 PC, Waveform recognized **eight ASIO inputs and eight outputs** at **48 kHz** with a **96-sample buffer**. We recorded an electric guitar, monitored it through a distortion effect and played the recording back through headphones. During audio playback, MIDI messages also made the round trip through a cable connecting MIDI OUT to MIDI IN.

The prototype used libusbK to communicate with the interface. To keep playback synchronized with the hardware clock, it matched the number of audio frames in each outgoing USB packet (`0x01`) to the corresponding incoming packet (`0x81`).

We still need to verify every physical channel, including S/PDIF, and measure end-to-end latency with an analog loopback cable. The 96-sample buffer represents 2 ms of audio at 48 kHz. The full round trip takes longer.

## Development

Run `scripts\check.cmd --tests-only` from the repository root in Command Prompt with the portable Windows toolchain configured. See the [build guide](docs/build.md) for prerequisites, test coverage and limitations.

## Architecture

After one-time setup, powering on the interface should make ASIO and MIDI available automatically. The control panel is optional. Closing it must leave recording, playback and MIDI running. The proposed Windows service and standard Windows audio endpoints still need validation.

- [Architecture overview](docs/architecture/overview.md) and [component contracts](docs/architecture/components.md)
- [Planned repository layout](docs/architecture/repository-structure.md) and [architecture decision records](docs/decisions/README.md)
- [Verification strategy](docs/testing/strategy.md) and [open-source references](docs/references/open-source-projects.md)

## What we plan to build

This repository will bring together the Windows drivers, control panel and diagnostic tools for the interface.

| Component | Goal |
| --- | --- |
| ASIO driver | Record and play back eight channels in a digital audio workstation (DAW), starting at 48 kHz. |
| MIDI ports | Use MIDI IN and OUT from Windows applications while ASIO audio is running. |
| Control panel | Check signal levels, set up independent headphone mixes, switch direct monitoring on or off and adjust the onboard effects. |
| Windows Audio | Make playback and recording devices available to ordinary Windows applications. |
| Multiclient audio | [v1.0.0 goal](docs/decisions/0010-multiclient-audio.md) — Record and monitor in a DAW through ASIO while Windows apps use the same interface, with MIDI active and the panel closed. |
| Diagnostics | Check channel routing, measure round-trip latency and detect audio dropouts and lost MIDI messages. |

## How to help

If you own this model, tell us how you use it and which workflows matter to you. When opening an issue, include your Windows version and build, the firmware revision if known, your audio application and the connections you use.

Reproducible test steps and USB traces are welcome. Remove serial numbers and personal information before sharing. Please keep proprietary drivers, firmware images and private recordings out of public reports.

## Licensing

| Material | License |
| --- | --- |
| Project source code, scripts and build files | [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`) |
| Project documentation, including this README, and images | [Creative Commons Attribution 4.0 International](docs/LICENSE) (`CC-BY-4.0`) |

You may share and adapt the documentation and images, including the [front](docs/assets/fast-track-ultra.svg) and [rear](docs/assets/fast-track-ultra-rear.svg) panel illustrations, for commercial or noncommercial purposes. Credit the Fast Track Ultra for Windows contributors, link to the [CC BY 4.0 license](https://creativecommons.org/licenses/by/4.0/) and indicate any changes.

Third-party components retain their own licenses.

---

This project is independent of M-Audio and Avid.
