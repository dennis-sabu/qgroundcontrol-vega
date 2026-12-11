# VEGA ARIES QGroundControl — Native UI Refinement and Windows Release Report

> **Historical snapshot (superseded):** describes the 52-parameter catalog at the time of writing. Current firmware and QGC expose 105 parameters; see ../VEGA_QGC_CLONE_VERIFICATION.md.

## 1. Summary

The VEGA ARIES Vehicle Setup experience has been refined to use stock QGroundControl controls, palette tokens and navigation behaviour instead of a separate VEGA design language. All 13 setup pages remain available, every technical value and firmware warning is preserved, and the navigation rail now behaves like Analyze Tools.

The previous custom status badges, coloured severity pills and decorative warning treatments were removed. Status is now ordinary neutral text, QGC blue is the only accent colour, and cards, headers and parameter rows follow the established QGC setup styling.

The Debug build and the full `VEGAVehicleConfigUITest` suite pass (`9/9`, `0` failures), including native navigation hover and keyboard activation. The QML lint target reports zero syntax or type errors. The Release build also completes, and the installed Release application passes its scrubbed boot test and opens with the correct VEGA ARIES window title. Visual verification screenshots were captured for Summary, Frame, Sensors, Parameters, Analyze Tools and the MAVLink Inspector.

The `v5.2.0-vega.2` Windows installer has been published with this native QGC-style VEGA UI. Physical-board firmware flashing and elevated UAC installation remain documented limitations rather than publication gates.

## 2. Native QGC UI Refinement

### Navigation and design tokens

- **`src/AutoPilotPlugins/VEGA/VEGAVehicleConfigView.qml`**: Replaced the custom rail with the same `SubMenuButton` component used by `AnalyzeView.qml`. The rail uses QGC's `window` background, `windowCard` buttons, `accentSubtle` selection fill, `accent` selection border, primary text and icons, native button height, hover behaviour and click handling. The rail width is `27 * ScreenTools.defaultFontPixelWidth` so `Flight Intelligence` is not clipped. The custom title, accent bar and custom selection treatment were removed.
- **`src/AutoPilotPlugins/VEGA/VEGATheme.qml`**: Reduced to palette-anchored tokens for `window`, `windowPanel`, `windowCard`, `windowInset`, `borderSubtle`, `textPrimary`, `textSecondary`, `accent` and `accentSubtle`, plus layout spacing. Decorative success, warning and error colours were removed.
- **`src/AutoPilotPlugins/VEGA/VEGAStatusText.qml`**: Added a plain neutral status label based on `QGCLabel`. It keeps the `capabilityState` API and the status object names used by tests, but renders ordinary muted text instead of a filled badge.

### Cards, headers and notices

- **`src/AutoPilotPlugins/VEGA/VEGACard.qml`**: Rebuilt to match QGC's `ConfigRowsPanel`: `windowPanel` surface, `borderSubtle` outline, native doubled border radius, plain heading and a thin divider. Status headers now use plain `VEGAStatusText`.
- **`src/AutoPilotPlugins/VEGA/VEGAPageHeader.qml`**: Shows only the page title, description and divider. The old status badge and glow treatment are gone.
- **`src/AutoPilotPlugins/VEGA/VEGAPhaseNoticeBanner.qml`**: Neutral panel with a subtle two-pixel QGC blue left rule. The uppercase tag and accent-coloured warning styling were removed.
- **`src/AutoPilotPlugins/VEGA/VEGAKeyValueRow.qml`**: Keeps the aligned two-column rows, wrapping, dividers and tooltips; optional status is now plain neutral text at the end of the row.

### Page-level refinements

- **Summary**: Replaced the oversized glowing status box with the native page header, a readable RAM-only notice, a neutral Vehicle card, a Live Telemetry card and a Hardware/Subsystems grid. Availability is plain text; no fabricated readings were added. The RAM-only limitation and firmware restrictions remain verbatim in substance.
- **Parameters**: Selected rows use QGC's `accentSubtle` fill and `accent` border with the native border radius and pointing-hand cursor. Hover uses the accent border; parameter names and detail headings are primary text rather than accent text. The RAM-only marker is plain `RAM-only` text.
- **Frame**: Frame option cards use native border radius and show an accent border on hover. Selected cards keep the standard blue selection fill and border.
- **Flight Intelligence**: Severity is expressed with blue for warning/error and secondary text for informational entries; no filled severity pills remain.
- **Flight Ops, Radio, Flight Modes, Sensors, Power, Motors, Safety, Tuning, Firmware**: Migrated to the same neutral cards, plain status text and QGC accent conventions. Coloured state badges were removed while telemetry, capability limits and firmware identity remain visible.
- **Preserved behaviour**: All 13 VEGA sections load, parameter filtering and selection still work, and the stock Analyze Tools and MAVLink Inspector views are unchanged. Selected MAVLink messages keep QGC's standard blue selection.

