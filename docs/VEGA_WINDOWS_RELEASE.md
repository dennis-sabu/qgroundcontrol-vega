# QGroundControl (VEGA ARIES) — Windows x64 Release

This document describes the standalone Windows x64 Release build and NSIS installer for the custom VEGA ARIES integration in QGroundControl.

## Download

- **GitHub Release**: <https://github.com/dennis-sabu/qgroundcontrol-vega/releases/tag/v5.2.0-vega.2>
- **Installer (`x64`)**: `VEGA-QGroundControl-Setup-x64.exe` (`108,661,293` bytes)
- **Checksum file**: `VEGA-QGroundControl-Setup-x64.exe.sha256`
- **SHA-256**: `dc28e708d59843acefd89e7f9ce7ea14a39535a01091b5fe2972ce910c51b1f0`

Verify the download in PowerShell before installing:

```powershell
Get-FileHash .\VEGA-QGroundControl-Setup-x64.exe -Algorithm SHA256
```

## Build & Toolchain Metadata

| Item | Value |
|---|---|
| Release tag | `v5.2.0-vega.2` |
| Embedded QGC version | `v5.2.0-vega.2` (`64 bit`) |
| Embedded executable | `QGroundControl.exe` (`53,832,192` bytes, SHA-256 `5e4f20a726b04a7453b8243a930752addf91a148d5f36a735e1fc32e289069a3`) |
| CMake preset | `Windows` (`Release`, `QGC_ENABLE_WERROR=ON`, IPO/LTO enabled, `QGC_BUILD_TESTING=OFF`) |
| Qt version | `Qt 6.12.0` (`msvc2022_64`) |
| Compiler / IDE | `MSVC 19.51.36248.0` (Visual Studio 2026 v18.0) |
| Build tools | `CMake 4.4.2`, `Ninja 1.13.2`, `NSIS 3.13` |
| Bundled GStreamer | `1.28.9` (`win-x86_64`, 27 LGPL plugins) |
| Installer package type | Solid LZMA NSIS x64 setup (`RequestExecutionLevel admin`) |
| Packaging result | 327 staged files / `306,964,574` bytes; 328 installed files / `307,120,399` bytes |

The QML AOT cache is enabled. A small GPS QML compatibility fix (`GPSReceiverSerialPort.qml` now uses `currentIndex` rather than the signal `index` parameter) is included so Qt 6.12's QML cache generator compiles the stock GPS page cleanly.

## Supported Environment

- **Operating System**: Windows 10 (64-bit) or Windows 11 (64-bit)
- **Privileges**: Administrator approval (UAC) during installation and uninstallation (installs under `Program Files` and registers system-wide shortcuts and Uninstall entry)
- **Prerequisites for End Users**: None. Qt6 runtime DLLs/plugins/QML modules, MSVC C++ runtime DLLs, and GStreamer runtime libraries/plugins are bundled inside the installer.

## Installation Steps

1. Download `VEGA-QGroundControl-Setup-x64.exe` from the `v5.2.0-vega.2` GitHub Release.
2. Verify the SHA-256 checksum matches `dc28e708d59843acefd89e7f9ce7ea14a39535a01091b5fe2972ce910c51b1f0`.
3. Double-click `VEGA-QGroundControl-Setup-x64.exe`. If Windows SmartScreen warns about an unrecognized publisher (the installer is unsigned), choose **More info** -> **Run anyway**.
4. Approve the Windows UAC prompt.
5. On **Install Options**, choose whether to check **Create QGroundControl Desktop Icon** (optional; system `PATH` remains unmodified by default).
6. Accept or customize the destination directory and Start Menu folder, then complete installation.
7. Launch **QGroundControl** from the Start Menu (`QGroundControl` or `QGroundControl (GPU Safe Mode)` if using software rendering on older GPUs), the optional Desktop shortcut, or the finish-page **Run** checkbox.

## Uninstallation Steps

1. Open Windows **Settings -> Apps -> Installed apps** (or **Control Panel -> Programs and Features**), locate **QGroundControl (VEGA ARIES)**, and choose **Uninstall** (or run `QGroundControl-Uninstall.exe` inside the installation directory).
2. Silent automated uninstall command (preserving user settings with `-LEAVE_DATA=1`):

   ```powershell
   & "C:\Program Files\QGroundControl\QGroundControl-Uninstall.exe" /S -LEAVE_DATA=1
   ```

3. Without `-LEAVE_DATA=1`, the uninstaller also removes stored application settings/logs along with `bin\QGroundControl.exe`, shortcuts, crash-dump registry keys, and the HKLM Uninstall registration.

## Verification

- The `.sha256` file matches the published installer hash.
- The staged `bin\QGroundControl.exe` hash matches `build/Windows/Release/QGroundControl.exe`.
- The payload contains the Qt 6.12 runtime, QML modules, GStreamer runtime/plugins, `vc_redist.x64.exe`, and the native VEGA markers (`VEGAStatusText`, `VEGAVehicleConfigView`, `VEGASummaryPage`).
- The final installer was silently installed to a temporary directory without elevation (`__COMPAT_LAYER=RunAsInvoker`) and exited `0` with 328 files present.
- The installed app launched with title `QGroundControl (VEGA ARIES)`, displayed `v5.2.0-vega.2 64 bit` in the tool selector, listened on UDP `14550`, and connected to a VEGA ARIES MAVLink simulator with the native VEGA vehicle identity.
- The non-elevated uninstaller test removed the installed payload and returned `0`; per-machine registry and shortcut cleanup follow the normal elevated installation path.

## Known Limitations

- **RAM-Only VEGA Parameters**: All 105 VEGA ARIES parameters currently live in volatile firmware RAM and reset to firmware defaults on reboot or power cycle. PID and mixer parameters are visible but read-only because this firmware build has no active flight-control or motor-output path.
- **Firmware Capability Boundaries**: Arming, flight mode switching, motor/ESC test outputs, non-volatile flash parameter storage, runtime MAVLink sensor/radio calibration, geofence, RTL, and onboard mission execution are not implemented in the current `ARIES020` firmware and remain intentionally disabled in the UI.
- **Unsigned Installer**: No Authenticode code-signing certificate is applied in this release.
- **Elevated Verification Scope**: The installer requests administrator privileges. The default Program Files/UAC installation and elevated uninstallation could not be run unattended in the non-elevated build shell; they remain an interactive end-user test.
- **Physical VEGA ARIES Board**: USB/UART connection, firmware flashing, custom-interface activation, and on-hardware verification remain pending. The installed-app verification used a VEGA ARIES MAVLink simulator.
