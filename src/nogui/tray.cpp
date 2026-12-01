#include "nogui.h"

// A tray icon is the whole UI of this build: toggle, preview, config folder, quit.

bool  g_trayVisible = false;
HICON g_trayIcon = nullptr;
UINT  g_taskbarCreatedMsg = 0;
static bool g_trayIconOwned = false;   // false when it is the shared default icon.

namespace {

// The tray icon is the application icon embedded in the .rc (ID 1), loaded at
// the small-icon size of this dpi so it stays sharp on high-dpi trays.
HICON MakeTrayIcon() {
    HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1),
                                   IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON),
                                   LR_DEFAULTCOLOR);
    if (!icon) return LoadIconW(nullptr, IDI_APPLICATION);
    g_trayIconOwned = true;   // LoadImage hands us our own copy, so we destroy it
    return icon;
}

std::wstring TipText() {
    std::wstring t = kAppName;
    t += L" - ";
    if (!g_protected)          t += L"protection off";
    else if (g_captureActive)  t += L"capture covered with black";
    else                       t += L"armed, waiting";
    return t;
}

NOTIFYICONDATAW MakeNid(HWND hWnd) {
    NOTIFYICONDATAW nid{};
    nid.cbSize           = sizeof(nid);
    nid.hWnd             = hWnd;
    nid.uID              = 1;
    nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon            = g_trayIcon;
    std::wstring tip = TipText();
    wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
    return nid;
}

}  // namespace

void TrayCreate(HWND hWnd, HINSTANCE /*inst*/) {
    if (!g_taskbarCreatedMsg)
        g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    if (!g_trayIcon) g_trayIcon = MakeTrayIcon();

    NOTIFYICONDATAW nid = MakeNid(hWnd);
    // NIM_MODIFY after an Explorer restart would fail, so only reuse it when we
    // know the icon is still there.
    if (Shell_NotifyIconW(g_trayVisible ? NIM_MODIFY : NIM_ADD, &nid))
        g_trayVisible = true;
    else if (Shell_NotifyIconW(NIM_ADD, &nid))
        g_trayVisible = true;

    if (g_trayVisible)
        LogF(LogLevel::Ok, L"Tray: icon added");
    else
        LogF(LogLevel::Error, L"Tray: could not add the icon (error %lu) - no-GUI build has no other control", GetLastError());
}

void TrayRemove() {
    if (!g_trayVisible) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd   = g_hWnd;
    nid.uID    = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_trayVisible = false;
}

void TrayUpdateTip() {
    if (!g_trayVisible || !g_hWnd) return;
    NOTIFYICONDATAW nid = MakeNid(g_hWnd);
    nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayShowMenu(HWND hWnd) {
    HMENU m = CreatePopupMenu();
    if (!m) return;

    AppendMenuW(m, MF_STRING | (g_protected ? MF_CHECKED : 0), IDM_TRAY_TOGGLE,
                L"Protection and detection");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_TRAY_PREVIEW, L"Preview the cover (3 s)");
    AppendMenuW(m, MF_STRING, IDM_TRAY_FOLDER,  L"Open settings folder");
    AppendMenuW(m, MF_STRING, IDM_TRAY_LOG,     LogFileExists() ? L"Open log file" : L"Save log file");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_TRAY_EXIT,    L"Exit");

    POINT pt{};
    GetCursorPos(&pt);
    // Without this the menu does not close when you click somewhere else.
    SetForegroundWindow(hWnd);
    UINT cmd = (UINT)TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                    pt.x, pt.y, 0, hWnd, nullptr);
    DestroyMenu(m);
    PostMessageW(hWnd, WM_NULL, 0, 0);

    if (cmd) PostMessageW(hWnd, WM_COMMAND, cmd, 0);
}

void TrayDestroyIcon() {
    if (g_trayIcon && g_trayIconOwned) DestroyIcon(g_trayIcon);
    g_trayIcon = nullptr;
    g_trayIconOwned = false;
}
