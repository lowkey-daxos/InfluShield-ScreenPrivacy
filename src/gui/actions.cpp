#include "ui.h"

// LoadOverlayImage, LogToggle and SetDetection live in core/control.cpp so the
// no-GUI build can use them without the UI.

void PickOverlayImage(HWND h) {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = h;
    ofn.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0All files\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (GetOpenFileNameW(&ofn)) {
        g_ov.imagePath = path;
        LoadOverlayImage();
        SaveSettings();
        RenderOverlay();
        LogF(LogLevel::Info, L"Overlay: image selected %s", path);
    }
}

void OpenLogFile(HWND h) {
    if (!LogFileExists()) {          // first click: just save the file, do not open it
        CreateLogFile();
        return;
    }
    std::wstring path = GetLogPath();
    HINSTANCE r = ShellExecuteW(h, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) {                                                   // no association for .txt -> Notepad
        std::wstring args = L"\"" + path + L"\"";
        r = ShellExecuteW(h, L"open", L"notepad.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
    }
    if ((INT_PTR)r <= 32) LogF(LogLevel::Error, L"Failed to open log file (code %lld)", (long long)(INT_PTR)r);
}

void UpdateSliderFromX(int px) {
    int v = (px - g_sliderX) * 100 / (std::max)(1, g_sliderW);
    g_ov.opacity = (std::max)(0, (std::min)(100, v));
}

void StartOverlayPreview(HWND h) {
    g_overlayPreview = true;
    UpdateOverlay();
    SetTimer(h, TIMER_PREVIEW, 5000, nullptr);
    LogF(LogLevel::Info, L"Tools: overlay preview shown for 5 seconds");
}

void OpenConfigFolder(HWND h) {
    std::wstring ini = GetIniPath();
    size_t i = ini.find_last_of(L'\\');
    std::wstring dir = (i != std::wstring::npos) ? ini.substr(0, i) : ini;
    ShellExecuteW(h, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    LogF(LogLevel::Info, L"Tools: opened the config folder");
}

void CopyDiagnostics(HWND h) {
    std::vector<std::pair<std::wstring, std::wstring>> rows;
    GetDiagnostics(rows);
    std::wstring text = std::wstring(kAppName) + L" v" + kAppVersion + L" diagnostics\r\n";
    for (auto& r : rows) text += r.first + L": " + r.second + L"\r\n";
    if (OpenClipboard(h)) {
        EmptyClipboard();
        size_t bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (mem) {
            void* p = GlobalLock(mem);
            if (p) { memcpy(p, text.c_str(), bytes); GlobalUnlock(mem); SetClipboardData(CF_UNICODETEXT, mem); }
        }
        CloseClipboard();
    }
    LogF(LogLevel::Ok, L"Tools: diagnostics copied to clipboard");
}

void ResetSettings(HWND h) {
    g_settings = Settings{};
    g_protected = true;             // defaults start protection and detection on
    g_ov = OverlayCfg{};
    LoadOverlayImage();
    SaveSettings();
    ApplyHotkey();
    ApplyAlwaysOnTop(h);
    SetDetection(h, true);
    InvalidateRect(h, nullptr, FALSE);
    LogF(LogLevel::Warn, L"Settings reset to defaults");
}

void OnClick(HWND h, int id) {
    if (id >= H_TAB0 && id < H_TAB0 + TAB_COUNT) { g_tab = (Tab)(id - H_TAB0); return; }

    if (id >= H_DETSPD0 && id < H_DETSPD0 + 3) {
        int ms = (id == H_DETSPD0) ? 150 : (id == H_DETSPD0 + 1 ? 300 : 600);
        g_settings.detectIntervalMs = ms;
        if (g_settings.detectionEnabled) SetTimer(h, TIMER_DETECT, ms, nullptr);
        SaveSettings();
        LogF(LogLevel::Info, L"Setting: detection interval = %d ms", ms);
        return;
    }
    if (id >= H_OV_STYLE0 && id < H_OV_STYLE0 + 2) {
        g_ov.mode = (id == H_OV_STYLE0) ? 0 : 2;
        SaveSettings();
        RenderOverlay();
        LogF(LogLevel::Info, L"Overlay: background style = %s", g_ov.mode == 2 ? L"Gradient" : L"Solid color");
        return;
    }
    if (id == H_OV_IMGCLEAR) {
        g_ov.imagePath.clear();
        LoadOverlayImage();
        SaveSettings();
        RenderOverlay();
        LogF(LogLevel::Info, L"Overlay: image removed, the color background is used");
        return;
    }
    if (id >= H_OV_SWATCH0 && id < H_OV_SWATCH0 + 8) { g_ov.swatch = id - H_OV_SWATCH0; SaveSettings(); RenderOverlay(); return; }
    if (id >= H_OV_FIT0 && id < H_OV_FIT0 + 3) { g_ov.fit = id - H_OV_FIT0; SaveSettings(); RenderOverlay(); return; }

    switch (id) {
    case H_TOGGLE:       ToggleProtection(h, L"switch"); break;
    case H_GOTO_LOG:     g_tab = Tab::Log; g_logScroll = 0; break;
    case H_DET_TOGGLE:   SetDetection(h, !g_protected); break;
    case H_REFRESH:      DetectCaptureApps(); UpdateOverlay(); LogF(LogLevel::Info, L"Detection: manual list refresh (%zu found)", g_detectedApps.size()); break;
    case H_DET_SHOWALL:  g_showAllMonitored = !g_showAllMonitored; g_detScroll = 0; break;
    case H_LOG_CLEAR:    g_log.clear(); g_logScroll = 0; ClearLogFile(); LogF(LogLevel::Info, L"Log cleared"); break;
    case H_LOG_OPEN:     OpenLogFile(h); break;

    case H_SET_AUTO:     g_settings.autoStart = !g_settings.autoStart; SaveSettings();
                         LogToggle(L"Start protection on launch", g_settings.autoStart); break;
    case H_SET_HOTKEY:   g_settings.hotkeyEnabled = !g_settings.hotkeyEnabled; ApplyHotkey(); SaveSettings();
                         LogToggle(L"Global hotkey", g_settings.hotkeyEnabled); break;
    case H_SET_TOP:      g_settings.alwaysOnTop = !g_settings.alwaysOnTop; ApplyAlwaysOnTop(h); SaveSettings();
                         LogToggle(L"Always on top", g_settings.alwaysOnTop); break;
    case H_SET_DETECT:   SetDetection(h, !g_protected); break;
    case H_SET_HIDEWIN:  g_settings.hideOnCapture = !g_settings.hideOnCapture; SaveSettings();
                         LogToggle(L"Hide window in capture", g_settings.hideOnCapture);
                         SetCaptureProtection(h); break;
    case H_SET_HIDECUR:  g_settings.hideCursor = !g_settings.hideCursor; SaveSettings();
                         LogToggle(L"Hide cursor in capture", g_settings.hideCursor);
                         if (g_overlayWnd) { if (g_settings.hideCursor) HideSystemCursor(); else ShowSystemCursor(); }
                         break;

    case H_TOOL_PREVIEW: StartOverlayPreview(h); break;
    case H_TOOL_RESET:   ResetSettings(h); break;
    case H_TOOL_FOLDER:  OpenConfigFolder(h); break;
    case H_TOOL_COPYDIAG: CopyDiagnostics(h); break;

    case H_OV_IMGPICK:   PickOverlayImage(h); break;
    case H_OV_TEXTCHK:   g_ov.showText = !g_ov.showText; SaveSettings(); RenderOverlay(); break;
    case H_OV_TEXTSEL:   g_ov.textPreset = (g_ov.textPreset + 1) % 3; SaveSettings(); RenderOverlay(); break;
    default: break;
    }
}
// Samples a copy of the window from the screen: if the window is capture
// excluded, the sample shows whatever is behind it instead of the sidebar.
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
