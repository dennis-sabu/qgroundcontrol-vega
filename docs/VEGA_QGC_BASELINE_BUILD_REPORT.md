# VEGA ARIES QGroundControl — Stock Baseline Build & Verification Report

> **Historical snapshot (superseded):** describes the 52-parameter catalog at the time of writing. Current firmware and QGC expose 105 parameters; see ../VEGA_QGC_CLONE_VERIFICATION.md.

Date: 2026-12-08
QGC Repository: `C:\dev\qgc\qgroundcontrol-vega`
VEGA Firmware Repository (read-only): `C:\dev\vega-aries-firmware-nidar-2026`
Branch: `master`
Commit: `2f9ad436085d4874adbd391259c110fc16aa6cbf`
Outcome: **STOCK BASELINE COMPILED AND LAUNCHED SUCCESSFULLY**

---

## 1. Initial Git State & Existing Work Reused

At the start of this session:

- Branch: `master` (tracking `origin/master`)
- `HEAD`: `2f9ad436085d4874adbd391259c110fc16aa6cbf` (`fix(GeoMap): show both sides of the antimeridian`)
- Tracked files: **unmodified** (0 modified, 0 staged, 0 deleted)
- Existing untracked audit/setup reports (preserved untouched):
  - `VEGA_QGC_CLONE_VERIFICATION.md`
  - `VEGA_QGC_WINDOWS_BUILD_REQUIREMENTS.md`
  - `VEGA_QGC_WINDOWS_DEPENDENCY_INSTALL_REPORT.md`
- Existing build directories: none (`build/` and `.cache/` did not exist yet, so CMake configure and compilation ran cleanly from scratch).
- Existing dependency installation reused:
  - Qt `6.12.0` (`msvc2022_64`) at `C:\Qt\6.12.0\msvc2022_64`
  - CMake `4.4.2` at `C:\Program Files\CMake\bin\cmake.exe`
  - Ninja `1.13.2` at `%LOCALAPPDATA%\Microsoft\WinGet\Links\ninja.exe`
  - uv `0.13.13` at `%LOCALAPPDATA%\Microsoft\WinGet\Links\uv.exe`
  - `tools\.venv` with Python `3.12.10` and `just` `1.55.1`
  - Visual Studio Community 2026 `18.7.3` (MSVC `14.51.36231` / `cl.exe` `19.51.36248.0` x64) and Windows SDK `10.0.26100.0`

No source files were modified, no Git branches were switched, no commits/history were rewritten, and the VEGA firmware repository was inspected read-only only.

---

## 2. Build Environment & Tool Versions

| Component | Expected / Required | Verified Version / Path |
|---|---|---|
| Qt | 6.12.0 MSVC 2022 x64 | `6.12.0` (`C:\Qt\6.12.0\msvc2022_64`) |
| CMake | 4.4.2 | `4.4.2` (`C:\Program Files\CMake\bin\cmake.exe`) |
| Ninja | 1.13.2 | `1.13.2` (`%LOCALAPPDATA%\Microsoft\WinGet\Links\ninja.exe`) |
| Visual Studio / MSVC | VS 2026 / MSVC 14.51 | VS Community 2026 `18.7.3` (`18.7.11925.98`), `cl.exe` `19.51.36248.0` x64 |
| Windows SDK | 10.0.26100 | `10.0.26100.0` |
| Python (project venv) | 3.12.10 | `3.12.10` (`tools\.venv\Scripts\python.exe`) |
| uv | 0.13.13 | `0.13.13` (`f213d1e48`) |
| just | 1.55.1 | `1.55.1` (`tools\.venv\Scripts\just.exe`) |
| Git | 2.50.1 | `2.50.1.windows.1` |
| GStreamer | 1.28.9 MSVC x86_64 | `1.28.9` (auto-acquired into `.cache\CPM\gstreamer-win-x86_64-1.28.9\install`) |

Disk and RAM before configure:

- Drive `C:` free space: `46,801,285,120` bytes (`43.59 GiB`, above the `30 GB` minimum gate).
- System RAM: `16,030,588` KiB total (`~15.29 GiB`), `3,784,308` KiB (`~3.61 GiB`) free physical memory before build.

---

## 3. Build Configuration & Exact Commands Used

### Configure Diagnostics Encountered

1. **MinGW GCC on user `PATH`**: The initial `cmake --preset Windows-debug` invocation without `CC`/`CXX` picked `C:\MinGW\bin\gcc.exe` (GNU 6.3.0), which failed C++20 compiler checks.
2. **`cmd.exe` `%PATH%` expansion order**: Setting `PATH` after `call vcvars64.bat` inside a single `cmd /c "..."` command expanded `%PATH%` before `vcvars64.bat` ran, overwriting MSVC's path additions.
3. **Resolution**: Cleared the failed `build\Windows-debug` directory and set `QT_ROOT_DIR`, `CC=cl`, `CXX=cl`, and `PATH` **before** calling `vcvars64.bat` (no QGC source or CMake files were modified).

### Exact Configure Command

```bat
cmd /c "set "QT_ROOT_DIR=C:\Qt\6.12.0\msvc2022_64" && set "CC=cl" && set "CXX=cl" && set "PATH=C:\Program Files\CMake\bin;%LOCALAPPDATA%\Microsoft\WinGet\Links;%PATH%" && call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --preset Windows-debug 2>&1"
```

Key CMake configuration summary (`Windows-debug`):

- Preset: `Windows-debug` (`CMAKE_BUILD_TYPE=Debug`, `Generator=Ninja`)
- Toolchain file: `C:/Qt/6.12.0/msvc2022_64/lib/cmake/Qt6/qt.toolchain.cmake`
- C++ Standard: `C++20` (`QGC_ENABLE_WERROR=ON`, `QGC_BUILD_TESTING=ON`, `QGC_DEBUG_QML=ON`, `QGC_ENABLE_GST_VIDEOSTREAMING=ON`, `QGC_USE_MOCCACHE=ON`, `QGC_UNITY_BUILD=OFF`)
- Version stamped from commit hash (clone has 0 tags): `2f9ad4360` (Git fallback version `0.0.0`)
- Build cache: `none` (`ccache`/`sccache` not installed)
- Configure duration: `1009.4s` (configure) + `10.4s` (generation), exited with code `0`.

### Exact Build Command

```bat
cmd /c "set "QT_ROOT_DIR=C:\Qt\6.12.0\msvc2022_64" && set "CC=cl" && set "CXX=cl" && set "PATH=C:\Program Files\CMake\bin;%LOCALAPPDATA%\Microsoft\WinGet\Links;%PATH%" && call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" && cmake --build --preset Windows-debug --parallel 8 2>&1"
```

---

## 4. GStreamer Acquisition Status

- Automatic acquisition succeeded during configure (`cmake/GStreamer/acquire/Windows.cmake`).
- Downloaded `gstreamer-1.0-msvc-x86_64-1.28.9.exe` and silently installed it into:
  `C:\dev\qgc\qgroundcontrol-vega\.cache\CPM\gstreamer-win-x86_64-1.28.9\install`
- CMake detected:
  - `gstreamer-1.0` `1.28.9`
  - `gstreamer-base-1.0`, `gstreamer-pbutils-1.0`, `gstreamer-rtsp-1.0`, `gstreamer-video-1.0` (`1.28.9`)
  - `QGCGStreamer: version=1.28.9 path=shared root=C:/dev/qgc/qgroundcontrol-vega/.cache/CPM/gstreamer-win-x86_64-1.28.9/install plugins=27/29 auto_downloaded=TRUE libavcodec=61.19.100`
  - `QGCGStreamer: D3D zero-copy GPU path enabled`

---

## 5. Compilation Result, Warnings, and Disk Space