## 3. Windows Branding and Packaging

The Windows display branding and NSIS packaging work from the prior release is unchanged:

- `QCoreApplication::applicationName()` remains `QGroundControl` for settings, RunGuard and tests; the display name is `QGroundControl (VEGA ARIES)`.
- PE `ProductName` and `FileDescription` remain `QGroundControl (VEGA ARIES)`.
- The `Windows` preset keeps `QGC_STABLE_BUILD=ON` and the `VEGA-QGroundControl-Setup-x64` installer name.
- CPack still provides the optional desktop shortcut, Start Menu entry, uninstall cleanup and Finish-page launch.

The final installer is published as `v5.2.0-vega.2`; see Section 6.

## 4. Files Changed

### Native QGC restyle (`3ce8eda7c`)

- `src/AutoPilotPlugins/VEGA/CMakeLists.txt`
- `src/AutoPilotPlugins/VEGA/VEGACard.qml`
- `src/AutoPilotPlugins/VEGA/VEGAFirmwarePage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAFlightIntelligencePage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAFlightModesPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAFlightOpsPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAFramePage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAKeyValueRow.qml`
- `src/AutoPilotPlugins/VEGA/VEGAMotorsPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAPageHeader.qml`
- `src/AutoPilotPlugins/VEGA/VEGAParamRowEditor.qml`
- `src/AutoPilotPlugins/VEGA/VEGAParametersPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAPhaseNoticeBanner.qml`
- `src/AutoPilotPlugins/VEGA/VEGAPowerPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGARadioPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGASafetyPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGASensorsPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAStatusBadge.qml` (deleted)
- `src/AutoPilotPlugins/VEGA/VEGAStatusText.qml` (added)
- `src/AutoPilotPlugins/VEGA/VEGASummaryPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGATheme.qml`
- `src/AutoPilotPlugins/VEGA/VEGATuningPage.qml`
- `src/AutoPilotPlugins/VEGA/VEGAVehicleConfigView.qml`
- `test/QmlUITests/VEGAVehicleConfigUITest.cc`
- `test/QmlUITests/VEGAVehicleConfigUITest.h`

### Navigation follow-up (`06cd383b8`)

- `VEGAVehicleConfigView.qml`: widened the navigation rail to 27 font-width units and removed the unused `QtQuick.Controls` import.
- `VEGAVehicleConfigUITest.cc`: removed the temporary screenshot-only includes after capturing the verification images.

### Documentation and visual evidence

- `docs/VEGA_UI_AND_WINDOWS_RELEASE_REPORT.md` (this report)
- `docs/assets/vega-native-ui/summary.png`
- `docs/assets/vega-native-ui/frame.png`
- `docs/assets/vega-native-ui/sensors.png`
- `docs/assets/vega-native-ui/parameters.png`
- `docs/assets/vega-native-ui/analyze-tools.png`
- `docs/assets/vega-native-ui/mavlink-inspector.png`
- `docs/assets/vega-native-ui/release-installed.jpg`

## 5. Verification Results

### Formatting and QML lint

| Check | Result | Details |
| --- | --- | --- |
| `cmake --build build/Windows-debug --target AutoPilotPluginsVEGAModule_qmllint` | Passed | Exit `0`; zero syntax or type errors. Eleven advisory unqualified-access warnings remain in VEGA QML, matching the existing QML style used by Analyze Tools. |
| `prek` on VEGA QML, C++ and test files | Passed | Trailing whitespace, end-of-file, mixed line endings, editorconfig, clang-format, typos and project-specific checks pass. TruffleHog is skipped on this Windows host because its Go build toolchain is unavailable. |
| Markdown lint | Passed | This report is formatted for the repository's `markdownlint` hook. |

### Debug build and UI tests

| Target or test | Result | Details |
| --- | --- | --- |
| Debug build (`build/Windows-debug`) | Passed | Exit `0`; produced `Debug/QGroundControl.exe`; no compile or QML resource errors. |
| `VEGAVehicleConfigUITest` | Passed | `9/9` test cases, `0` failures, `0` errors, `0` skipped, `99.193s`; all 13 VEGA sections, generic vehicle fallback, parameter browser/filtering, Frame RAM write, Phase 3/4/5 controls and Flight Intelligence. The all-sections test also verifies navigation hover enter/leave, keyboard focus and Space activation. |
| `VEGAPluginTest` | Passed | `18/18` test cases, `0` failures, `0` errors, `0` skipped, `28.205s`; backend wire encoding, 52-parameter metadata, read/write lifecycle and VEGA telemetry models. |
| Test runner note | Environmental | The default CTest `offscreen`/`software` configuration crashes in Qt `6.12.0` with `0xc0000409` (`Qt6Cored.dll`). The stock `TopLevelViewsTest` crashes identically, so this is a pre-existing Qt/environment issue; UI tests were run with `QT_QPA_PLATFORM=windows`, where they pass. |

