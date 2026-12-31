# Install and remove Fast Track Ultra ASIO 0.1.0

The experimental ZIP includes an illustrated, printable **Installation.html** guide and a plain-text **START-HERE.txt**. Open the guide after extracting the entire archive. You do not need a compiler.

## Before installation

- Use the original desktop Fast Track Ultra with Windows 11 x64 and a 64-bit ASIO application.
- Connect and power on just one unit. You need administrator approval for setup.
- Close all audio applications and turn headphone and monitor levels down.

## Set up USB with Zadig

**Already using libusbK on Interface 0?** Skip Zadig and [install ASIO](#install-and-test). You normally only need the USB step once per PC. Leave a working driver in place when updating ASIO or reconnecting the interface.

1. In Device Manager, find the Fast Track Ultra. Under **Properties → Details → Hardware Ids**, look for `USB\VID_0763&PID_2080&MI_00`. Under **Details → Service**, check for `libusbK`. If it is already present but Windows shows a warning, check the device error before proceeding.
2. If libusbK is missing, [download Zadig from its official site](https://zadig.akeo.ie/). The ASIO ZIP does not include Zadig. Run the downloaded executable directly and approve the administrator prompt. Zadig itself needs no installation. Choose **Options → List All Devices**.
3. Select the Fast Track Ultra **Interface 0** entry. Check all three USB ID fields in order — **0763 / 2080 / 00**. Stop if the last field is blank, the numbers differ or you cannot identify the entry. Never select the USB composite parent, a different interface or another device.
4. Choose **libusbK** as the target and click **Install Driver**. If Zadig offers **Replace Driver**, proceed only if you intend to replace the current driver for that function. Applications using it may stop working. Keep the original driver details for recovery.
5. Close Zadig. Verify that Device Manager shows **libusbK** on Interface 0 with no warning. If Windows blocks it, stop. Keep signature enforcement, Secure Boot and memory integrity enabled.

Zadig is a separate USB setup tool. It can add a [locally generated certificate](https://github.com/pbatard/libwdi/wiki/Certification-Practice-Statement) to Windows trust stores. Our ASIO package does not run Zadig, change certificates or require a custom GUID. A fresh Windows installation or removal of the USB driver may require this step again. If Windows blocks the kernel driver, repeating the certificate step may not help.

## Install and test

1. Choose **Extract All** in File Explorer. Open **Install.cmd** and press **Y**. This build is unsigned. Only continue if you trust its origin and Windows permits the installation.
2. Open **Settings → Audio Devices** in Waveform or **Setup → Sound Card** in OpenMPT. Select **Fast Track Ultra ASIO 0.1.0** at **48000 Hz** and **96 samples**. Use one application at a time.
3. In Waveform, select **Instrument 1** on a mono track. Enable software monitoring and route to outputs 1/2. Listen through headphones 1 at low volume and replay a short recording. Muting software monitoring helps identify an existing direct hardware route.

**Missing libusbK.dll?** Setup checks the extracted folder, Windows System32 and the directory of a registered prototype. It copies a verified x64 DLL into its own folder. If needed, obtain the [official libusbK 3.1.0.0 binary archive](https://sourceforge.net/projects/libusbk/files/libusbK-release/3.1.0.0/), extract `bin/dll/amd64/libusbK.dll` beside `FTU-ASIO-x64.msi` and retry. Leave Windows folders unchanged.

The versioned driver appears inside ASIO applications. It adds no Windows system audio or MIDI ports. More details are available in the [Waveform user guide](https://assets.tracktion.com/pdf/2024/waveform8-user-guide.pdf#page=39) and [OpenMPT sound card manual](https://wiki.openmpt.org/Manual%3A_Setup/Soundcard).

## Remove

Close audio applications. Open **Settings → Apps → Installed apps → Fast Track Ultra ASIO 0.1.0 → Uninstall** or double-click **Uninstall.cmd** and press **Y**. Approve the Windows prompt. The device may be unplugged. Rescan the audio devices and verify that the versioned entry is gone. The unversioned prototype should remain available if it was previously installed.

Removing ASIO leaves the USB driver and any certificates created by Zadig in place. It does not restore a driver replaced with Zadig.

If setup reports a conflict, keep the error code and log. Do not delete files or registry entries manually. Remove personal data before sharing a log excerpt.