- **Result**: **PASSED** (`Command exited with code 0`, `[2575/2576] Linking CXX executable Debug\QGroundControl.exe; moccache stats`, duration `26m39s`).
- **`QGC_ENABLE_WERROR=ON`**: Kept enabled throughout; **0 warnings** and **0 errors** in QGroundControl source files with MSVC `19.51.36248.0`.
- **Non-fatal build warnings observed**:
  - Third-party CPM targets (`liblzma`, etc.): `cl : Command line warning D9025 : overriding '/W4' with '/W0'`
  - Third-party `liblzma` (`getopt.c`): `C4702: unreachable code` (line 264) and `C4701: potentially uninitialized local variable 'option_index' used` (line 379)
  - `lrelease`: `Warning: dropping duplicate messages` in `qgc_source_{de_DE,ja_JP,ko_KR,pl_PL,ru_RU,tr_TR,uk_UA}.qm`
  - Configure-time advisory notes: `Git.cmake` fallback `0.0.0` (no Git tags in fork), no `ccache`/`sccache`, `Qt6TaskTree`/`Qt6QmlAssetDownloaderPrivate` not installed (optional), `clang-format` not on `PATH` (format target disabled).
- **Executable & Artifacts**:
  - Executable: `C:\dev\qgc\qgroundcontrol-vega\build\Windows-debug\Debug\QGroundControl.exe` (`141,881,344` bytes / `135.3 MiB`)
  - Debug symbols: `build\Windows-debug\Debug\QGroundControl.pdb` (`440,799,232` bytes), `QGroundControl.ilk` (`411,705,900` bytes)
  - QML build-tree config: `build\Windows-debug\Debug\qt.conf` (`QmlImports = C:/dev/qgc/qgroundcontrol-vega/build/Windows-debug/qml`)
- **Disk Usage & Remaining Space**:
  - `build\Windows-debug`: `5,577,067,833` bytes (`5.19 GiB`)
  - `.cache`: `4,046,318,662` bytes (`3.77 GiB`)
  - Remaining free space on `C:`: `33,981,698,048` bytes (`31.65 GiB`)

---

## 6. Runtime Launch Verification

