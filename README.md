# InfluShield

Screen capture protection for Windows 10/11. Keeps the app window and the cursor out
of screenshots and recordings, and blacks out the whole capture while a known
recorder is running. One portable folder, no installer and no network code.

**Website:** https://lowkey-daxos.github.io/InfluShield-ScreenPrivacy/

**Download:** [latest release](https://github.com/lowkey-daxos/InfluShield-ScreenPrivacy/releases/latest) · **Requires:** Windows 10 2004+ or Windows 11

<img src="docs/dashboard.png" alt="InfluShield dashboard" width="640">

## What it does

- **Hidden from capture.** `WDA_EXCLUDEFROMCAPTURE` keeps the window out of
  screenshots and recordings, so the capture shows what is behind it.
- **Recorder detection.** Every 150 ms it checks the process list against 49
  known recorders, screen sharers and screenshot tools.
- **Blackout cover.** While a recorder is up, a full-screen `WDA_MONITOR` window
  turns the capture black while your own monitor stays normal. Screenshot hotkeys
  raise the same cover first.
- **Hidden cursor.** The pointer is drawn from a copy that captures cannot see.
- **Global hotkey.** `Ctrl+Shift+S` toggles protection when enabled in Settings.
- **Portable.** No installer, no account, no cloud. Settings live in
  `InfluShield.ini`; the log is only written when you ask for it.

## Download

Grab `InfluShield-4.1.0-win64.zip` from the [latest release](https://github.com/lowkey-daxos/InfluShield-ScreenPrivacy/releases/latest)
and unzip it anywhere. The exes are unsigned, so SmartScreen may ask first:
**More info → Run anyway**.

| File | What it is |
| --- | --- |
| `static\InfluShield.exe` | GUI, runtime linked in. **Start here.** |
| `static\InfluShield-NoGUI.exe` | Tray only, runtime linked in |
| `dynamic\InfluShield.exe` | GUI, smaller, needs the VC++ 2015–2022 x64 runtime |
| `dynamic\InfluShield-NoGUI.exe` | Tray only, smaller, needs the same runtime |

Run one at a time. All four read the same `InfluShield.ini`, so you can configure
the app in the GUI build and then switch to the no-GUI build.

## Using it

The GUI starts with protection on. The pill next to the app name shows the state:
green **not recording**, amber **unprotected**, red **recording**.

Tabs: **Dashboard** (status and recent events), **Detection** (running apps and the
watch list), **Log**, **Overlay**, **Settings**, **Tools**, **About**.

`InfluShield-NoGUI.exe` has no window. Left double-click the tray icon to preview
the cover for 3 seconds; right-click for protection, preview, settings folder, log
and exit. The tooltip shows the current state.

## Build

Windows 10/11 with Visual Studio 2022+ (*Desktop development with C++*) or
MinGW-w64. Run **`build.bat`**; it uses `cl` when available, otherwise `g++`.

| Command | Produces |
| --- | --- |
| `build.bat` | `out\static\` – GUI + no-GUI, static runtime |
| `build.bat dynamic` | `out\dynamic\` – GUI + no-GUI, dynamic runtime |
| `build.bat all` | all four executables |
| `build.bat release` | all four, plus `dist\InfluShield-4.1.0-win64.zip` |
| `build.bat clean` | removes `out\` and `dist\` |

Optional CMake build:

```sh
cmake -S . -B out\cmake
cmake --build out\cmake --config Release
```

Push a tag like `v4.1.0` and CI builds all four, packs the zip and publishes it
with the license, readme, notices and `SHA256SUMS.txt`.

## Files

```
build.bat              one-click build (MSVC or MinGW)
CMakeLists.txt         optional CMake build
scripts/               release packaging
src/core/              protection, detection, overlay and settings
src/gui/               GUI build
src/nogui/             tray-only build
src/res/               icon, version info and manifest
docs/                  screenshots and the website
.github/               CI and release workflows
```

## Limits and legal

Software can't beat hardware. A capture card, a camera pointed at the monitor or a
tool with kernel-level access can still see the screen. Something that isn't on the
watch list and doesn't use the screenshot hotkeys won't trigger the cover.

**Do not use it to evade workplace or school monitoring, exam proctoring, or any
capture you are not allowed to hide from.** You are responsible for complying with
your employer's or school's policies and with local law. InfluShield is not
affiliated with Microsoft or any other third party. Use it at your own risk.

## Privacy

No network code, no telemetry, no accounts. Settings and the log stay on your PC;
the log file is created only when you click **Create log file**. Security reports
are handled privately; see [SECURITY.md](SECURITY.md).

## License

MIT, see [LICENSE](LICENSE). Third-party components are listed in
[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Made by
[lowkey-daxos](https://github.com/lowkey-daxos).

## Trademarks

Product and process names (OBS, TeamViewer, AnyDesk and the rest) are listed only
so the app can recognise them. The mention is not promotion, endorsement or use of
those products. All trademarks are the property of their respective owners, and
InfluShield is not affiliated with, endorsed by, or sponsored by any of them.
