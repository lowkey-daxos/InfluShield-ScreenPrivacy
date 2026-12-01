# InfluShield

Screen capture protection for Windows 10/11. C++17, Win32, GDI+,
`WDA_EXCLUDEFROMCAPTURE` and `WDA_MONITOR`.

InfluShield ships as **four executables**: two interfaces (GUI and no-GUI) times
two runtime flavours (static and dynamic). Pick the interface you want and the
runtime that fits your machine.

![InfluShield](docs/dashboard.png)

## GUI or no-GUI, static or dynamic

| | **GUI**<br>`InfluShield.exe` | **No-GUI**<br>`InfluShield-NoGUI.exe` |
| --- | --- | --- |
| What it is | Full windowed app with dashboard, detection list, log, overlay and settings tabs | Tray icon only; no window at all |
| How you control it | The window, plus the optional `Ctrl+Shift+S` hotkey | Tray menu, plus the optional `Ctrl+Shift+S` hotkey |
| What you see on screen | The app window and the cover preview | Nothing except the tray icon |
| Best for | Setting things up and watching the log | Running in the background |

| | **Static**<br>`static\` folder | **Dynamic**<br>`dynamic\` folder |
| --- | --- | --- |
| C/C++ runtime | Linked into the exe (`/MT` or `-static`) | Loaded from the VC++ redistributable (`/MD`) |
| Works on a clean Windows | Yes | Only with the [Microsoft Visual C++ 2015–2022 x64 Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) |
| File size | Larger | Roughly 40 % smaller |
| Recommended for | The release download and normal use | Embedding, or machines that already have the runtime |

So the four files are:

```
static\InfluShield.exe              GUI + static runtime
static\InfluShield-NoGUI.exe        no-GUI + static runtime
dynamic\InfluShield.exe             GUI + dynamic runtime
dynamic\InfluShield-NoGUI.exe       no-GUI + dynamic runtime
```

**Start with `static\`** – those exes carry everything they need. Choose
`dynamic\` only when you know the VC++ runtime is installed or you want to ship it
yourself. All four read the same `InfluShield.ini`, so you can configure the app
in the GUI build and then switch to the no-GUI build. Run one at a time.

## What it does

- **Keeps the app window out of captures.** Uses
  `SetWindowDisplayAffinity(..., WDA_EXCLUDEFROMCAPTURE)`, so screenshots and
  recordings see whatever is behind the window instead of the window itself.
- **Watches for capture tools.** Every 150 ms it checks the running processes
  against 49 known recorders, screen sharers and screenshot tools: OBS,
  Streamlabs, XSplit, Bandicam, Fraps, Camtasia, Action!, Filmora, TeamViewer,
  AnyDesk, Veyon, RustDesk, Snipping Tool, ShareX, Greenshot, Snagit and more.
- **Blacks out captures while a recorder is up.** A full-screen `WDA_MONITOR`
  window turns recordings and screenshots black while your own monitor keeps
  showing the normal desktop. Screenshot hotkeys (`PrintScreen`, `Win+Shift+S`)
  raise the same cover before the capture is taken.
- **Replaces the cursor.** A copy that capture can't see, so the pointer doesn't
  leak into the recording either.
- **Global hotkey.** `Ctrl+Shift+S` toggles protection once enabled in Settings.
- **Portable.** No installer, no account, no cloud. Settings live in a small
  `InfluShield.ini`; the log is only written when you ask for it.

## Requirements

Windows 10 **2004 (build 19041)** or newer, or Windows 11 – the first release with
`WDA_EXCLUDEFROMCAPTURE`. On older builds the app falls back to `WDA_MONITOR`
(black box) for window hiding. The full-screen cover itself uses `WDA_MONITOR`,
which is available on Windows 7 and newer.

## Build

Just run **`build.bat`** (double-click or from a terminal). It picks the compiler
automatically:

- Visual Studio (`cl`) when installed – static uses `/MT`, dynamic uses `/MD`,
- otherwise MinGW-w64 (`g++`) from `PATH` – static links `-static`, dynamic links
  the MinGW runtime DLLs and copies them next to the exe.

| Command | Produces |
| --- | --- |
| `build.bat` | `out\static\` – GUI + no-GUI, static runtime |
| `build.bat static` | same as above |
| `build.bat dynamic` | `out\dynamic\` – GUI + no-GUI, dynamic runtime |
| `build.bat all` | all four executables |
| `build.bat static gui` | GUI only, static runtime |
| `build.bat static nogui` | no-GUI only, static runtime |
| `build.bat dynamic gui` | GUI only, dynamic runtime |
| `build.bat dynamic nogui` | no-GUI only, dynamic runtime |
| `build.bat release` | all four, plus `dist\InfluShield-<version>-win64.zip` |
| `build.bat clean` | removes `out\` and `dist\` |

After a build the tree looks like this – nothing is written into the project
folder itself:

```
out\
  static\
    InfluShield.exe              GUI, runtime linked in
    InfluShield-NoGUI.exe        tray only, runtime linked in
  dynamic\
    InfluShield.exe              GUI, needs the VC++ redistributable
    InfluShield-NoGUI.exe        tray only, needs the VC++ redistributable
  obj\                           intermediate object files
