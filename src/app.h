// InfluShield - shared declarations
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

// ---------- app identity ----------
inline constexpr const wchar_t* kAppName    = L"InfluShield";
inline constexpr const wchar_t* kAppVersion = L"4.0";

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR 0x00000001
#endif

// ---------- layout constants ----------
constexpr int WIN_W = 1000, WIN_H = 616, TITLEBAR_H = 44, SIDEBAR_W = 220, PAD = 32;
constexpr double UI_SCALE = 1.08;   // design -> window scale at 96 dpi
constexpr UINT HOTKEY_ID = 1, TIMER_DETECT = 2, TIMER_PREVIEW = 3, TIMER_TOPMOST = 4;

// Real scale: UI_SCALE * dpi / 96, clamped so the window always fits the work area.
extern double g_uiScale;
extern int    g_winW;
extern int    g_winH;

// ---------- app types ----------
enum class Tab { Dashboard = 0, Detection = 1, Log = 2, Overlay = 3, Settings = 4, Tools = 5, About = 6 };
constexpr int TAB_COUNT = 7;
enum class TestState { None, Pass, Fail };

struct Settings {
    bool autoStart = true;
    bool hotkeyEnabled = false;
    bool alwaysOnTop = true;
    bool detectionEnabled = true;
    bool hideOnCapture = true;
    bool hideCursor = true;
    int  method = 0;
    int  detectIntervalMs = 150; // how often running capture apps are scanned (ms)
};

struct DetectedApp { std::wstring name; DWORD pid; };

// Overlay appearance settings (saved and used by the real overlay)
struct OverlayCfg {
    int  mode = 0;          // colour style: 0 = solid color, 2 = gradient (an attached image always wins)
    int  swatch = 0;        // color swatch index
    int  opacity = 100;     // 0-100 %
    int  fit = 0;           // 0 = fill, 1 = stretch, 2 = center
    bool showText = false;
    int  textPreset = 0;
    std::wstring imagePath;
};

enum class LogLevel { Info = 0, Ok = 1, Warn = 2, Error = 3, Capture = 4 };
struct LogEntry {
    SYSTEMTIME t; LogLevel lv; std::wstring msg;
    // Cached wrapped height for the Log tab (recomputed only when the box width changes).
    mutable REAL wrappedW = -1;
    mutable REAL wrappedH = 0;
};

struct MonitoredApp { const wchar_t* exe; int kind; };
struct Swatch { const wchar_t* name; BYTE r, g, b; };
struct Hit { RECT r; int id; };

struct UiFonts {
    FontFamily ff, mono;
    Font h1, big, h2, bold, body, smallF, tiny, sec, pill, logF;
    UiFonts()
        : ff(L"Segoe UI"), mono(L"Consolas"),
          h1(&ff, 26, FontStyleBold, UnitPixel),
          big(&ff, 21, FontStyleBold, UnitPixel),
          h2(&ff, 16, FontStyleBold, UnitPixel),
          bold(&ff, 14, FontStyleBold, UnitPixel),
          body(&ff, 14, FontStyleRegular, UnitPixel),
          smallF(&ff, 13, FontStyleRegular, UnitPixel),
          tiny(&ff, 12, FontStyleRegular, UnitPixel),
          sec(&ff, 12, FontStyleBold, UnitPixel),
          pill(&ff, 12, FontStyleBold, UnitPixel),
          logF(&mono, 13, FontStyleRegular, UnitPixel) {}
};

// ---------- control IDs ----------
enum : int {
    H_NONE = 0,
    H_TAB0 = 100,                       // 100..106
    H_TOGGLE = 200, H_GOTO_LOG, H_DET_TOGGLE, H_REFRESH, H_DET_SHOWALL, H_LOG_CLEAR, H_LOG_OPEN,
    H_SET_AUTO = 300, H_SET_HOTKEY, H_SET_TOP, H_SET_DETECT, H_SET_HIDEWIN, H_SET_HIDECUR,
    H_METHOD0 = 320,                    // 320..322
    H_DETSPD0 = 330,                    // 330..332
    H_TOOL_PREVIEW = 400, H_TOOL_RESET, H_TOOL_FOLDER, H_TOOL_COPYDIAG,
    H_OV_STYLE0 = 500,                  // 500..501 (solid color / gradient)
    H_OV_SWATCH0 = 510,                 // 510..517
    H_OV_IMGPICK = 520, H_OV_IMGCLEAR,
    H_OV_FIT0 = 530,                    // 530..532
    H_OV_TEXTCHK = 540, H_OV_TEXTSEL, H_OV_SLIDER
};

// ---------- globals ----------
extern ULONG_PTR g_gdiplusToken;
extern HWND g_hWnd;
extern HWND g_overlayWnd;
extern bool g_cursorHidden;
extern Tab  g_tab;
extern bool g_protected;
extern Settings g_settings;
extern OverlayCfg g_ov;

extern std::vector<DetectedApp> g_detectedApps;
extern std::vector<DetectedApp> g_shotApps;
extern bool g_captureActive;
extern bool g_showAllMonitored;
extern int  g_detScroll;
extern bool g_overlayPreview;

extern std::wstring g_testResult;
extern TestState g_testState;

extern DWORD g_lastAffinityError;
extern DWORD g_lastAppliedAffinity;

extern std::vector<LogEntry> g_log;
extern int g_logScroll;
extern HHOOK g_keyHook;
extern bool g_detectionPrimed;
extern bool g_detectionChanged;

