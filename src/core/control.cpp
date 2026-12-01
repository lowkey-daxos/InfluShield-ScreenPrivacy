#include "core.h"

// Control-plane logic shared by both builds. It used to live in actions.cpp,
// which is GUI-only, so the no-GUI build links this file instead.

void LoadOverlayImage() {
    delete g_ovImage; g_ovImage = nullptr;
    if (g_ov.imagePath.empty()) return;
    g_ovImage = new Gdiplus::Image(g_ov.imagePath.c_str());
    if (g_ovImage->GetLastStatus() != Ok) {
        LogF(LogLevel::Warn, L"Overlay: failed to load image: %s", g_ov.imagePath.c_str());
        delete g_ovImage; g_ovImage = nullptr;
    }
}

void LogToggle(const wchar_t* name, bool on) {
    LogF(LogLevel::Info, L"Setting: %s = %s", name, on ? L"on" : L"off");
}

// The protection and detection switches are linked: both are always on or off together.
void SetDetection(HWND h, bool on) {
    g_settings.detectionEnabled = on;
    g_protected = on;
    if (on) {
        SetTimer(h, TIMER_DETECT, g_settings.detectIntervalMs, nullptr);
        DetectCaptureApps();            // updates captureActive and the cover
    } else {
        KillTimer(h, TIMER_DETECT);
        EndScreenshotCover();
        g_detectedApps.clear();
        g_shotApps.clear();
        g_detectionPrimed = false;
        g_captureActive = false;
        UpdateOverlay();
    }
    SetCaptureProtection(h);            // the window hiding does not depend on the switches
    LogToggle(L"Protection and detection", on);
    SaveSettings();
    if (h) InvalidateRect(h, nullptr, FALSE);
}
