#pragma once

#include "core.h"

// Everything that only the windowed build needs: window layout, the GDI+
// drawing helpers, the tab state and the hit testing. src/nogui never includes
// this file.

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

constexpr int WIN_W = 1000, WIN_H = 616, TITLEBAR_H = 44, SIDEBAR_W = 220, PAD = 32;
constexpr double UI_SCALE = 1.08;   // design pixels to window pixels at 96 dpi.

// actual scale, kept small enough to fit the screen.
extern double g_uiScale;
extern int    g_winW;
extern int    g_winH;

enum class Tab { Dashboard = 0, Detection = 1, Log = 2, Overlay = 3, Settings = 4, Tools = 5, About = 6 };
constexpr int TAB_COUNT = 7;
enum class TestState { None, Pass, Fail };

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

struct Hit { RECT r; int id; };

enum : int {
    H_NONE = 0,
    H_TAB0 = 100,
    H_TOGGLE = 200, H_GOTO_LOG, H_DET_TOGGLE, H_REFRESH, H_DET_SHOWALL, H_LOG_CLEAR, H_LOG_OPEN,
    H_SET_AUTO = 300, H_SET_HOTKEY, H_SET_TOP, H_SET_DETECT, H_SET_HIDEWIN, H_SET_HIDECUR,
    H_DETSPD0 = 330,
    H_TOOL_PREVIEW = 400, H_TOOL_RESET, H_TOOL_FOLDER, H_TOOL_COPYDIAG,
    H_OV_STYLE0 = 500,
    H_OV_SWATCH0 = 510,
    H_OV_IMGPICK = 520, H_OV_IMGCLEAR,
    H_OV_FIT0 = 530,
    H_OV_TEXTCHK = 540, H_OV_TEXTSEL, H_OV_SLIDER
};

extern Tab  g_tab;
extern std::vector<Hit> g_hits;
extern int  g_hoverId;
extern bool g_overlayLocked;    // overlay tab is shown dimmed and read-only.
extern bool g_suppressHits;     // while set, AddHit ignores widgets (locked tab).
extern RECT g_closeRect, g_minRect;
extern bool g_hoverClose, g_hoverMin;
extern bool g_dragSlider;
extern int  g_sliderX, g_sliderW;

extern bool g_showAllMonitored;
extern int  g_detScroll;
extern std::wstring g_testResult;
extern TestState g_testState;

extern const Color kText, kSub, kGreen, kRed, kAmber, kPanel, kPanel2;

void ApplyModernLook(HWND h);
void ApplyWindowShape(HWND h);
void ApplyAlwaysOnTop(HWND h);
bool IsWindows11();
void UpdateUiMetrics(UINT dpi, HMONITOR mon);
void ClampToWorkArea(HWND h);

void RunProtectionTest(HWND h);
void GetDiagnostics(std::vector<std::pair<std::wstring, std::wstring>>& out);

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
Color LogMsgColor(const LogEntry& e);
void FormatLogTime(const LogEntry& e, wchar_t t[16]);
REAL WrappedLogH(Graphics* g, UiFonts* F, const LogEntry& e, REAL maxW);
void DrawLogBlock(Graphics* g, UiFonts* F, const LogEntry& e, REAL x, REAL yTop, REAL w);
void DrawSidebarIcon(Graphics* g, int idx, RectF r, Color c);
void DrawSidebar(Graphics* g, UiFonts* F);
void DrawWindowChrome(Graphics* g, UiFonts* F);
void DrawUI(HDC hdc, HWND hWnd);

void DrawDashboard(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawDetection(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawLogTab(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawOverlayTab(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawSettings(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawTools(Graphics* g, UiFonts* F, int cx, int cy, int cw);
void DrawAbout(Graphics* g, UiFonts* F, int cx, int cy, int cw);
int  DrawSectionHead(Graphics* g, UiFonts* F, int x, int y, int w, const wchar_t* title);

void OnClick(HWND h, int id);
void UpdateSliderFromX(int px);
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
