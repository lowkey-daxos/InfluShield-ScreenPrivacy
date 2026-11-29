#include "app.h"

// Apps that capture or share the screen. The category decides how the event is
// written to the log: 1 = screen recording, 2 = screen sharing / remote access,
// 3 = screenshot tool.

const MonitoredApp kMonitoredApps[] = {
    // ---- screen recording ----
    { L"obs64.exe", 1 }, { L"obs32.exe", 1 }, { L"obs.exe", 1 },
    { L"Streamlabs OBS.exe", 1 }, { L"Streamlabs Desktop.exe", 1 },
    { L"XSplit.Core.exe", 1 }, { L"XSplitBroadcaster.exe", 1 }, { L"XSplit.Gamecaster.exe", 1 },
    { L"bdcam.exe", 1 }, { L"Bandicam.exe", 1 },
    { L"fraps.exe", 1 }, { L"dxtory.exe", 1 },
    { L"CamtasiaStudio.exe", 1 }, { L"Camtasia.exe", 1 }, { L"CamRecorder.exe", 1 },
    { L"Action.exe", 1 },                                  // Mirillis Action!
    { L"Filmora.exe", 1 }, { L"Wondershare Filmora.exe", 1 },
    { L"PlaysTV.exe", 1 }, { L"FlashBack.exe", 1 },
    { L"ScreenRec.exe", 1 }, { L"Icecream Screen Recorder.exe", 1 },

    // ---- screen sharing / remote access ----
    { L"TeamViewer.exe", 2 }, { L"tv_w32.exe", 2 }, { L"tv_x64.exe", 2 },
    { L"AnyDesk.exe", 2 },
    { L"veyon-master.exe", 2 }, { L"veyon-worker.exe", 2 },
    { L"RustDesk.exe", 2 },
    { L"ToDesk.exe", 2 }, { L"SunloginClient.exe", 2 },
    { L"ScreenConnect.WindowsClient.exe", 2 },

    // ---- screenshot tools ----
    { L"ScreenClippingHost.exe", 3 }, { L"SnippingTool.exe", 3 },
    { L"ScreenSketch.exe", 3 },
    { L"ShareX.exe", 3 }, { L"Greenshot.exe", 3 }, { L"Lightshot.exe", 3 },
    { L"PicPick.exe", 3 }, { L"Snipaste.exe", 3 },
    { L"Snagit32.exe", 3 }, { L"Snagit64.exe", 3 }, { L"SnagitEditor.exe", 3 },
    { L"Gyazo.exe", 3 },
    { L"Flameshot.exe", 3 }, { L"Monosnap.exe", 3 }, { L"Screenpresso.exe", 3 },
    { L"FSCapture.exe", 3 }, { L"LICEcap.exe", 3 },
};
const int kMonitoredCount = (int)(sizeof(kMonitoredApps) / sizeof(kMonitoredApps[0]));

int MonitoredKind(const wchar_t* exe) {
    for (const auto& m : kMonitoredApps)
        if (_wcsicmp(exe, m.exe) == 0) return m.kind;
    return 0;
}
const wchar_t* KindName(int kind) {
    return kind == 2 ? L"Screen sharing" : kind == 3 ? L"Screenshot" : L"Screen recording";
}
// Screenshot tools do not trigger the full-screen overlay (they often sit in the
// tray), only ScreenClippingHost - which exists just while snipping.
bool AppDrivesOverlay(const wchar_t* exe, int kind) {
    return kind != 3 || _wcsicmp(exe, L"ScreenClippingHost.exe") == 0;
}


// ---------- detection ----------
bool g_detectionPrimed = false;   // first scan only records the current state
bool g_detectionChanged = false;  // did the last scan change any app list?

bool SameAppList(const std::vector<DetectedApp>& a, const std::vector<DetectedApp>& b) {
    if (a.size() != b.size()) return false;
    for (auto& x : a) {
        bool found = false;
        for (auto& y : b) if (_wcsicmp(x.name.c_str(), y.name.c_str()) == 0) { found = true; break; }
        if (!found) return false;
    }
    return true;
}

