#include "app.h"

// swap the real cursor for a transparent one, then draw a fake cursor that capture can't see.
struct CursorMapEntry { DWORD id; HCURSOR key; HCURSOR original; };
std::vector<CursorMapEntry> g_cursorMap;
HWND   g_cursorWnd   = nullptr;
HHOOK  g_mouseHook   = nullptr;
HHOOK  g_shotMouseHook = nullptr;
HCURSOR g_fakeShape  = nullptr;
int    g_fakeHotX = 0, g_fakeHotY = 0;
UINT   g_fakeDpi = 0;                 // dpi the fake cursor was drawn for.
bool   g_cursorMapVerified = false;   // true once a real cursor handle matched.
DWORD  g_lastTopmostTick = 0;
constexpr int FAKE_SZ = 256;          // room for big high-dpi cursors.

// cursor size for this dpi.
int CursorSizeForDpi(UINT dpi) {
    typedef int (WINAPI *PFN_GSMFD)(int, UINT);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    auto fn = u ? (PFN_GSMFD)GetProcAddress(u, "GetSystemMetricsForDpi") : nullptr;
    int sz = fn ? fn(SM_CXCURSOR, dpi) : (int)(32.0 * (double)dpi / 96.0 + 0.5);
    if (sz < 16) sz = 32;
    if (sz > FAKE_SZ) sz = FAKE_SZ;
    return sz;
}

void MoveFakeCursor(POINT pt) {
    if (!g_cursorWnd) return;
    POINT p{ pt.x - g_fakeHotX, pt.y - g_fakeHotY };
    UpdateLayeredWindow(g_cursorWnd, nullptr, &p, nullptr, nullptr, nullptr, 0, nullptr, 0);
}

void RenderFakeCursor(HCURSOR shape, POINT pt, UINT dpi) {
    ICONINFO ii{};
    if (!GetIconInfo(shape, &ii)) return;

    // real bitmap size; the hotspot belongs to these pixels.
    int natW = 32, natH = 32;
    BITMAP bm{};
    if (ii.hbmColor && GetObjectW(ii.hbmColor, sizeof(bm), &bm)) {
        natW = bm.bmWidth; natH = bm.bmHeight;
    } else if (ii.hbmMask && GetObjectW(ii.hbmMask, sizeof(bm), &bm)) {
        natW = bm.bmWidth; natH = bm.bmHeight / 2;
    }
    if (natW <= 0) natW = 32;
    if (natH <= 0) natH = 32;
    if (ii.hbmMask)  DeleteObject(ii.hbmMask);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);

    // scale the cursor and hotspot to the dpi.
    const int curW = CursorSizeForDpi(dpi);
    const int curH = (int)((double)curW * (double)natH / (double)natW + 0.5);
    const double k = (double)curW / (double)natW;
    g_fakeHotX = (int)(ii.xHotspot * k + 0.5);
    g_fakeHotY = (int)(ii.yHotspot * k + 0.5);
    g_fakeDpi  = dpi;

    HDC screen = GetDC(nullptr);
    HDC dcB = CreateCompatibleDC(screen);
    HDC dcW = CreateCompatibleDC(screen);

    BITMAPINFO bi{};
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = FAKE_SZ;
    bi.bmiHeader.biHeight      = -FAKE_SZ;
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* pb = nullptr; void* pw = nullptr;
    HBITMAP hb = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &pb, nullptr, 0);
    HBITMAP hw = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &pw, nullptr, 0);

    if (hb && hw && pb && pw) {
        const size_t bytes = (size_t)FAKE_SZ * FAKE_SZ * 4;
        HGDIOBJ oldB = SelectObject(dcB, hb);
        HGDIOBJ oldW = SelectObject(dcW, hw);
        memset(pb, 0x00, bytes);   // draw on black.
        memset(pw, 0xFF, bytes);   // and on white.
        DrawIconEx(dcB, 0, 0, shape, curW, curH, 0, nullptr, DI_NORMAL);
        DrawIconEx(dcW, 0, 0, shape, curW, curH, 0, nullptr, DI_NORMAL);

        // alpha is the difference between the two.
        BYTE* b = (BYTE*)pb; BYTE* w = (BYTE*)pw;
        for (size_t i = 0; i < bytes; i += 4) {
            int a = 255 - ((int)w[i + 1] - (int)b[i + 1]);
            if (a < 0) a = 0; if (a > 255) a = 255;
            if (a == 0) { b[i] = b[i + 1] = b[i + 2] = b[i + 3] = 0; }
            else b[i + 3] = (BYTE)a;   // RGB is already premultiplied (drawn on black)
        }

        POINT dst{ pt.x - g_fakeHotX, pt.y - g_fakeHotY };
        SIZE  sz{ curW, curH };
        POINT src{ 0, 0 };
        BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        UpdateLayeredWindow(g_cursorWnd, screen, &dst, &sz, dcB, &src, 0, &bf, ULW_ALPHA);

        SelectObject(dcB, oldB);
        SelectObject(dcW, oldW);
    }
    if (hb) DeleteObject(hb);
    if (hw) DeleteObject(hw);
    DeleteDC(dcB);
    DeleteDC(dcW);
    ReleaseDC(nullptr, screen);
}