```

`out\` and `dist\` are ignored by git, so the repository stays source-only.

### Static vs dynamic

| | static (`/MT`) | dynamic (`/MD`) |
| --- | --- | --- |
| Runtime | linked into the exe | `MSVCP140.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll` |
| GUI exe | about 446 KB | about 307 KB |
| No-GUI exe | about 370 KB | about 238 KB |
| Runs on a clean Windows | yes | only with the VC++ 2015–2022 x64 Redistributable |
| Recommended for | the release download | embedding, or when the runtime is already installed |

The static build is the default because it is the one that always works.

### CMake (optional)

```
cmake -S . -B out\cmake
cmake --build out\cmake --config Release
```

Four targets, same output folders: `InfluShieldStatic`, `InfluShieldNoGuiStatic`,
`InfluShieldDynamic`, `InfluShieldNoGuiDynamic`.

## Releases

A tag like `v4.1.0` publishes `InfluShield-4.1.0-win64.zip`:

```
InfluShield-4.1.0-win64\
  static\
    InfluShield.exe
    InfluShield-NoGUI.exe
  dynamic\
    InfluShield.exe
    InfluShield-NoGUI.exe
  LICENSE.txt
  README.md
  THIRD_PARTY_NOTICES.txt
  SHA256SUMS.txt           one line per exe, e.g. "static/InfluShield.exe"
```

CI builds all four with `build.bat all` and packs them with
`scripts/package-release.ps1` – the same script `build.bat release` runs locally,
so a zip you make yourself and a released zip are identical.

## Project layout

```
build.bat              one-click build (MSVC or MinGW), static + dynamic
CMakeLists.txt         optional CMake build, the same four executables
scripts/
  package-release.ps1  packs out\ into dist\InfluShield-<version>-win64.zip
src/
  core.h               shared types, state and core API for both interfaces
  core/                protection, detection, overlay and settings - no UI
    core.cpp           logging, DPI helpers, settings, small helpers
    control.cpp        SetDetection, overlay image, log helper
    detection.cpp      watched app list and process scanning
    protection.cpp     capture exclusion, cursor, overlay window
    overlay_render.cpp layered cover state and the black paint
    overlay_style.cpp  palette and image used by the GUI preview
  gui/                 linked only into InfluShield.exe
    ui.h               window layout, drawing API and GUI-only state
    main.cpp           WinMain and the window procedure
    window.cpp         DPI metrics, window chrome, always-on-top
    ui_common.cpp      fonts, palette, drawing helpers, sidebar, title bar
    ui_tabs.cpp        the seven tabs
    actions.cpp        button handling, protection test
  nogui/               linked only into InfluShield-NoGUI.exe
    nogui.h            what the two files below share
    main.cpp           hidden window + message loop, tray menu handling
    tray.cpp           tray icon, menu and tooltip
  res/                 icon, version info (.rc) and the application manifest