Note on build-tree launch: Because `Windows-debug` is a Ninja build tree (not an installed `cmake --install` bundle), Qt and GStreamer runtime DLLs are not copied next to `Debug\QGroundControl.exe`. Launching directly from `build\Windows-debug\Debug\` requires `C:\Qt\6.12.0\msvc2022_64\bin` and `C:\dev\qgc\qgroundcontrol-vega\.cache\CPM\gstreamer-win-x86_64-1.28.9\install\bin` on `PATH` (plus `GST_PLUGIN_PATH` set to the GStreamer `lib\gstreamer-1.0` directory for build-tree plugin discovery).

### Verification 1 — Boot Test

Command:

```powershell
$env:PATH = "C:\Qt\6.12.0\msvc2022_64\bin;C:\dev\qgc\qgroundcontrol-vega\.cache\CPM\gstreamer-win-x86_64-1.28.9\install\bin;" + $env:PATH
Start-Process -FilePath "build\Windows-debug\Debug\QGroundControl.exe" -ArgumentList "--simple-boot-test --log-output" -Wait -PassThru -NoNewWindow
```

- **Exit code**: `0` (clean startup and teardown).

### Verification 2 — Full GUI Launch

Launched `QGroundControl.exe --log-output --logging:VideoManagerLog:debug,GStreamerLog:debug,QGCApplicationLog:debug,MainLog:debug` with Qt and GStreamer `bin` on `PATH` and `GST_PLUGIN_PATH` configured (no hardware connected, no MAVLink commands sent):

- **Main window**: Created and visible (`HasExited=False`, `MainWindowHandle=3147622`).
- **Qt platform plugin loaded**: `C:\Qt\6.12.0\msvc2022_64\plugins\platforms\qwindowsd.dll`.
- **Qt 6.12.0 DLLs loaded**: `Qt6Cored.dll`, `Qt6Guid.dll`, `Qt6Quickd.dll`, `Qt6QuickControls2d.dll`, `Qt6Quick3Dd.dll`, `Qt6Graphsd.dll`, `Qt6Locationd.dll`, `Qt6Positioningd.dll`, `Qt6Multimediad.dll`, `Qt6SerialPortd.dll`, `Qt6Bluetoothd.dll`, `Qt6HttpServerd.dll`, `Qt6Sensorsd.dll`, `Qt6TextToSpeechd.dll`, `Qt6WebSocketsd.dll`, `Qt6StateMachined.dll`, etc.
- **GStreamer 1.28.9 DLLs & plugins loaded**: `gstreamer-1.0-0.dll`, `gstbase-1.0-0.dll`, `gstapp-1.0-0.dll`, `gstaudio-1.0-0.dll`, `gstvideo-1.0-0.dll`, `gstrtsp-1.0-0.dll`, `gstrtspserver-1.0-0.dll`, `gstd3d11.dll`, `gstd3d12.dll`, `gstvideoconvertscale.dll`, `glib-2.0-0.dll`.
- **Startup stderr log**:
  - `QML debugging is enabled. Only use this in a safe environment.`
  - `Using Qt multimedia with FFmpeg version 9.0.1 LGPL version 2.1 or later` (expected MFT probe messages for AV1/HEVC hardware encoders on host GPU; H264 Encoder MFT available)
  - `Warning: Member enabled of the object QQuickPinchArea overrides a member of the base object.` (Qt/QML property cache note)
  - `Warning: Failed to join multicast group "224.0.0.1" - Comms.UDPLink` (non-fatal UDP multicast bind warning on local network interfaces)
- **Missing DLLs / Qt plugins**: None.

---

## 7. Phase 1 Architecture Findings (QGC & VEGA Firmware)

### QGroundControl Architecture

- **Vehicle Identification & Plugin Dispatch**:
  - `MultiVehicleManager::_vehicleHeartbeatInfo` (`src/Vehicle/MultiVehicleManager.cc`) receives `HEARTBEAT` from `MAV_COMP_ID_AUTOPILOT1` (`1`) and instantiates `Vehicle(link, vehicleId, componentId, firmwareType, vehicleType, this)`.
  - `Vehicle::_commonInit` (`src/Vehicle/Vehicle.cc`) resolves `_firmwarePlugin = FirmwarePluginManager::instance()->firmwarePluginForAutopilot(_firmwareType, _vehicleType)` (`src/FirmwarePlugin/FirmwarePluginManager.cc`), which searches `FirmwarePluginFactoryRegister::instance()->pluginFactories()` by `MAV_AUTOPILOT` (`FirmwareClass_t`) and falls back to base `FirmwarePlugin` if no factory matches.
  - `Vehicle` then immediately constructs `_autopilotPlugin = _firmwarePlugin->autopilotPlugin(this)` before `InitialConnectStateMachine` runs.
- **AutopilotPlugin & VehicleComponents**:
  - `AutoPilotPlugin` (`src/AutoPilotPlugins/AutoPilotPlugin.h`) exposes `QVariantList vehicleComponents` and `bool setupComplete` to QML, plus `prerequisiteSetup(VehicleComponent*)`.
  - Base `FirmwarePlugin::autopilotPlugin()` returns `GenericAutoPilotPlugin` (`src/AutoPilotPlugins/Generic/GenericAutoPilotPlugin.cc`), which only exposes `JoystickComponent`.
  - `VehicleComponent` (`src/AutoPilotPlugins/VehicleComponent.h`) drives each setup card/page via `name`, `iconResource`, `setupSource`, `summaryQmlSource`, `summaryItems`, `requiresSetup`, `setupComplete`, `setupCompleteChangedTriggerList()`, and optional `vehicleConfigJson()` section trees.
- **Vehicle Setup Navigation**:
  - `src/Vehicle/VehicleSetup/VehicleConfigView.qml` builds the Vehicle Setup sidebar from `_activeVehicle.autopilotPlugin.vehicleComponents` (gated by `_fullParameterVehicleAvailable`), plus special panels (`Summary`, `Parameters` -> `SetupParameterEditor.qml`, `Firmware`).
- **ParameterManager & FactSystem**:
  - `ParameterManager` (`src/FactSystem/ParameterManager.h`) manages MAVLink `PARAM_REQUEST_LIST` / `PARAM_REQUEST_READ` / `PARAM_SET` / `PARAM_VALUE` per component ID (`defaultComponentId = -1`), creating `Fact` (`src/FactSystem/Fact.h`) instances backed by `ParameterMetaData` (`src/FirmwarePlugin/ParameterMetaData.h`) loaded by the active `FirmwarePlugin`.
  - `InitialConnectStateMachine` (`src/Vehicle/InitialConnectStateMachine.cc`) executes: `RequestAutopilotVersion` -> `RequestStandardModes` -> `RequestCompInfo` -> `RequestParameters` -> `RequestMission` -> `RequestGeoFence` -> `RequestRallyPoints` -> `SignalComplete`.
  - `AUTOPILOT_VERSION` is decoded in `InitialConnectStateMachine::_handleAutopilotVersionSuccess`: for non-PX4 vehicles, `flight_sw_version` populates firmware version and the 8-byte `flight_custom_version` ASCII string populates `vehicle()->_gitHash`.
- **QML Integration**:
  - Modern Qt 6 declarative registration (`QML_ELEMENT`, `QML_SINGLETON`, `QML_UNCREATABLE`), `Q_PROPERTY` bindings, and `QGC_LOGGING_CATEGORY` logging.

### VEGA ARIES Firmware Identity & Capabilities (Read-Only Inspection)

From `C:\dev\vega-aries-firmware-nidar-2026\comms\mavlink_usb.c`, `comms\sensor_compat.c`, `comms\frame_config.h`, and `feature_status.md`:

- **MAVLink Identity (`HEARTBEAT`)**:
  - `MAV_SYS_ID = 1`, `MAV_COMP_ID_AUTOPILOT1 = 1`
  - `type = MAV_TYPE_QUADROTOR (2)`
  - `autopilot = MAV_AUTOPILOT_GENERIC (0)` (explicitly avoids spoofing `MAV_AUTOPILOT_ARDUPILOTMEGA` or `MAV_AUTOPILOT_PX4`)
  - `custom_mode = 0`; `base_mode = 0` when disarmed (`PreFlight` in generic plugin) or `MAV_MODE_FLAG_SAFETY_ARMED (128)` when armed.
- **`AUTOPILOT_VERSION`**:
  - `capabilities = MAV_PROTOCOL_CAPABILITY_MAVLINK2 | MAV_PROTOCOL_CAPABILITY_PARAM_FLOAT | MAV_PROTOCOL_CAPABILITY_COMMAND_INT`
  - `flight_sw_version = 0x00020000` (`0.2.0`)
  - `flight_custom_version = "ARIES020"` (ASCII, stored by QGC in `Vehicle::_gitHash`)
- **Parameters (`sensor_compat.c`)**:
  - **52 `MAV_PARAM_TYPE_INT32` parameters** (`SENSOR_COMPAT_PARAM_COUNT = 52`), RAM-only (not persisted across reboot).
  - Includes sensor/filter parameters (`GYRO_BIAS_*_MDPS`, `ACCEL_BIAS_*_MG`, `BARO_BASE_PA`, `IMU_*`, `BARO_*`, `CAL_SCHEMA`, `MAG_SUPPORTED`, `CAL_VOLATILE`), board/interface read-only constants (`SYS_CLK_HZ`, `MAVLINK_BAUD`, `GNSS_UART`, etc.), and frame configuration metadata (`FRAME_CLASS` fixed at `1` = Quad; `FRAME_TYPE` `0` = Plus or `1` = X).
- **Commands & Telemetry**:
  - Supports `PARAM_REQUEST_LIST`, `PARAM_REQUEST_READ`, `PARAM_SET`, `MISSION_REQUEST_LIST` (returns `MISSION_COUNT = 0`), `MAV_CMD_REQUEST_MESSAGE`, `MAV_CMD_SET_MESSAGE_INTERVAL`, and `MAV_CMD_REQUEST_AUTOPILOT_CAPABILITIES`.
  - Intentionally returns `MAV_RESULT_DENIED` for arm/disarm and `MAV_RESULT_UNSUPPORTED` for `DO_SET_MODE`, `DO_SET_HOME`, and `PREFLIGHT_REBOOT_SHUTDOWN` (no motor/actuator path in current firmware phase).
  - Telemetry streams: `HEARTBEAT`, `SYS_STATUS`, `SYSTEM_TIME`, `ATTITUDE`, `HIGHRES_IMU`, `SCALED_IMU`, `RAW_IMU`, `GPS_RAW_INT`, `GLOBAL_POSITION_INT`, `RC_CHANNELS`, `RC_CHANNELS_RAW`, `SERVO_OUTPUT_RAW`, `NAMED_VALUE_FLOAT` (30 diagnostic metrics), and `STATUSTEXT`.

### Concise Phase 1 Technical Implementation Outline

1. **VEGA Vehicle Identification Strategy**:
   - Because VEGA currently emits `MAV_AUTOPILOT_GENERIC` in `HEARTBEAT` while `AUTOPILOT_VERSION.flight_custom_version` identifies `"ARIES020"`, `Vehicle` initially binds `FirmwarePlugin` / `GenericAutoPilotPlugin` at construction time.
   - Phase 1 must establish clean VEGA identification without spoofing APM/PX4: either introduce a dedicated VEGA `MAV_AUTOPILOT` identifier in a paired firmware update, or support VEGA plugin selection/promotion in QGC when `MAV_AUTOPILOT_GENERIC` presents `"ARIES..."` in `AUTOPILOT_VERSION` (and/or VEGA-specific parameters such as `CAL_SCHEMA` + `FRAME_CLASS`), with `GenericAutoPilotPlugin` emitting `vehicleComponentsChanged` or rebinding the `FirmwarePlugin`/`AutoPilotPlugin` cleanly.
2. **VEGA `FirmwarePlugin` & `FirmwarePluginFactory`**:
   - Add `src/FirmwarePlugin/VEGA/` (`VEGAFirmwarePluginFactory`, `VEGAFirmwarePlugin`, `VEGAParameterMetaData`) registered with `FirmwarePluginFactoryRegister`.
   - Load VEGA-specific `ParameterMetaData` JSON defining enums, units, descriptions, ranges, and `volatile`/RAM-only notes for all 52 `sensor_compat` parameters (including `FRAME_CLASS` = Quad `1` and `FRAME_TYPE` = Plus `0` / X `1`).
   - Override capabilities (`isCapable`), flight mode strings (`PreFlight` / truthful non-spoofed mode reporting), and `autopilotPlugin(Vehicle*)`.
3. **VEGA `AutoPilotPlugin` & `VehicleComponent` Framework**:
   - Add `src/AutoPilotPlugins/VEGA/` (`VEGAAutoPilotPlugin` subclassing `AutoPilotPlugin`) and initial `VehicleComponent` pages wired into `VehicleConfigView.qml` and `VehicleSummary.qml`.
   - Surface truthful VEGA setup cards/pages matching real firmware capabilities (e.g., VEGA Summary/Overview, Quad Frame Configuration bound to `FRAME_CLASS`/`FRAME_TYPE` Facts via `ParameterManager`, Sensor/Filter Bias & Diagnostics view, and Parameters via `SetupParameterEditor.qml`), while clearly reflecting RAM-only parameter persistence and non-operational motor/arming state.
4. **Unit & QML UI Tests**:
   - Mirror `src/` under `test/` using `UnitTest`/`VehicleTest` and `MockLink` (VEGA flavor) to verify plugin selection, parameter metadata loading, `FRAME_CLASS`/`FRAME_TYPE` Fact validation, and Vehicle Setup component visibility, verified via `just build`, `just lint`, and `just test`.