void UpdateFakeCursor() {
    if (!g_cursorWnd) return;

    CURSORINFO ci{}; ci.cbSize = sizeof(ci);
    HCURSOR shape = nullptr;
    if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING)) {
        for (auto& m : g_cursorMap)
            if (m.key == ci.hCursor) { shape = m.original; g_cursorMapVerified = true; break; }
        // if nothing ever matched, fall back to the arrow so the user still has a pointer.
        if (!shape && !g_cursorMapVerified) {
            for (auto& m : g_cursorMap)
                if (m.id == OCR_NORMAL) { shape = m.original; break; }
        }
    }

    // app has its own cursor, so leave the real one alone.
    if (!shape) {
        if (IsWindowVisible(g_cursorWnd)) ShowWindow(g_cursorWnd, SW_HIDE);
        g_fakeShape = nullptr;
        return;
    }

    // redraw when the shape or dpi changes.
    UINT dpi = MonitorDpiAt(ci.ptScreenPos);
    if (shape != g_fakeShape || dpi != g_fakeDpi) {
        g_fakeShape = shape;
        RenderFakeCursor(shape, ci.ptScreenPos, dpi);
    } else {
        MoveFakeCursor(ci.ptScreenPos);
    }
    if (!IsWindowVisible(g_cursorWnd)) ShowWindow(g_cursorWnd, SW_SHOWNOACTIVATE);

    DWORD now = GetTickCount();
    if (now - g_lastTopmostTick > 500) {
        g_lastTopmostTick = now;
        SetWindowPos(g_cursorWnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

LRESULT CALLBACK LowLevelMouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && wp == WM_MOUSEMOVE && g_cursorWnd && g_fakeShape) {
        MoveFakeCursor(((MSLLHOOKSTRUCT*)lp)->pt);
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

HCURSOR MakeTransparentCursor() {
    const int n = 32;
    std::vector<BYTE> andMask((n / 8) * n, 0xFF), xorMask((n / 8) * n, 0x00);
    return CreateCursor(GetModuleHandleW(nullptr), 0, 0, n, n, andMask.data(), xorMask.data());
}

bool CreateFakeCursorWindow() {
    if (g_cursorWnd) return true;

    static bool registered = false;
    if (!registered) {
        WNDCLASSW c{};
        c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
            if (m == WM_NCHITTEST) return HTTRANSPARENT;
            if (m == WM_TIMER) { UpdateFakeCursor(); return 0; }
            return DefWindowProcW(h, m, w, l);
        };
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = L"InfluShieldFakeCursor";
        RegisterClassW(&c);
        registered = true;
    }

    g_cursorWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"InfluShieldFakeCursor", L"", WS_POPUP,
        0, 0, FAKE_SZ, FAKE_SZ, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!g_cursorWnd) return false;

    // capture-exclude the fake cursor; on old Windows, don't touch the real one.
    if (!SetWindowDisplayAffinity(g_cursorWnd, WDA_EXCLUDEFROMCAPTURE)) {
        DestroyWindow(g_cursorWnd);
        g_cursorWnd = nullptr;
        return false;
    }
    return true;
}

