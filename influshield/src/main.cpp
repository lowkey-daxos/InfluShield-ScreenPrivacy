#include "app.h"

// ---------- WndProc ----------
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hWnd = hWnd;
        LogF(LogLevel::Info, L"%s v%s started – %s", kAppName, kAppVersion, GetWindowsVersion().c_str());
        ApplyModernLook(hWnd);
        ApplyWindowShape(hWnd);
        ApplyAlwaysOnTop(hWnd);

        int btn = 32;
        g_minRect   = { WIN_W - 2 * btn - 16, (TITLEBAR_H - btn) / 2,
                        WIN_W - btn - 16,      (TITLEBAR_H + btn) / 2 };
        g_closeRect = { WIN_W - btn - 12,      (TITLEBAR_H - btn) / 2,
                        WIN_W - 12,            (TITLEBAR_H + btn) / 2 };

        if (g_settings.autoStart) {
            g_protected = true;
            LogF(LogLevel::Info, L"Protection enabled automatically on startup");
        }
        SetCaptureProtection(hWnd, g_protected);
        ApplyHotkey();
        g_keyHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, GetModuleHandleW(nullptr), 0);
        if (!g_keyHook) LogF(LogLevel::Warn, L"Screenshot log: keyboard hook failed (error %lu)", GetLastError());
        if (g_settings.detectionEnabled) {
            SetTimer(hWnd, TIMER_DETECT, g_settings.detectIntervalMs, nullptr);
            DetectCaptureApps();
            LogF(LogLevel::Info, L"Recording detection enabled (interval %d ms)", g_settings.detectIntervalMs);
        }
        UpdateOverlay();
        return 0;
    }
    case WM_SHOWWINDOW:
        if (wParam) {
            SetCaptureProtection(hWnd, g_protected);
            ApplyAlwaysOnTop(hWnd);
            SetTimer(hWnd, TIMER_TOPMOST, 200, nullptr);   // the window manager drops topmost during the first show
        }
        return 0;
    case WM_SIZE:
        ApplyWindowShape(hWnd);
        return 0;
    case WM_DPICHANGED: {
        RECT* sug = (RECT*)lParam;
        HMONITOR mon = MonitorFromRect(sug, MONITOR_DEFAULTTONEAREST);
        UpdateUiMetrics(HIWORD(wParam), mon);
        RECT work = MonitorWorkArea(mon);
        int x = sug->left, y = sug->top;
        if (x + g_winW > work.right)  x = work.right - g_winW;
        if (y + g_winH > work.bottom) y = work.bottom - g_winH;
        if (x < work.left) x = work.left;
        if (y < work.top)  y = work.top;
        SetWindowPos(hWnd, nullptr, x, y, g_winW, g_winH, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(hWnd, nullptr, TRUE);
        LogF(LogLevel::Info, L"Display: moved to a %u dpi monitor, window %dx%d px", HIWORD(wParam), g_winW, g_winH);
        return 0;
    }
    case WM_DISPLAYCHANGE: {
        // monitor added / removed or resolution changed – keep window and cover correct
        HMONITOR mon = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        UpdateUiMetrics(DpiOf(hWnd), mon);
        RECT work = MonitorWorkArea(mon);
        RECT wr; GetWindowRect(hWnd, &wr);
        int x = wr.left, y = wr.top;
        if (x + g_winW > work.right)  x = work.right - g_winW;
        if (y + g_winH > work.bottom) y = work.bottom - g_winH;
        if (x < work.left) x = work.left;
        if (y < work.top)  y = work.top;
        SetWindowPos(hWnd, nullptr, x, y, g_winW, g_winH, SWP_NOZORDER | SWP_NOACTIVATE);
        DestroyOverlayWindow();     // the virtual screen may have a different size now
        UpdateOverlay();            // recreate it if protection needs it
        InvalidateRect(hWnd, nullptr, TRUE);
        return 0;
    }
    case WM_NCCALCSIZE:
        if (wParam == TRUE) return 0;
        break;
    case WM_NCHITTEST: {
        LRESULT hit = DefWindowProcW(hWnd, msg, wParam, lParam);
        if (hit != HTCLIENT) return hit;
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hWnd, &pt);
        pt = ToLogical(pt);
        if (PtInRect(&g_closeRect, pt) || PtInRect(&g_minRect, pt)) return HTCLIENT;
        if (pt.y < TITLEBAR_H) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_MOUSEMOVE: {
        POINT pt = ToLogical({ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) });
        bool changed = false;

        bool hc = PtInRect(&g_closeRect, pt) != 0, hm = PtInRect(&g_minRect, pt) != 0;
        if (hc != g_hoverClose) { g_hoverClose = hc; changed = true; }
        if (hm != g_hoverMin)   { g_hoverMin = hm;   changed = true; }

        int hid = HitTestAt(pt);
        if (hid != g_hoverId) { g_hoverId = hid; changed = true; }

        if (g_dragSlider) { UpdateSliderFromX(pt.x); changed = true; }

        if (changed) InvalidateRect(hWnd, nullptr, FALSE);
        bool anyHover = g_hoverClose || g_hoverMin || g_hoverId != H_NONE;
        SetCursor(LoadCursor(nullptr, anyHover ? IDC_HAND : IDC_ARROW));
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hWnd, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        g_hoverClose = g_hoverMin = false;
        g_hoverId = H_NONE;
        InvalidateRect(hWnd, nullptr, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        if (g_tab == Tab::Log) {
            int d = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
            g_logScroll += d * 3;
            if (g_logScroll < 0) g_logScroll = 0;
            InvalidateRect(hWnd, nullptr, FALSE);
        } else if (g_tab == Tab::Detection && g_showAllMonitored) {
            int d = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
            g_detScroll -= d * 40;
            if (g_detScroll < 0) g_detScroll = 0;
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt = ToLogical({ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) });
        if (HitTestAt(pt) == H_OV_SLIDER && g_tab == Tab::Overlay) {
            g_dragSlider = true;
            SetCapture(hWnd);
            UpdateSliderFromX(pt.x);
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT pt = ToLogical({ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) });
        if (g_dragSlider) {
            g_dragSlider = false;
            ReleaseCapture();
            SaveSettings();
            RenderOverlay();
            InvalidateRect(hWnd, nullptr, FALSE);
            return 0;
        }
        if (PtInRect(&g_closeRect, pt)) { PostMessage(hWnd, WM_CLOSE, 0, 0); return 0; }
        if (PtInRect(&g_minRect, pt))   { ShowWindow(hWnd, SW_MINIMIZE); return 0; }

        int id = HitTestAt(pt);
        if (id != H_NONE) {
            OnClick(hWnd, id);
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_HOTKEY:
        if (wParam == HOTKEY_ID) ToggleProtection(hWnd, L"hotkey");
        return 0;
    case WM_TIMER:
        if (wParam == TIMER_DETECT) {
            DetectCaptureApps();
            UpdateOverlay();
            if (g_detectionChanged) InvalidateRect(hWnd, nullptr, FALSE);
        } else if (wParam == TIMER_PREVIEW) {
            KillTimer(hWnd, TIMER_PREVIEW);
            g_overlayPreview = false;
            UpdateOverlay();
        } else if (wParam == TIMER_TOPMOST) {
            KillTimer(hWnd, TIMER_TOPMOST);
            ApplyAlwaysOnTop(hWnd);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        DrawUI(hdc, hWnd);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        DestroyOverlayWindow();
        KillTimer(hWnd, TIMER_DETECT);
        UnregisterHotKey(hWnd, HOTKEY_ID);
        if (g_keyHook) { UnhookWindowsHookEx(g_keyHook); g_keyHook = nullptr; }
        delete g_ovImage; g_ovImage = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// Startup position: a bit above and to the left of the monitor centre (not exactly centred).
void GetStartupPosition(int& x, int& y) {
    RECT work = MonitorWorkArea(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    int aw = work.right - work.left, ah = work.bottom - work.top;
    x = work.left + (int)((aw - g_winW) * 0.45 + 0.5);   // 45 % of the free space -> slightly left of centre
    y = work.top  + (int)((ah - g_winH) * 0.40 + 0.5);   // 40 % of the free space -> slightly above centre
    if (x < work.left) x = work.left;
    if (y < work.top)  y = work.top;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    EnableDpiAwareness();                                  // per-monitor v2 when available
    SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);   // safeguard: restore cursors after a possible crash

    // Always come up on screen as a normal window, no matter what the launcher asks for
    // (scripts and shortcuts sometimes pass "minimised" or "default").
    nShow = SW_SHOWNORMAL;

    const HMONITOR mon0 = MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    RECT work0 = MonitorWorkArea(mon0);
    const UINT dpi0 = MonitorDpiAt(POINT{ (work0.left + work0.right) / 2, (work0.top + work0.bottom) / 2 });
    UpdateUiMetrics(dpi0, mon0);

    GdiplusStartupInput gi;
    GdiplusStartup(&g_gdiplusToken, &gi, nullptr);

    WNDCLASSW wc{};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = L"InfluShieldWnd";
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    int startX = 0, startY = 0;
    GetStartupPosition(startX, startY);

    // Settings are read before the window exists, so "always on top" can be part of
    // the window style itself (setting it later is silently dropped on the first show).
    LoadSettings();
    LoadOverlayImage();
    LogF(LogLevel::Info, L"Settings loaded from %s", GetIniPath().c_str());
    LogF(LogLevel::Info, L"Display: %u dpi, window %dx%d px, %d monitor(s)",
         dpi0, g_winW, g_winH, GetSystemMetrics(SM_CMONITORS));
    if (!OsSupportsExcludeFromCapture())
        LogF(LogLevel::Warn, L"Protection: WDA_EXCLUDEFROMCAPTURE needs Windows 10 2004+ - falling back to WDA_MONITOR (black box)");

    DWORD exStyle = WS_EX_APPWINDOW | (g_settings.alwaysOnTop ? WS_EX_TOPMOST : 0);
    HWND hWnd = CreateWindowExW(
        exStyle, L"InfluShieldWnd", L"InfluShield - screen privacy",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        startX, startY, g_winW, g_winH,
        nullptr, nullptr, hInst, nullptr);
    if (!hWnd) return 1;

    // the window may have landed on a monitor with a different DPI than the primary
    UINT dpiWin = DpiOf(hWnd);
    if (dpiWin && dpiWin != dpi0) {
        UpdateUiMetrics(dpiWin, MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST));
        SetWindowPos(hWnd, nullptr, 0, 0, g_winW, g_winH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        LogF(LogLevel::Info, L"Display: window is on a %u dpi monitor, window %dx%d px", dpiWin, g_winW, g_winH);
    }

    ShowWindow(hWnd, nShow);
    // The first ShowWindow call honours STARTUPINFO from the launcher, so a script
    // that asks for "minimized" can still start the app minimized. Force it visible.
    if (IsIconic(hWnd)) ShowWindow(hWnd, SW_RESTORE);
    UpdateWindow(hWnd);
    ClampToWorkArea(hWnd);      // the shell may restore a position that no longer fits
    ApplyAlwaysOnTop(hWnd);   // re-apply once the window is really on screen (topmost set earlier is dropped)

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    GdiplusShutdown(g_gdiplusToken);
    return 0;
}