void DetectCaptureApps() {
    std::vector<DetectedApp> prev = g_detectedApps;
    std::vector<DetectedApp> prevShots = g_shotApps;
    bool prevActive = g_captureActive;
    g_detectedApps.clear();
    g_shotApps.clear();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD myPid = GetCurrentProcessId();
    auto addUnique = [](std::vector<DetectedApp>& v, const wchar_t* name, DWORD pid) {
        for (auto& x : v) if (_wcsicmp(x.name.c_str(), name) == 0) return;  // one row per app name
        v.push_back({ name, pid });
    };
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == myPid) continue;
            int kind = MonitoredKind(pe.szExeFile);
            if (!kind) continue;
            if (kind == 3) addUnique(g_shotApps, pe.szExeFile, pe.th32ProcessID);
            if (AppDrivesOverlay(pe.szExeFile, kind))
                addUnique(g_detectedApps, pe.szExeFile, pe.th32ProcessID);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    g_captureActive = !g_detectedApps.empty();
    g_detectionChanged = (g_captureActive != prevActive) ||
                         !SameAppList(g_detectedApps, prev) || !SameAppList(g_shotApps, prevShots);

    // The overlay must already be up before the event is logged, so the entry
    // reflects the real state (green = covered, red = not covered).
    UpdateOverlay();

    auto has = [](const std::vector<DetectedApp>& v, const DetectedApp& a) {
        for (auto& x : v) if (_wcsicmp(x.name.c_str(), a.name.c_str()) == 0) return true;
        return false;
    };
    // Capture events go to the log in red, with the protection state at that moment.
    for (auto& a : g_detectedApps) {
        if (has(prev, a)) continue;
        int kind = MonitoredKind(a.name.c_str());
        wchar_t d[192];
        swprintf_s(d, L"%s (PID %lu) started", a.name.c_str(), a.pid);
        LogCaptureEvent(KindName(kind), d, a.name);
    }
    for (auto& p : prev) {
        if (has(g_detectedApps, p)) continue;
        int kind = MonitoredKind(p.name.c_str());
        LogF(LogLevel::Info, L"%s: %s (PID %lu) stopped", KindName(kind), p.name.c_str(), p.pid);
    }
    // Screenshot tools that are not part of the overlay trigger set.
    // Some of them (e.g. Snipping Tool) sit in the background all day, so the very
    // first scan only records the current state instead of reporting a screenshot.
    if (!g_detectionPrimed) {
        g_detectionPrimed = true;
        g_detectionChanged = true;
        if (!g_detectedApps.empty() || !g_shotApps.empty())
            LogF(LogLevel::Info, L"Detection: %zu capture app(s) and %zu screenshot tool(s) already running",
                 g_detectedApps.size(), g_shotApps.size());
        return;
    }
    for (auto& a : g_shotApps) {
        if (has(prevShots, a)) continue;
        wchar_t d[192];
        swprintf_s(d, L"%s (PID %lu) started", a.name.c_str(), a.pid);
        LogCaptureEvent(L"Screenshot", d, a.name);
    }
    for (auto& p : prevShots) {
        if (has(g_shotApps, p)) continue;
        LogF(LogLevel::Info, L"Screenshot: %s (PID %lu) closed", p.name.c_str(), p.pid);
    }
}

std::wstring JoinDetected(size_t maxShow) {
    if (g_detectedApps.empty()) return L"";
    std::wstring r;
    size_t n = (std::min)(maxShow, g_detectedApps.size());
    for (size_t i = 0; i < n; i++) {
        if (i) r += L", ";
        r += g_detectedApps[i].name;
    }
    if (g_detectedApps.size() > n) {
        wchar_t b[32];
        swprintf_s(b, L" and %zu more", g_detectedApps.size() - n);
        r += b;
    }
    return r;
}