void HideSystemCursor() {
    if (g_cursorHidden) return;
    if (!CreateFakeCursorWindow()) {
        LogF(LogLevel::Warn, L"Cursor: system does not support capture exclusion – cursor left unchanged");
        return;
    }

    static const DWORD ids[] = {
        OCR_NORMAL, OCR_IBEAM, OCR_WAIT, OCR_CROSS, OCR_UP, OCR_SIZENWSE, OCR_SIZENESW,
        OCR_SIZEWE, OCR_SIZENS, OCR_SIZEALL, OCR_NO, OCR_HAND, OCR_APPSTARTING
    };

    for (DWORD id : ids) {
        HCURSOR shared = (HCURSOR)LoadImageW(nullptr, MAKEINTRESOURCEW(id), IMAGE_CURSOR,
                                             0, 0, LR_DEFAULTSIZE | LR_SHARED);
        if (!shared) continue;
        HCURSOR orig = CopyCursor(shared);          // our own copy of the real shape.
        HCURSOR tr   = MakeTransparentCursor();
        if (!orig || !tr) {
            if (orig) DestroyCursor(orig);
            if (tr)   DestroyCursor(tr);
            continue;
        }
        if (!SetSystemCursor(tr, id)) {             // on success the system owns the transparent cursor.
            DestroyCursor(tr); DestroyCursor(orig);
            continue;
        }
        HCURSOR key = (HCURSOR)LoadImageW(nullptr, MAKEINTRESOURCEW(id), IMAGE_CURSOR,
                                          0, 0, LR_DEFAULTSIZE | LR_SHARED);
        g_cursorMap.push_back({ id, key, orig });
    }

    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandleW(nullptr), 0);
    SetTimer(g_cursorWnd, 1, 8, nullptr);
    g_cursorHidden = true;
    UpdateFakeCursor();
    LogF(LogLevel::Ok, L"Cursor: real cursor hidden, custom capture-excluded cursor active (%zu shapes)", g_cursorMap.size());
}

void ShowSystemCursor() {
    if (!g_cursorHidden) return;

    if (g_mouseHook) { UnhookWindowsHookEx(g_mouseHook); g_mouseHook = nullptr; }
    if (g_cursorWnd) {
        KillTimer(g_cursorWnd, 1);
        DestroyWindow(g_cursorWnd);
        g_cursorWnd = nullptr;
    }
    // put the user's cursor scheme back.
    SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);
    for (auto& m : g_cursorMap) if (m.original) DestroyCursor(m.original);
    g_cursorMap.clear();
    g_fakeShape = nullptr;
    g_cursorMapVerified = false;
    g_cursorHidden = false;
    LogF(LogLevel::Info, L"Cursor: original system cursors restored");
}

void RenderOverlay();

void CreateOverlayWindow() {
    if (g_overlayWnd) return;

    WNDCLASSW owc = {};
    owc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT {
        if (msg == WM_NCHITTEST) return HTTRANSPARENT;
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    };
    owc.hInstance = GetModuleHandleW(nullptr);
    owc.lpszClassName = L"InfluShieldOverlay";
    RegisterClassW(&owc);

    int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    g_overlayWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"InfluShieldOverlay", L"",
        WS_POPUP,
        x, y, w, h,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);

    if (!g_overlayWnd) LogF(LogLevel::Error, L"Overlay: window creation failed (error %lu)", GetLastError());
    if (g_overlayWnd) {
        SetWindowDisplayAffinity(g_overlayWnd, WDA_NONE);
        ShowWindow(g_overlayWnd, SW_SHOWNOACTIVATE);
        RenderOverlay();
        LogF(LogLevel::Ok, L"Overlay: custom overlay applied (%dx%d)", w, h);

        if (g_settings.hideCursor) {
            HideSystemCursor();
        }
    }
}

