#include "nogui.h"

// No-GUI build: there is no window on screen. A hidden top-level window exists
// only to receive timers, hotkeys, clipboard changes and hooks, and the only
// visible surface is the capture cover itself. Everything is reachable
// through the tray icon.

static LRESULT CALLBACK NoGuiProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_TIMER:
        if (wParam == TIMER_DETECT) {
            DetectCaptureApps();
            UpdateOverlay();
            if (g_detectionChanged) TrayUpdateTip();
        } else if (wParam == TIMER_PREVIEW) {
            KillTimer(hWnd, TIMER_PREVIEW);
            g_overlayPreview = false;
            UpdateOverlay();
        } else if (wParam == TIMER_SCREENSHOT || wParam == TIMER_SHOTEND) {
            EndScreenshotCover();
        } else if (wParam == TIMER_TOPMOST) {
            // topmost is lost on display sleep and after some fullscreen games.
            if (g_overlayWnd)
                SetWindowPos(g_overlayWnd, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        return 0;

    case WM_HOTKEY:
        if (wParam == HOTKEY_ID) ToggleProtection(hWnd, L"hotkey");
        return 0;

    case WM_CLIPBOARDUPDATE:
        if (g_screenshotCover) {
            bool hasImage = false;
            if (OpenClipboard(hWnd)) {
                hasImage = IsClipboardFormatAvailable(CF_DIB) ||
                           IsClipboardFormatAvailable(CF_DIBV5) ||
                           IsClipboardFormatAvailable(CF_BITMAP);
                CloseClipboard();
            }
            if (hasImage) EndScreenshotCover();   // the screenshot is done
        }
        return 0;

    case WM_TRAYICON:
        switch (LOWORD(lParam)) {
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            TrayShowMenu(hWnd);
            break;
        case WM_LBUTTONDBLCLK:            // quick visual check that it works
            g_overlayPreview = true;
            UpdateOverlay();
            SetTimer(hWnd, TIMER_PREVIEW, 3000, nullptr);
            break;
        default:
            break;
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_TRAY_TOGGLE:
            ToggleProtection(hWnd, L"tray");   // linked switch: detection follows
            TrayUpdateTip();
            break;
        case IDM_TRAY_PREVIEW:
            g_overlayPreview = true;
            UpdateOverlay();
            SetTimer(hWnd, TIMER_PREVIEW, 3000, nullptr);
            break;
        case IDM_TRAY_LOG:
            // the log lives in memory until it is asked for, same as in the GUI.
            if (!LogFileExists()) CreateLogFile();
            else {
                std::wstring path = GetLogPath();
                HINSTANCE r = ShellExecuteW(hWnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                if ((INT_PTR)r <= 32) {
                    std::wstring args = L"\"" + path + L"\"";
                    ShellExecuteW(hWnd, L"open", L"notepad.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
                }
            }
            break;
        case IDM_TRAY_FOLDER: {
            std::wstring ini = GetIniPath();
            size_t i = ini.find_last_of(L'\\');
            std::wstring dir = (i != std::wstring::npos) ? ini.substr(0, i) : ini;
            ShellExecuteW(hWnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        }
        case IDM_TRAY_EXIT:
            DestroyWindow(hWnd);
            break;
        default:
            break;
        }
        return 0;

    case WM_DISPLAYCHANGE:
        DestroyOverlayWindow();     // the virtual screen size has changed
        UpdateOverlay();
        return 0;

    case WM_QUERYENDSESSION:
        return TRUE;

    case WM_ENDSESSION:
        if (wParam) {               // put the real cursors back before we go
            DestroyOverlayWindow();
            TrayRemove();
        }
        return 0;

    case WM_DESTROY:
        TrayRemove();
        RemoveClipboardFormatListener(hWnd);
        DestroyOverlayWindow();
        KillTimer(hWnd, TIMER_DETECT);
        KillTimer(hWnd, TIMER_TOPMOST);
        UnregisterHotKey(hWnd, HOTKEY_ID);
        if (g_keyHook) { UnhookWindowsHookEx(g_keyHook); g_keyHook = nullptr; }
        delete g_ovImage; g_ovImage = nullptr;
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    // Explorer restarted -> the tray icon has to be added again.
    if (msg == g_taskbarCreatedMsg && g_taskbarCreatedMsg) {
        g_trayVisible = false;
        TrayCreate(hWnd, GetModuleHandleW(nullptr));
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    // one instance only: two would fight over the cursor and the overlay.
    HANDLE once = CreateMutexW(nullptr, TRUE, L"InfluShieldNoGui_singleton");
    if (once && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"InfluShield (no-GUI) is already running.\n"
                              L"Use the tray icon to control it.",
                    kAppName, MB_ICONINFORMATION | MB_OK);
        return 0;
    }

    EnableDpiAwareness();
    SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0);   // undo a crash that left them hidden

    GdiplusStartupInput gi;
    GdiplusStartup(&g_gdiplusToken, &gi, nullptr);

    LoadSettings();
    LoadOverlayImage();
    LogF(LogLevel::Info, L"%s v%s (no-GUI) started - %s", kAppName, kAppVersion, GetWindowsVersion().c_str());
    if (!OsSupportsExcludeFromCapture())
        LogF(LogLevel::Warn, L"Protection: WDA_EXCLUDEFROMCAPTURE needs Windows 10 2004+ - falling back to WDA_MONITOR (black box)");

    static const wchar_t* kClass = L"InfluShieldNoGuiWnd";
    WNDCLASSW wc{};
    wc.lpfnWndProc   = NoGuiProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = kClass;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    // Never shown and never in the taskbar: just a message sink. It has to be a
    // real top-level window, because SetWindowDisplayAffinity needs one.
    HWND hWnd = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, kAppName, WS_POPUP,
                                0, 0, 1, 1, nullptr, nullptr, hInst, nullptr);
    if (!hWnd) return 1;
    g_hWnd = hWnd;

    // the protection and detection switches are linked, as in the GUI build.
    g_protected = g_settings.autoStart;
    g_settings.detectionEnabled = g_protected;
    SetCaptureProtection(hWnd);
    ApplyHotkey();
    g_keyHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInst, 0);
    if (!g_keyHook) LogF(LogLevel::Warn, L"Screenshot log: keyboard hook failed (error %lu)", GetLastError());

    if (g_settings.detectionEnabled) {
        SetTimer(hWnd, TIMER_DETECT, g_settings.detectIntervalMs, nullptr);
        LogF(LogLevel::Info, L"Recording detection enabled (interval %d ms)", g_settings.detectIntervalMs);
    }
    SetTimer(hWnd, TIMER_TOPMOST, 2000, nullptr);
    AddClipboardFormatListener(hWnd);
    UpdateOverlay();
    TrayCreate(hWnd, hInst);

    LogF(LogLevel::Info, L"No-GUI build: running in the tray, right-click the icon for the menu");

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    TrayDestroyIcon();
    if (once) { ReleaseMutex(once); CloseHandle(once); }
    GdiplusShutdown(g_gdiplusToken);
    return 0;
}