docs/                  screenshots used by this readme
```

`src/core` and `src/nogui` only include `core.h`; anything that is about drawing
or the main window lives in `src/gui/ui.h`. That keeps the no-GUI build free of
the UI code instead of just hiding it.

Settings are saved automatically to `InfluShield.ini` next to the exe (or to
`%LOCALAPPDATA%\InfluShield` when that folder is not writable). No log file is
created until you click **Create log file**: that writes `InfluShield-log.txt` and
starts appending for the rest of the session, but does not open it. Once the file
exists the button changes to **Open log file**; **Clear log** removes it again.

## Using the GUI build

Run `InfluShield.exe` and protection starts on by default. The pill next to the
app name shows the state:

- **not recording** (green) – the cover is armed and nothing is capturing.
- **unprotected** (amber) – the cover is off. With "Hide app window in capture" on,
  the window is still left out of screenshots and recordings.
- **recording** (red) – a known capture app is running; the capture is blacked out
  while your monitor stays normal.

The protection switch on the Dashboard and the detection switch on the Detection tab
are linked: turning one on or off does the same to the other. With both off, only the
window itself is kept out of captures; with both on, the whole capture turns black
while the monitor keeps showing the normal desktop.

Tabs: **Dashboard** (status and recent events), **Detection** (running apps and the
watch list), **Log** (everything with timestamps; create the file on demand),
**Overlay** (cover appearance; locked to black for now), **Settings** (toggles and
detection speed), **Tools** (preview, reset, diagnostics, config folder), **About**.

Settings are saved automatically; the log file is only created when you ask for it.

## The no-GUI build

`InfluShield-NoGUI.exe` is the same protection with no window at all. Start it and
a tray icon appears; there is nothing else on screen until a capture starts.

- **Left double-click** the icon: the cover shows for 3 seconds, so you can see it
  works.
- **Right-click** the icon: *Protection and detection* (same linked switch as the
  GUI), *Preview the cover (3 s)*, *Open settings folder*, *Save log file*, *Exit*.
- The tooltip reads *armed, waiting*, *capture covered with black* or
  *protection off*.
- The log stays in memory like in the GUI build. *Save log file* writes
  `InfluShield-log.txt` and the item then reads *Open log file*.

It reads the same `InfluShield.ini` as the GUI build, so the shared settings carry
over. `Ctrl+Shift+S` works when the hotkey is enabled in the settings file. Only
one no-GUI instance can run at a time; the GUI and the no-GUI build are separate
processes, so run one or the other.

The no-GUI build has no app window to hide, so the full-screen capture cover is its
whole protection.

## How it works

`SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE)` tells Windows to leave the
window out of capture, which covers `PrintWindow`, the Graphics Capture API, Desktop
Duplication and most capture apps people actually use. It is applied whenever "Hide app
window in capture" is on, whatever the switches say: the window is simply missing from
the capture and whatever is behind it shows through.

A timer scans the process list, and when one of the watched executables shows up the
app switches to *recording* and raises a topmost, click-through, layered window across
the virtual screen. That window is a normal desktop window on your monitor (layered
almost fully transparent, so you see no change) and
`SetWindowDisplayAffinity(..., WDA_MONITOR)` makes every capture see it as a solid
black rectangle. The screenshot hotkeys are caught by a low-level keyboard hook and
raise the same cover before Windows takes the shot.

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

This software is provided as is, without warranty of any kind. Use at your own risk.

InfluShield hides windows and the cursor from screen capture. **Do not use it to
evade workplace or school monitoring, exam proctoring, or any capture you are not
allowed to hide from.** You are responsible for complying with your employer's or
school's policies and with local law. InfluShield is not affiliated with Microsoft
or any other third party.

## Trademarks

Product names and process names are used only to identify the applications being
detected. All trademarks are the property of their respective owners. InfluShield
is not affiliated with, endorsed by, or sponsored by any of them.