void DestroyOverlayWindow() {
    if (g_overlayWnd) {
        DestroyWindow(g_overlayWnd);
        g_overlayWnd = nullptr;
        LogF(LogLevel::Info, L"Overlay: screen overlay removed");
    }
    ShowSystemCursor();
}

// both switches are linked: on = the whole screen is covered during captures.
bool IsCoverArmed() {
    return g_protected && g_settings.detectionEnabled;
}

// Switches off: no cover. The window itself is still left out of captures when
// "Hide app window in capture" is on. Switches on: a capture tool runs or a
// screenshot key was pressed -> the whole screen is covered.
void UpdateOverlay() {
    bool want = g_overlayPreview ||
                (IsCoverArmed() && (g_captureActive || g_screenshotCover));
    if (want) {
        CreateOverlayWindow();
    } else {
        DestroyOverlayWindow();
    }
}

// a mouse-up means the snipping selection is done (or cancelled): drop the cover shortly after.
LRESULT CALLBACK ShotMouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && g_screenshotCover && g_hWnd &&
        (wp == WM_LBUTTONUP || wp == WM_RBUTTONUP || wp == WM_MBUTTONUP))
        SetTimer(g_hWnd, TIMER_SHOTEND, 150, nullptr);
    return CallNextHookEx(nullptr, code, wp, lp);
}

// called from the keyboard hook, before Windows handles PrintScreen / Win+Shift+S,
// so the cover is already on screen when the capture happens.
void ShowScreenshotCover() {
    if (!g_hWnd || !IsCoverArmed()) return;
    g_screenshotCover = true;
    UpdateOverlay();
    if (!g_overlayWnd) {
        g_screenshotCover = false;
        return;
    }
    SetTimer(g_hWnd, TIMER_SCREENSHOT, 3000, nullptr);
    if (!g_shotMouseHook)
        g_shotMouseHook = SetWindowsHookExW(WH_MOUSE_LL, ShotMouseProc, GetModuleHandleW(nullptr), 0);
}

// drop the screenshot cover as soon as the screenshot is finished or cancelled.
void EndScreenshotCover() {
    if (g_hWnd) {
        KillTimer(g_hWnd, TIMER_SCREENSHOT);
        KillTimer(g_hWnd, TIMER_SHOTEND);
    }
    if (g_shotMouseHook) {
        UnhookWindowsHookEx(g_shotMouseHook);
        g_shotMouseHook = nullptr;
    }
    if (!g_screenshotCover) return;
    g_screenshotCover = false;
    UpdateOverlay();
}

bool SetCaptureProtectionImpl(HWND h) {
    if (!h) return false;

    // the window hiding setting alone decides whether the window is captured.
    if (!g_settings.hideOnCapture) {
        BOOL ok = SetWindowDisplayAffinity(h, WDA_NONE);
        if (!ok) g_lastAffinityError = GetLastError();
        else { g_lastAffinityError = 0; g_lastAppliedAffinity = WDA_NONE; }
        return ok != FALSE;
    }

    // leave the window out of the capture; whatever is behind it shows instead.
    BOOL ok = SetWindowDisplayAffinity(h, WDA_EXCLUDEFROMCAPTURE);
    if (ok) {
        g_lastAffinityError = 0;
        g_lastAppliedAffinity = WDA_EXCLUDEFROMCAPTURE;
        return true;
    }

    g_lastAffinityError = GetLastError();

    // old Windows builds: fall back to covering the window with a black box.
    BOOL ok2 = SetWindowDisplayAffinity(h, WDA_MONITOR);
    if (ok2) {
        g_lastAppliedAffinity = WDA_MONITOR;
        return true;
    }
    g_lastAffinityError = GetLastError();

    return false;
}

