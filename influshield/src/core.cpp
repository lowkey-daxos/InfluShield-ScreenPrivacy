#include "app.h"

double g_uiScale = UI_SCALE;
int    g_winW = (int)(WIN_W * UI_SCALE + 0.5);
int    g_winH = (int)(WIN_H * UI_SCALE + 0.5);

// ---------- globals ----------
ULONG_PTR g_gdiplusToken = 0;
HWND g_hWnd = nullptr;
HWND g_overlayWnd = nullptr;
bool g_cursorHidden = false; // NEW: Cursor state
Tab  g_tab = Tab::Dashboard;
bool g_protected = false;
Settings g_settings;
OverlayCfg g_ov;

// Effective overlay background: an attached image always wins over the colour.
int OvMode() { return g_ov.imagePath.empty() ? g_ov.mode : 1; }

std::vector<DetectedApp> g_detectedApps;   // recording / sharing apps (drive the overlay)
std::vector<DetectedApp> g_shotApps;       // screenshot tools (logged, no overlay)
bool g_captureActive = false;
bool g_showAllMonitored = false;           // Detection tab: full process database
int  g_detScroll = 0;                      // Detection tab: page scroll in pixels
bool g_overlayPreview = false;   // Tools: force the overlay for a few seconds

std::wstring g_testResult;
TestState g_testState = TestState::None;

DWORD g_lastAffinityError = 0;
DWORD g_lastAppliedAffinity = WDA_NONE;



std::vector<LogEntry> g_log;
int g_logScroll = 0;   // how many lines the view is scrolled up from the newest

void AppendLogToFile(const LogEntry& e);   // defined below (only after the user creates the file)

void LogAdd(LogLevel lv, const std::wstring& msg) {
    LogEntry e; GetLocalTime(&e.t); e.lv = lv; e.msg = msg;
    g_log.push_back(e);
    AppendLogToFile(e);                                 // no-op until the user creates the log file
    if (g_logScroll > 0) g_logScroll++;                 // keep position while reading older entries
    if (g_log.size() > 1000) g_log.erase(g_log.begin(), g_log.begin() + 100);
    if (g_hWnd && (g_tab == Tab::Log || g_tab == Tab::Dashboard))
        InvalidateRect(g_hWnd, nullptr, FALSE);
}

void LogF(LogLevel lv, const wchar_t* fmt, ...) {
    wchar_t b[768];
    va_list ap; va_start(ap, fmt);
    _vsnwprintf_s(b, _TRUNCATE, fmt, ap);
    va_end(ap);
    LogAdd(lv, b);
}

// ---------- capture events (screenshot / recording / sharing) ----------
// Nothing in Windows tells an app that it was captured, so these events are
// detected heuristically (PrintScreen keys, known capture tools). The entry is
// green when the overlay was really up at that moment, red when it was not.
bool OverlayCovering() {
    return g_overlayWnd && IsWindowVisible(g_overlayWnd);
}

const wchar_t* NotCoveredReason() {
    if (g_settings.method == 2)      return L"method disabled";
    if (!g_settings.hideOnCapture)   return L"show in capture selected";
    if (!g_protected)                return L"protection off";
    if (g_detectedApps.empty())      return L"no capture app running";
    return L"overlay failed";
}

DWORD g_lastCaptureEventTick = 0;
std::wstring g_lastCaptureEventKey;

// Global low-level keyboard hook: catches PrintScreen / Win+Shift+S.
HHOOK g_keyHook = nullptr;

void LogCaptureEvent(const wchar_t* source, const wchar_t* detail, const std::wstring& key) {
    DWORD now = GetTickCount();
    if (key == g_lastCaptureEventKey && now - g_lastCaptureEventTick < 2000) return;  // key + tool double hit
    g_lastCaptureEventTick = now;
    g_lastCaptureEventKey = key;
    if (OverlayCovering())
        LogF(LogLevel::Capture, L"%s: %s - covered (overlay applied)", source, detail);
    else
        LogF(LogLevel::Error, L"%s: %s - NOT covered (overlay not applied: %s)",
             source, detail, NotCoveredReason());
}

