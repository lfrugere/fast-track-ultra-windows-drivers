# Build and test the ASIO driver

[Project home](../README.md) · [v0.1.0 specification](releases/v0.1.0.md) · [Hardware test strategy](testing/strategy.md)

## GitHub Actions

The [workflow](../.github/workflows/build.yml) runs one job per event.

| Event | Work |
| --- | --- |
| Branch push or pull request | Run `scripts\check.cmd --tests-only` with read access. Newer runs cancel stale tests on the same ref. |
| Tag push, draft or release edit | No build. |
| Published release or pre-release | Check out the release commit, verify the tag, run `scripts\package.cmd` and attach the ZIP and its SHA-256 checksum to the existing release. Only this job needs write access. |

Use the **Publish release** button with a tag matching the workspace version, for example `v0.1.0`. The assets appear after the job succeeds. This requires a release that allows attachments after publication. An immutable release needs assets before publication and is incompatible with this workflow. If a build fails, check the Actions log before retrying. The upload leaves existing assets untouched.

## Local checks on Windows 11 x64

Keep the checkout on the Windows filesystem. Use the x64 GNU build of [Rust](https://forge.rust-lang.org/infra/other-installation-methods.html) 1.101.0 with Cargo, rustfmt and Clippy. Use [WinLibs MinGW-w64](https://github.com/brechtsanders/winlibs_mingw/releases/tag/16.2.0posix-23.1.3-14.0.0-ucrt-r3) GCC 16.2.0, x86_64 POSIX SEH UCRT, for C++20 and binutils. The [Windows toolchain script](../.github/windows-toolchain.ps1) pins the archive and checksum.

If the tools are already on your PATH, run `scripts\check.cmd` from the repository root in Command Prompt. For portable installations, set the two tool roots for this session first. Replace the example paths with your own.

```bat
set "RUST_HOME=D:\apps\rust\rust-1.101.0"
set "MINGW_HOME=D:\apps\winlibs\mingw64"
scripts\check.cmd
```

You can put just the two `set` lines in the ignored file `.local\env.cmd` for repeated checks. The script scopes PATH and Cargo settings to the build. It uses `.local\cargo` for Cargo state and `target` for intermediate files.

The [SDK preparation script](../scripts/prepare-sdk.cmd) retrieves only missing ASIO headers and the license from revision `496a0765b8bb9c26f764f22f9a9712a937177db2`. It checks the [SHA-256 hashes](../scripts/sdk.sha256) on every run. Once the files are cached in `.local\asio`, the build can run offline. See the [dependency notes](references/open-source-projects.md) before redistribution.

Use `scripts\check.cmd --tests-only` for automated tests. It links the adapter directly into the ASIO test executable and runs simulated installer checks. It builds no driver DLLs, MSI or distribution archive.

Running `scripts\check.cmd` without arguments also builds the DLLs and checks their imports and exports. It writes the following files to `dist`.

| File | Purpose |
| --- | --- |
| `ftu-asio.dll` | C++20 ASIO adapter. Its COM class ID differs from the original prototype. |
| `ftu-asio-engine.dll` | Rust streaming engine. At runtime it needs the external x64 libusbK DLL and a compatible device binding. |
| `ftu-asio-test.exe` | Local test executable. Run it beside the ASIO adapter to repeat the Windows checks. |

## What a successful check means

- Rust tests cover the callback layout and rejection of incompatible tables, capture packet validation, packed audio and playback offsets.
- The build checks formatting, Clippy, Windows x64 compilation, libusbK imports and exported entry points.
- The Windows executable tests PCM conversion, fixed playback attenuation, callback boundaries and channel selection using synthetic samples. It loads the adapter directly, creates a COM instance and checks the ASIO configuration and buffer contract.
- Only the full build tests dynamic loading of the ASIO adapter. Hardware qualification is separate.

These checks do not register the driver, load the USB engine into a DAW, change system settings or access a device. Live USB timing, unplug recovery, exclusive ownership, audio quality and analog latency require separate hardware tests. Keep development builds separate from the working prototype.

## Build the installer

Run `scripts\package.cmd` from the repository root. This repeats the regular checks, downloads the [portable WiX 3.14.1 binaries](https://github.com/wixtoolset/wix3/releases/tag/wix3141rtm) into `.local` on first use and verifies the pinned archive hash. Windows Installer must be available for package validation. No product is installed by the build.

The output is `dist\Fast-Track-Ultra-ASIO-0.1.0-x64.zip`. The MSI embeds both project DLLs and uses the existing libusbK runtime as a verified copy source. The ZIP includes the matching development sources, license files and English launchers. See [installation and removal](installation.md).

The build tests simulated USB identities, service and device status, changing GUIDs, inactive or ambiguous paths, conflict and removal conditions, then reads the actual MSI database to verify product identity, file and registry scope and action order. With the interface powered on, run `target\setup\checks-test.exe --inspect` to check this machine without installing. To exercise the adapter directly, put the verified x64 libusbK runtime beside the test executable and the two project DLLs in an isolated folder. Run `ftu-asio-test.exe --inspect` there. It calls ASIO initialization without registering the driver or starting audio. The default tests skip device discovery.

A full install, DAW test, failed-install rollback and uninstall must still be exercised on a disposable Windows system.

Keep the ASIO display name, MSI product ID, class ID, setup checks and launcher product code consistent when preparing a new release. Do not redistribute different builds under the same MSI identity.