const wchar_t* AffinityName(DWORD a) {
    return a == WDA_EXCLUDEFROMCAPTURE ? L"WDA_EXCLUDEFROMCAPTURE" : a == WDA_MONITOR ? L"WDA_MONITOR" : L"WDA_NONE";
}

bool SetCaptureProtection(HWND h) {
    DWORD before = g_lastAppliedAffinity;
    bool ok = SetCaptureProtectionImpl(h);
    if (!ok) LogF(LogLevel::Error, L"Window affinity: setting failed (error %lu)", g_lastAffinityError);
    else if (g_lastAppliedAffinity != before)
        LogF(LogLevel::Ok, L"Window affinity: %s", AffinityName(g_lastAppliedAffinity));
    return ok;
}

void ToggleProtection(HWND h, const wchar_t* src) {
    (void)src;
    SetDetection(h, !g_protected);   // the protection and detection switches follow each other
}

void ApplyHotkey() {
    UnregisterHotKey(g_hWnd, HOTKEY_ID);
    if (g_settings.hotkeyEnabled) {
        if (RegisterHotKey(g_hWnd, HOTKEY_ID, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'S'))
            LogF(LogLevel::Info, L"Hotkey Ctrl+Shift+S registered");
        else
            LogF(LogLevel::Error, L"Failed to register hotkey Ctrl+Shift+S (error %lu)", GetLastError());
    }
}

void ApplyAlwaysOnTop(HWND h) {
    BOOL ok = SetWindowPos(h, g_settings.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                           0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (!ok) LogF(LogLevel::Warn, L"Window: always on top could not be applied (error %lu)", GetLastError());
}

void RunProtectionTest(HWND h) {
    RECT r; GetWindowRect(h, &r);
    int w = r.right - r.left, hh = r.bottom - r.top;
    if (w <= 0 || hh <= 0) { g_testState = TestState::Fail; g_testResult = L"Measurement error."; return; }

    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, hh);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, hh, screen, r.left, r.top, SRCCOPY);

    const COLORREF expected = RGB(24, 24, 36);
    int matches = 0, total = 0;
    // sample the sidebar in design coordinates.
    int x0 = (int)(30.0  * w  / WIN_W), x1 = (int)(190.0 * w / WIN_W);
    int y0 = (int)(400.0 * hh / WIN_H), y1 = (int)(490.0 * hh / WIN_H);
    int step = (std::max)(6, w / 54);
    for (int yy = y0; yy < (std::min)(y1, hh); yy += step) {
        for (int xx = x0; xx < (std::min)(x1, w); xx += step) {
            if (GetPixel(mem, xx, yy) == expected) matches++;
            total++;
        }
    }
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);

    if (total == 0) { g_testState = TestState::Fail; g_testResult = L"Cannot sample pixels."; return; }

    int pct = matches * 100 / total;
    wchar_t buf[128];

    if (g_settings.hideOnCapture) {
        if (pct < 30) {
            g_testState = TestState::Pass;
            swprintf_s(buf, L"✓ App window is hidden (%d%% pixel match, expected 0%%)", pct);
        } else {
            g_testState = TestState::Fail;
            swprintf_s(buf, L"✗ App window is visible although it should be hidden (%d%% match)", pct);
        }
    } else {
        if (pct > 70) {
            g_testState = TestState::Pass;
            swprintf_s(buf, L"✓ App window is visible in the capture (%d%% pixel match)", pct);
        } else {
            g_testState = TestState::Fail;
            swprintf_s(buf, L"✗ App window is not visible although it should be (%d%% match)", pct);
        }
    }
    g_testResult = buf;
    LogF(g_testState == TestState::Pass ? LogLevel::Ok : LogLevel::Error, L"Protection test: %s", buf);
}
