#include "ui.h"

// Window plumbing of the windowed build: DPI metrics, the window chrome, and
// keeping the window on screen. The no-GUI build has no window, so none of this
// is linked into it.

double g_uiScale = UI_SCALE;
int    g_winW = (int)(WIN_W * UI_SCALE + 0.5);
int    g_winH = (int)(WIN_H * UI_SCALE + 0.5);

// Windows 11 does the rounded corners in DWM; Windows 10 does not.
bool IsWindows11() {
    typedef LONG (WINAPI *PFN)(PRTL_OSVERSIONINFOW);
    HMODULE h = GetModuleHandleW(L"ntdll.dll");
    if (!h) return false;
    auto fn = (PFN)GetProcAddress(h, "RtlGetVersion");
    if (!fn) return false;
    RTL_OSVERSIONINFOW vi{ sizeof(vi) };
    return fn(&vi) == 0 && vi.dwBuildNumber >= 22000;
}

// 108% at 96 dpi, shrunk if it wouldn't fit the screen.
void UpdateUiMetrics(UINT dpi, HMONITOR mon) {
    if (dpi < 72 || dpi > 480) dpi = 96;
    RECT work = MonitorWorkArea(mon);
    double s = UI_SCALE * (double)dpi / 96.0;
    double aw = (double)(work.right - work.left), ah = (double)(work.bottom - work.top);
    if (aw > 200.0 && ah > 200.0) {
        s = (std::min)(s, (aw - 24.0) / (double)WIN_W);
        s = (std::min)(s, (ah - 24.0) / (double)WIN_H);
    }
    if (s < 0.5) s = 0.5;
    g_uiScale = s;
    g_winW = (int)(WIN_W * s + 0.5);
    g_winH = (int)(WIN_H * s + 0.5);
}

// keep the window inside the work area after a display change.
void ClampToWorkArea(HWND h) {
    if (IsIconic(h)) return;
    HMONITOR mon = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
    RECT work = MonitorWorkArea(mon);
    RECT r; GetWindowRect(h, &r);
    int x = r.left, y = r.top;
    if (x + g_winW > work.right)  x = work.right - g_winW;
    if (y + g_winH > work.bottom) y = work.bottom - g_winH;
    if (x < work.left) x = work.left;
    if (y < work.top)  y = work.top;
    if (x != r.left || y != r.top)
        SetWindowPos(h, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void ApplyModernLook(HWND h) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    if (IsWindows11()) {
        int c = 2;
        DwmSetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE, &c, sizeof(c));
    }
}

// Windows 10 needs a region for rounded corners; Windows 11 does it in DWM.
void ApplyWindowShape(HWND h) {
    RECT cr; GetClientRect(h, &cr);
    if (cr.right <= 0 || cr.bottom <= 0) return;
    if (IsWindows11()) {
        SetWindowRgn(h, nullptr, TRUE);   // DWM handles the corners.
        return;
    }
    int r = (int)(8.0 * g_uiScale + 0.5);
    if (r < 4) r = 4;
    HRGN rgn = CreateRoundRectRgn(0, 0, cr.right + 1, cr.bottom + 1, r * 2, r * 2);
    if (rgn) SetWindowRgn(h, rgn, TRUE);
}

void ApplyAlwaysOnTop(HWND h) {
    BOOL ok = SetWindowPos(h, g_settings.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                           0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (!ok) LogF(LogLevel::Warn, L"Window: always on top could not be applied (error %lu)", GetLastError());
}