bool KeyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN)) {
        auto* k = (KBDLLHOOKSTRUCT*)lp;
        bool win  = KeyDown(VK_LWIN) || KeyDown(VK_RWIN);
        bool shift = KeyDown(VK_SHIFT);
        if (k->vkCode == VK_SNAPSHOT) {
            if (win)        LogCaptureEvent(L"Screenshot", L"PrintScreen key with Win", L"printscreen");
            else if (KeyDown(VK_MENU)) LogCaptureEvent(L"Screenshot", L"Alt+PrintScreen (active window)", L"printscreen");
            else            LogCaptureEvent(L"Screenshot", L"PrintScreen key", L"printscreen");
        } else if (k->vkCode == 'S' && win && shift) {
            LogCaptureEvent(L"Screenshot", L"Win+Shift+S (screen clipping)", L"winshifts");
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

// ---------- helper functions ----------
void AddRoundedRect(GraphicsPath& p, const RectF& r, REAL rad) {
    REAL d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}

bool IsWindows11() {
    typedef LONG (WINAPI *PFN)(PRTL_OSVERSIONINFOW);
    HMODULE h = GetModuleHandleW(L"ntdll.dll");
    if (!h) return false;
    auto fn = (PFN)GetProcAddress(h, "RtlGetVersion");
    if (!fn) return false;
    RTL_OSVERSIONINFOW vi{ sizeof(vi) };
    return fn(&vi) == 0 && vi.dwBuildNumber >= 22000;
}

std::wstring GetWindowsVersion() {
    typedef LONG (WINAPI *PFN)(PRTL_OSVERSIONINFOW);
    HMODULE h = GetModuleHandleW(L"ntdll.dll");
    if (!h) return L"Unknown";
    auto fn = (PFN)GetProcAddress(h, "RtlGetVersion");
    if (!fn) return L"Unknown";
    RTL_OSVERSIONINFOW vi{ sizeof(vi) };
    if (fn(&vi) != 0) return L"Unknown";
    wchar_t buf[128];
    const wchar_t* name = vi.dwBuildNumber >= 22000 ? L"Windows 11" : L"Windows 10";
    swprintf_s(buf, L"%s (build %lu)", name, vi.dwBuildNumber);
    return buf;
}

// Build number of the running Windows (cached). 19041 = Windows 10 version 2004.
DWORD WindowsBuildNumber() {
    static DWORD cached = 0;
    if (cached) return cached;
    typedef LONG (WINAPI *PFN)(PRTL_OSVERSIONINFOW);
    HMODULE h = GetModuleHandleW(L"ntdll.dll");
    auto fn = h ? (PFN)GetProcAddress(h, "RtlGetVersion") : nullptr;
    RTL_OSVERSIONINFOW vi{ sizeof(vi) };
    cached = (fn && fn(&vi) == 0 && vi.dwBuildNumber) ? vi.dwBuildNumber : 10240;
    return cached;
}

// WDA_EXCLUDEFROMCAPTURE exists since Windows 10 2004 (build 19041).
bool OsSupportsExcludeFromCapture() { return WindowsBuildNumber() >= 19041; }

// ---------- DPI ----------
RECT MonitorWorkArea(HMONITOR mon) {
    MONITORINFO mi{ sizeof(mi) };
    if (mon && GetMonitorInfoW(mon, &mi)) return mi.rcWork;
    RECT w{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &w, 0))
        w = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    return w;
}

// Picks the window size for a DPI: 108 % at 96 dpi, scaled with the display, but
// never larger than the work area so the window fits on small/high-dpi screens.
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

UINT DpiOf(HWND h) {
    typedef UINT (WINAPI *PFN_GDW)(HWND);
    typedef UINT (WINAPI *PFN_GDS)(void);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (u) {
        if (h) {
            auto fn = (PFN_GDW)GetProcAddress(u, "GetDpiForWindow");
            if (fn) { UINT d = fn(h); if (d) return d; }
        } else {
            auto fn = (PFN_GDS)GetProcAddress(u, "GetDpiForSystem");
            if (fn) { UINT d = fn(); if (d) return d; }
        }
    }
    HDC dc = GetDC(h);
    UINT d = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(h, dc);
    return d ? d : 96;
}

// DPI of the monitor that contains a point (per-monitor setups have different DPIs).
UINT MonitorDpiAt(POINT pt) {
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    typedef HRESULT (WINAPI *PFN_GDFM)(HMONITOR, int, UINT*, UINT*);
    static HMODULE shcore = LoadLibraryW(L"shcore.dll");              // Windows 8.1+
    static auto fn = shcore ? (PFN_GDFM)GetProcAddress(shcore, "GetDpiForMonitor") : nullptr;
    if (fn) {
        UINT dx = 96, dy = 96;
        if (SUCCEEDED(fn(mon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dx) return dx;
    }
    return DpiOf(nullptr);
}

// Per-monitor v2 (Windows 10 1703+); falls back to system DPI awareness on older builds.
void EnableDpiAwareness() {
    typedef BOOL (WINAPI *PFN_CTX)(HANDLE);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    auto fn = u ? (PFN_CTX)GetProcAddress(u, "SetProcessDpiAwarenessContext") : nullptr;
    if (fn) {
        if (fn((HANDLE)-4)) return;   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        if (fn((HANDLE)-3)) return;   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE
    }
    SetProcessDPIAware();
}

// Keeps the window fully inside the work area of the monitor it is on (monitor removed,
// resolution changed, restored position from another PC...).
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

// Windows 11 rounds window corners through DWM; Windows 10 does not, so the same
// silhouette is produced there with a window region. Keeps the app looking identical.
void ApplyWindowShape(HWND h) {
    RECT cr; GetClientRect(h, &cr);
    if (cr.right <= 0 || cr.bottom <= 0) return;
    if (IsWindows11()) {
        SetWindowRgn(h, nullptr, TRUE);   // DWM corner preference handles it
        return;
    }
    int r = (int)(8.0 * g_uiScale + 0.5);
    if (r < 4) r = 4;
    HRGN rgn = CreateRoundRectRgn(0, 0, cr.right + 1, cr.bottom + 1, r * 2, r * 2);
    if (rgn) SetWindowRgn(h, rgn, TRUE);   // the system owns the region now
}


// ---------- settings file ----------
// Settings are stored in InfluShield.ini next to the exe; when that folder is not
// writable they go to %LOCALAPPDATA%\InfluShield. The log is separate and is only
// written after the user creates it in the Log tab.
bool FolderIsWritable(const std::wstring& dir) {
    std::wstring probe = dir + L"InfluShield.write-test.tmp";
    HANDLE f = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    CloseHandle(f);
    return true;
}

std::wstring GetIniPath() {
    static std::wstring cached;
    if (!cached.empty()) return cached;

    wchar_t b[MAX_PATH];
    GetModuleFileNameW(nullptr, b, MAX_PATH);
    std::wstring exe(b);
    size_t i = exe.find_last_of(L'\\');
    std::wstring dir = (i != std::wstring::npos) ? exe.substr(0, i + 1) : std::wstring();

    if (FolderIsWritable(dir)) {
        cached = dir + L"InfluShield.ini";
        return cached;
    }

    wchar_t appdata[MAX_PATH] = L"";
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, appdata))) {
        std::wstring d = std::wstring(appdata) + L"\\InfluShield";
        CreateDirectoryW(d.c_str(), nullptr);
        if (FolderIsWritable(d + L"\\")) {
            cached = d + L"\\InfluShield.ini";
            return cached;
        }
    }
    cached = dir + L"InfluShield.ini";   // read-only fallback: defaults are used every start
    return cached;
}

