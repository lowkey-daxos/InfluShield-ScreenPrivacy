# InfluShield

Screen capture protection for Windows 10/11. (C++17, Win32, GDI+, `WDA_EXCLUDEFROMCAPTURE`).

![InfluShield](docs/dashboard.png)

## What it does

- **Stays out of captures.** Uses the Windows capture-exclusion API, so screenshots
  and recordings see whatever is behind the app instead of the app.
- **Watches for capture tools.** Every 150 ms it checks the running processes
  against 49 known recorders, screen sharers and screenshot tools: OBS, Streamlabs,
  XSplit, Bandicam, Fraps, Camtasia, Action!, Filmora, TeamViewer, AnyDesk, Veyon,
  RustDesk, Snipping Tool, ShareX, Greenshot, Snagit and more.
- **Covers the screen while a recorder is up.** Solid colour, gradient or your own
  image, with opacity, fill mode and an optional caption (still a work in progress).
  Screenshot hotkeys (`PrintScreen`, `Win+Shift+S`) raise the same cover before the
  capture is taken.
- **Replaces the cursor.** A copy that capture can't see, so the pointer doesn't
  leak into the recording either.
- **Global hotkey.** `Ctrl + Shift + S` toggles protection once enabled in Settings.
- **Portable.** A single exe, no installer, no account, no cloud. Settings live in a
  small `InfluShield.ini` file; the log is only written when you create it.

## Requirements

Windows 10 **2004 (build 19041)** or newer, or Windows 11 – the first release with
`WDA_EXCLUDEFROMCAPTURE`. On older builds the app falls back to a black box
(`WDA_MONITOR`).

## Build

Just run **`build.bat`** (double-click or from a terminal). It picks the compiler
automatically:

- Visual Studio (`cl`) when installed,
- otherwise MinGW-w64 (`g++`) from `PATH`.

The result is `InfluShield.exe` in the project folder (static, no extra DLLs or
redistributables). `build.bat clean` removes the build folder and the exe.

### CMake (optional)

```
cmake -S . -B build
cmake --build build --config Release
```

## Project layout

```
build.bat              one-click build (MSVC or MinGW)
CMakeLists.txt         optional CMake build
src/
  app.h                shared types, constants, globals and prototypes
  main.cpp             WinMain and the window procedure
  core.cpp             logging, DPI handling, settings, small helpers
  detection.cpp        watched app list and process scanning
  protection.cpp       capture exclusion, cursor, overlay window
  overlay_render.cpp   draws the full-screen cover
  ui_common.cpp        fonts, palette, drawing helpers, sidebar, title bar
  ui_tabs.cpp          the seven tabs
  actions.cpp          button handling
docs/                  screenshots used by this readme
```

Settings are saved automatically to `InfluShield.ini` next to the exe (or to
`%LOCALAPPDATA%\InfluShield` when that folder is not writable). No log file is
created until you click **Create log file**: that writes `InfluShield-log.txt` and
starts appending for the rest of the session, but does not open it. Once the file
exists the button changes to **Open log file**; **Clear log** removes it again.

## Using it

Run it and protection starts on by default. The pill next to the app name shows the
state:

- **not recording** (green) – the cover is armed and nothing is capturing.
- **unprotected** (amber) – the cover is off. With "Hide app window in capture" on,
  the window is still left out of screenshots and recordings.
- **recording** (red) – a known capture app is running; the whole screen is covered.

The protection switch on the Dashboard and the detection switch on the Detection tab
are linked: turning one on or off does the same to the other. With both off, only the
window itself is kept out of captures; with both on, the whole screen turns black
during a capture.

Tabs: **Dashboard** (status and recent events), **Detection** (running apps and the
watch list), **Log** (everything with timestamps; create the file on demand),
**Overlay** (appearance and live preview), **Settings** (toggles and detection speed),
**Tools** (preview, reset, diagnostics, config folder), **About**.

Settings are saved automatically; the log file is only created when you ask for it.

## How it works

`SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE)` tells Windows to leave the
window out of capture, which covers `PrintWindow`, the Graphics Capture API, Desktop
Duplication and most capture apps people actually use. It is applied whenever "Hide app
window in capture" is on, whatever the switches say: the window is simply missing from
the capture and whatever is behind it shows through.

A timer scans the process list, and when one of the watched executables shows up the
app switches to *recording* and paints a topmost, click-through, layered window across
the virtual screen, so the whole screen turns black in captures. The screenshot
hotkeys are caught by a low-level keyboard hook and raise the same cover before
Windows takes the shot.

## Screenshots

| Detection | Overlay |
| --- | --- |
| ![Detection](docs/detection.png) | ![Overlay](docs/overlay.png) |

| Settings |
| --- |
| ![Settings](docs/settings.png) |

## Privacy

No network code, no telemetry, no accounts. Settings and the log stay on your PC;
the log file is only created when you click **Create log file**.

## Limits

Software can't beat hardware. A capture card, a camera pointed at the monitor or a
tool with kernel-level access can still see the screen. The cover only appears while a
known capture process is running or a screenshot hotkey is caught; something that
isn't on the list and doesn't use those keys won't trigger it.

## License

InfluShield is released under the [MIT License](LICENSE).

## Disclaimer

This software is provided as is, without warranty of any kind. Use it at your own
risk.

InfluShield hides windows and the cursor from screen capture. **Do not use it to
evade workplace or school monitoring, exam proctoring, or any capture you are not
allowed to hide from.** You are responsible for complying with your employer's or
school's policies and with local law. InfluShield is not affiliated with Microsoft
or any other third party.

## Trademarks

Product names and process names are used only to identify the applications being
detected. All trademarks are the property of their respective owners. InfluShield
is not affiliated with, endorsed by, or sponsored by any of them.
