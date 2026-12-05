#pragma once

#define _WIN32_WINNT 0x0A00
#define OEMRESOURCE
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <tlhelp32.h>
#include <string>
#include <vector>
#include <cwchar>
#include <cmath>
#include <cstdarg>
#include <algorithm>
#include <memory>
#include <utility>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#undef small

// Shared header of the two builds.
//
//   src/core/*.cpp   protection, detection, overlay, settings - UI-free
//   src/gui/*.cpp    the windowed app            (includes core.h + ui.h)
//   src/nogui/*.cpp  the tray-only app           (includes core.h)
//
// Nothing in src/core or src/nogui may depend on a gui/ file, so everything
// they need has to be declared here. Anything that is only about drawing or
// the main window belongs in src/gui/ui.h instead.

inline constexpr const wchar_t* kAppName    = L"InfluShield";
inline constexpr const wchar_t* kAppVersion = L"4.1.1";

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR 0x00000001
#endif

constexpr UINT HOTKEY_ID = 1, TIMER_DETECT = 2, TIMER_PREVIEW = 3, TIMER_TOPMOST = 4, TIMER_SCREENSHOT = 5, TIMER_SHOTEND = 6;

struct Settings {
    bool autoStart = true;
    bool hotkeyEnabled = false;
    bool alwaysOnTop = true;
    bool detectionEnabled = true;
    bool hideOnCapture = true;
    bool hideCursor = true;
    int  detectIntervalMs = 150; // how often we scan for capture apps (ms).
};

struct DetectedApp { std::wstring name; DWORD pid; };

// overlay look, saved to the ini.
struct OverlayCfg {
    int  mode = 0;          // 0 = solid, 2 = gradient; an image wins.
    int  swatch = 0;        // selected swatch.
    int  opacity = 100;     // 0-100%.
    int  fit = 0;           // 0 = fill, 1 = stretch, 2 = center
    bool showText = false;
    int  textPreset = 0;
    std::wstring imagePath;
};

enum class LogLevel { Info = 0, Ok = 1, Warn = 2, Error = 3, Capture = 4 };
struct LogEntry {
    SYSTEMTIME t; LogLevel lv; std::wstring msg;
    // cached wrapped height for log lines.
    mutable REAL wrappedW = -1;
    mutable REAL wrappedH = 0;
};

struct MonitoredApp { const wchar_t* exe; int kind; };
struct Swatch { const wchar_t* name; BYTE r, g, b; };

extern Settings g_settings;
extern OverlayCfg g_ov;

extern ULONG_PTR g_gdiplusToken;
extern HWND g_hWnd;
extern HWND g_overlayWnd;
extern bool g_cursorHidden;
extern bool g_protected;

extern std::vector<DetectedApp> g_detectedApps;
extern std::vector<DetectedApp> g_shotApps;
extern bool g_captureActive;
extern bool g_overlayPreview;
extern bool g_screenshotCover;    // temporary cover raised by a screenshot hotkey.
extern bool g_overlayForceOpaque; // WDA_MONITOR failed: fall back to an on-screen cover.

extern DWORD g_lastAffinityError;
extern DWORD g_lastAppliedAffinity;

extern std::vector<LogEntry> g_log;
extern HHOOK g_keyHook;
extern bool g_detectionPrimed;
extern bool g_detectionChanged;

// the log tab scrolls this; core only keeps the position stable, so it lives here.
extern int g_logScroll;

extern Gdiplus::Image* g_ovImage;

extern const MonitoredApp kMonitoredApps[];
extern const int kMonitoredCount;
extern const Swatch kSwatches[8];
extern const wchar_t* kOvTextPresets[3];

// logging, settings, platform helpers
void LogAdd(LogLevel lv, const std::wstring& msg);
void LogF(LogLevel lv, const wchar_t* fmt, ...);
void LogToggle(const wchar_t* name, bool on);
void LogCaptureEvent(const wchar_t* source, const wchar_t* detail, const std::wstring& key);
LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wp, LPARAM lp);

void AddRoundedRect(GraphicsPath& p, const RectF& r, REAL rad);
std::wstring GetWindowsVersion();
bool OsSupportsExcludeFromCapture();
RECT MonitorWorkArea(HMONITOR mon);
UINT DpiOf(HWND h);
UINT MonitorDpiAt(POINT pt);
void EnableDpiAwareness();

void LoadSettings();
void SaveSettings();
std::wstring GetIniPath();
std::wstring GetLogPath();
bool LogFileExists();
bool CreateLogFile();
void ClearLogFile();
int OvMode();

// detection
void DetectCaptureApps();
std::wstring JoinDetected(size_t maxShow);

// protection, overlay, cursor
bool IsCoverArmed();
void UpdateOverlay();
void CreateOverlayWindow();
void DestroyOverlayWindow();
bool SetCaptureProtection(HWND h);
void ShowScreenshotCover();
void EndScreenshotCover();
const wchar_t* AffinityName(DWORD a);
void ToggleProtection(HWND h, const wchar_t* src = L"");
void ApplyHotkey();
void HideSystemCursor();
void ShowSystemCursor();
void RenderOverlay();

// shared control logic (used by the GUI buttons and by the tray menu)
void SetDetection(HWND h, bool on);
void LoadOverlayImage();