extern std::vector<Hit> g_hits;
extern int  g_hoverId;
extern RECT g_closeRect, g_minRect;
extern bool g_hoverClose, g_hoverMin;
extern bool g_dragSlider;
extern int  g_sliderX, g_sliderW;
extern Gdiplus::Image* g_ovImage;

extern const MonitoredApp kMonitoredApps[];
extern const int kMonitoredCount;
extern const Swatch kSwatches[8];
extern const wchar_t* kOvTextPresets[3];

// palette
extern const Color kText, kSub, kGreen, kRed, kAmber, kPanel, kPanel2;

// ---------- core: log / helpers / DPI / persistence ----------
void LogAdd(LogLevel lv, const std::wstring& msg);
void LogF(LogLevel lv, const wchar_t* fmt, ...);
void LogCaptureEvent(const wchar_t* source, const wchar_t* detail, const std::wstring& key);
LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wp, LPARAM lp);

void AddRoundedRect(GraphicsPath& p, const RectF& r, REAL rad);
bool IsWindows11();
std::wstring GetWindowsVersion();
bool OsSupportsExcludeFromCapture();
void ApplyModernLook(HWND h);
void ApplyWindowShape(HWND h);

RECT MonitorWorkArea(HMONITOR mon);
void UpdateUiMetrics(UINT dpi, HMONITOR mon);
UINT DpiOf(HWND h);
UINT MonitorDpiAt(POINT pt);
void EnableDpiAwareness();
void ClampToWorkArea(HWND h);

void LoadSettings();
void SaveSettings();
std::wstring GetIniPath();
std::wstring GetLogPath();
bool LogFileExists();
bool CreateLogFile();
void ClearLogFile();
int OvMode();

// ---------- detection ----------
void DetectCaptureApps();
std::wstring JoinDetected(size_t maxShow);

// ---------- protection ----------
bool IsProtectionActive();
void UpdateOverlay();
void CreateOverlayWindow();
void DestroyOverlayWindow();
bool SetCaptureProtection(HWND h, bool protectionEnabled);
const wchar_t* AffinityName(DWORD a);
void ToggleProtection(HWND h, const wchar_t* src = L"");
void ApplyHotkey();
void ApplyAlwaysOnTop(HWND h);
void RunProtectionTest(HWND h);
void HideSystemCursor();
void ShowSystemCursor();

// ---------- overlay rendering ----------
void RenderOverlay();

// ---------- UI helpers ----------
void AddHit(int l, int t, int r, int b, int id);
POINT ToLogical(POINT p);
int HitTestAt(POINT pt);
Color Lighten(Color c, int d);
void FillRound(Graphics* g, REAL x, REAL y, REAL w, REAL h, REAL rad, Color c);
void DrawTxt(Graphics* g, const wchar_t* s, const Font* f, REAL x, REAL y, REAL w, REAL h, Color c,
             StringAlignment ha = StringAlignmentNear, StringAlignment va = StringAlignmentNear,
             bool ellipsis = false);
REAL MeasureTextW(Graphics* g, const wchar_t* s, const Font* f);
REAL MeasureWrappedH(Graphics* g, const std::wstring& s, const Font* f, REAL maxW);
void DrawHeader(Graphics* g, UiFonts* F, int cx, int cy, const wchar_t* title, const wchar_t* sub);
void DrawSection(Graphics* g, UiFonts* F, int x, int y, const wchar_t* text);
void DrawButton(Graphics* g, UiFonts* F, int x, int y, int w, int h,
                const wchar_t* label, int id, bool primary);
void DrawSwitch(Graphics* g, int x, int y, int w, int h, bool on, bool hover);
void DrawCheckRow(Graphics* g, UiFonts* F, int x, int y, int w, int h, bool checked,
                  const wchar_t* title, const wchar_t* desc, int id, bool enabled = true);
void DrawSegmented(Graphics* g, UiFonts* F, int x, int y, int w, int h,
                   const wchar_t* const* labels, int n, int sel, int idBase, bool enabled = true);
const wchar_t* MethodName(int m);
Color LogMsgColor(const LogEntry& e);
void FormatLogTime(const LogEntry& e, wchar_t t[16]);
REAL WrappedLogH(Graphics* g, UiFonts* F, const LogEntry& e, REAL maxW);
void DrawLogBlock(Graphics* g, UiFonts* F, const LogEntry& e, REAL x, REAL yTop, REAL w);
void DrawSidebarIcon(Graphics* g, int idx, RectF r, Color c);
void DrawSidebar(Graphics* g, UiFonts* F);
void DrawWindowChrome(Graphics* g, UiFonts* F);
void DrawUI(HDC hdc, HWND hWnd);

// ---------- tabs ----------
void DrawDashboard(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawDetection(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawLogTab(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawOverlayTab(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawSettings(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawTools(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawAbout(Graphics* g, UiFonts* F, int cx, int cy, int cw);
int  DrawSectionHead(Graphics* g, UiFonts* F, int x, int y, int w, const wchar_t* title);
void GetDiagnostics(std::vector<std::pair<std::wstring, std::wstring>>& out);

// ---------- actions ----------
void OnClick(HWND h, int id);
void SetDetection(HWND h, bool on);
void UpdateSliderFromX(int px);
void LoadOverlayImage();

// ---------- main ----------
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