// ---------- log file ----------
// The log is kept in memory and is written only after the user clicks
// "Create log file" in the Log tab. New entries are appended while the app runs.
std::wstring ExeFolder() {
    wchar_t b[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH);
    std::wstring exe(b, n);
    size_t i = exe.find_last_of(L'\\');
    return (i != std::wstring::npos) ? exe.substr(0, i + 1) : std::wstring();
}

std::wstring AppDataFolder() {
    wchar_t appdata[MAX_PATH] = L"";
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, appdata)))
        return L"";
    return std::wstring(appdata) + L"\\InfluShield\\";
}

std::wstring g_logPath;        // resolved on first use
bool g_logFileActive = false;  // the user created the file; new entries are appended

std::wstring GetLogPath() {
    if (!g_logPath.empty()) return g_logPath;

    const std::wstring local = ExeFolder() + L"InfluShield-log.txt";
    if (GetFileAttributesW(local.c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_logPath = local;
        return g_logPath;
    }
    const std::wstring app = AppDataFolder();
    if (!app.empty() && GetFileAttributesW((app + L"InfluShield-log.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_logPath = app + L"InfluShield-log.txt";
        return g_logPath;
    }

    g_logPath = local;   // default target; CreateLogFile falls back to %LOCALAPPDATA%
    return g_logPath;
}

bool LogFileExists() {
    return GetFileAttributesW(GetLogPath().c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string LogLineUtf8(const LogEntry& e) {
    static const wchar_t* lv[] = { L"INFO", L"OK", L"WARNING", L"ERROR", L"CAPTURE" };
    wchar_t line[1024];
    _snwprintf_s(line, _TRUNCATE, L"%04d-%02d-%02d %02d:%02d:%02d  [%s] %s\r\n",
                 e.t.wYear, e.t.wMonth, e.t.wDay, e.t.wHour, e.t.wMinute, e.t.wSecond,
                 lv[(int)e.lv], e.msg.c_str());
    int len = WideCharToMultiByte(CP_UTF8, 0, line, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return std::string();
    std::string s((size_t)len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, line, -1, &s[0], len, nullptr, nullptr);
    return s;
}

// Appends one entry to the file the user created. Never creates the file: if it
// disappeared, logging silently stops and the button reverts to "Create log file".
// Must never call LogF/LogAdd (would recurse).
void AppendLogToFile(const LogEntry& e) {
    if (!g_logFileActive || g_logPath.empty()) return;
    std::string s = LogLineUtf8(e);
    if (s.empty()) return;

    HANDLE f = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) { g_logFileActive = false; return; }
    DWORD wr = 0;
    WriteFile(f, s.data(), (DWORD)s.size(), &wr, nullptr);
    CloseHandle(f);
}

// Creates the log file with everything collected so far and starts appending.
bool CreateLogFile() {
    std::wstring path = ExeFolder() + L"InfluShield-log.txt";
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        const std::wstring dir = AppDataFolder();
        if (!dir.empty()) {
            CreateDirectoryW(dir.c_str(), nullptr);
            path = dir + L"InfluShield-log.txt";
            f = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
    }
    if (f == INVALID_HANDLE_VALUE) {
        LogF(LogLevel::Error, L"Log: cannot create %s (error %lu)", path.c_str(), GetLastError());
        return false;
    }

    std::string data = "\xEF\xBB\xBF";   // UTF-8 BOM so Notepad shows it correctly
    for (const auto& e : g_log) data += LogLineUtf8(e);
    DWORD wr = 0;
    WriteFile(f, data.data(), (DWORD)data.size(), &wr, nullptr);
    CloseHandle(f);

    g_logPath = path;
    g_logFileActive = true;
    LogF(LogLevel::Ok, L"Log file created: %s", path.c_str());
    return true;
}

// Clear log: drops the in-memory entries and removes the file the user created,
// so the button goes back to "Create log file".
void ClearLogFile() {
    if (g_logPath.empty()) GetLogPath();
    if (!g_logPath.empty()) DeleteFileW(g_logPath.c_str());
    g_logFileActive = false;
}

void LoadSettings() {
    std::wstring ini = GetIniPath();
    g_settings.autoStart        = GetPrivateProfileIntW(L"General", L"AutoStart", 1, ini.c_str()) != 0;
    g_settings.hotkeyEnabled    = GetPrivateProfileIntW(L"General", L"HotkeyEnabled", 0, ini.c_str()) != 0;
    g_settings.alwaysOnTop      = GetPrivateProfileIntW(L"General", L"AlwaysOnTop", 1, ini.c_str()) != 0;
    g_settings.detectionEnabled = GetPrivateProfileIntW(L"General", L"DetectionEnabled", 1, ini.c_str()) != 0;
    g_settings.hideOnCapture    = GetPrivateProfileIntW(L"General", L"HideOnCapture", 1, ini.c_str()) != 0;
    g_settings.hideCursor       = GetPrivateProfileIntW(L"General", L"HideCursor", 1, ini.c_str()) != 0;
    g_settings.method           = GetPrivateProfileIntW(L"General", L"Method", 0, ini.c_str());
    int di = (int)GetPrivateProfileIntW(L"General", L"DetectInterval", 150, ini.c_str());
    // Only the three fast presets are valid; anything else falls back to the default.
    if (di != 150 && di != 300 && di != 600) di = 150;
    g_settings.detectIntervalMs = di;

    g_ov.mode       = (std::max)(0, (std::min)(2, (int)GetPrivateProfileIntW(L"Overlay", L"Mode", 0, ini.c_str())));
    if (g_ov.mode == 1) g_ov.mode = 0;   // "Image" type from older versions -> image is chosen by its path now
    g_ov.swatch     = (std::max)(0, (std::min)(7, (int)GetPrivateProfileIntW(L"Overlay", L"Swatch", 0, ini.c_str())));
    g_ov.opacity    = (std::max)(0, (std::min)(100, (int)GetPrivateProfileIntW(L"Overlay", L"Opacity", 100, ini.c_str())));
    g_ov.fit        = (std::max)(0, (std::min)(2, (int)GetPrivateProfileIntW(L"Overlay", L"Fit", 0, ini.c_str())));
    g_ov.showText   = GetPrivateProfileIntW(L"Overlay", L"ShowText", 0, ini.c_str()) != 0;
    g_ov.textPreset = (std::max)(0, (std::min)(2, (int)GetPrivateProfileIntW(L"Overlay", L"TextPreset", 0, ini.c_str())));
    wchar_t ip[MAX_PATH] = L"";
    GetPrivateProfileStringW(L"Overlay", L"ImagePath", L"", ip, MAX_PATH, ini.c_str());
    g_ov.imagePath = ip;
}

void SaveSettings() {
    std::wstring ini = GetIniPath();
    auto w = [&](const wchar_t* k, bool v) {
        WritePrivateProfileStringW(L"General", k, v ? L"1" : L"0", ini.c_str());
    };
    w(L"AutoStart",        g_settings.autoStart);
    w(L"HotkeyEnabled",    g_settings.hotkeyEnabled);
    w(L"AlwaysOnTop",      g_settings.alwaysOnTop);
    w(L"DetectionEnabled", g_settings.detectionEnabled);
    w(L"HideOnCapture",    g_settings.hideOnCapture);
    w(L"HideCursor",       g_settings.hideCursor);
    wchar_t b[16]; swprintf_s(b, L"%d", g_settings.method);
    WritePrivateProfileStringW(L"General", L"Method", b, ini.c_str());
    wchar_t di[16]; swprintf_s(di, L"%d", g_settings.detectIntervalMs);
    WritePrivateProfileStringW(L"General", L"DetectInterval", di, ini.c_str());

    auto wi = [&](const wchar_t* k, int v) {
        wchar_t t[16]; swprintf_s(t, L"%d", v);
        WritePrivateProfileStringW(L"Overlay", k, t, ini.c_str());
    };
    wi(L"Mode", g_ov.mode); wi(L"Swatch", g_ov.swatch); wi(L"Opacity", g_ov.opacity);
    wi(L"Fit", g_ov.fit); wi(L"ShowText", g_ov.showText ? 1 : 0); wi(L"TextPreset", g_ov.textPreset);
    WritePrivateProfileStringW(L"Overlay", L"ImagePath", g_ov.imagePath.c_str(), ini.c_str());
}