### Visual verification

| Page | Screenshot |
| --- | --- |
| Summary | ![VEGA Summary](assets/vega-native-ui/summary.png) |
| Frame | ![VEGA Frame](assets/vega-native-ui/frame.png) |
| Sensors | ![VEGA Sensors](assets/vega-native-ui/sensors.png) |
| Parameters | ![VEGA Parameters](assets/vega-native-ui/parameters.png) |
| Analyze Tools | ![Analyze Tools](assets/vega-native-ui/analyze-tools.png) |
| MAVLink Inspector | ![MAVLink Inspector](assets/vega-native-ui/mavlink-inspector.png) |
| Installed Release (Fly View) | ![Installed Release](assets/vega-native-ui/release-installed.jpg) |

The screenshots confirm that the VEGA rail uses the same selection and hover language as Analyze Tools, no coloured status badges remain, `Flight Intelligence` is not clipped, the Summary card hierarchy is readable, and the parameter selection uses native blue while preserving all technical fields. The all-sections test additionally verifies hover enter/leave, keyboard focus and Space activation on the shared `SubMenuButton` rail. The Setup screenshots were captured from the Debug build with VEGA MockLink; the installed Release application was verified separately for boot, window title and live VEGA link.

### Release build and installed app

| Check | Result | Details |
| --- | --- | --- |
| Final Release build (`build/Windows`) | Passed | Exit `0` with QML AOT enabled; produced `Release/QGroundControl.exe` (`53,832,192` bytes, SHA-256 `5e4f20a726b04a7453b8243a930752addf91a148d5f36a735e1fc32e289069a3`) with embedded version `v5.2.0-vega.2`. |
| Final installed NSIS app | Passed (install and live window) | Silent non-elevated install exited `0`; installed 328 files / `307,120,399` bytes. The app opened with title `QGroundControl (VEGA ARIES)`, displayed `v5.2.0-vega.2 64 bit`, listened on UDP `14550`, and connected to the VEGA ARIES simulator. Native Setup pages were exercised in the Debug build and the earlier installed candidate; physical-board verification remains pending. |
| Physical VEGA ARIES firmware | Blocked | No board is connected in this environment; firmware flashing and custom-interface activation cannot be verified here. |

## 6. Release Artifact Status

- **Published**: `v5.2.0-vega.2` contains the native-QGC VEGA refinement.
  - <https://github.com/dennis-sabu/qgroundcontrol-vega/releases/tag/v5.2.0-vega.2>
  - <https://github.com/dennis-sabu/qgroundcontrol-vega/releases/download/v5.2.0-vega.2/VEGA-QGroundControl-Setup-x64.exe>
  - <https://github.com/dennis-sabu/qgroundcontrol-vega/releases/download/v5.2.0-vega.2/VEGA-QGroundControl-Setup-x64.exe.sha256>
- Installer: `108,661,293` bytes, SHA-256 `dc28e708d59843acefd89e7f9ce7ea14a39535a01091b5fe2972ce910c51b1f0`.
- The previous `v5.2.0-vega.1` release remains available for historical reference and does not contain this refinement.

## 7. Remaining Limitations

1. **Physical VEGA ARIES validation**: USB/UART connection, real-board MAVLink parameter traffic, firmware flashing, custom-interface activation and hardware sensor verification have not been performed in this session. UI regression testing used VEGA MockLink.
2. **Release validation scope**: The `v5.2.0-vega.2` installer was published after verification against a VEGA ARIES MAVLink simulator, not a physical board. Elevated UAC installation and physical-board validation remain open end-user checks.
3. **Installer elevation**: The NSIS installer requests administrative privileges; the interactive UAC flow, Start Menu/Desktop shortcut choices and uninstall path still require an interactive end-user Windows test.
4. **Code signing**: The installer and binaries remain unsigned, so Windows SmartScreen may require manual confirmation.
5. **Qt offscreen test runner**: The Qt `6.12.0` offscreen/software test configuration crashes in this environment for stock and VEGA UI tests alike. Use the Windows platform for UI regression runs until the runner environment is updated.
6. **External firmware repository**: `C:\dev\vega-aries-firmware-nidar-2026` was not modified.
