#pragma once

#include "core.h"

// Shared between nogui_main.cpp and nogui_tray.cpp.
// The no-GUI build has no visible window, so the tray icon is the only way to
// reach the settings and to quit.

#define WM_TRAYICON (WM_APP + 1)

enum : UINT {
    IDM_TRAY_TOGGLE  = 1001,
    IDM_TRAY_PREVIEW = 1002,
    IDM_TRAY_FOLDER  = 1003,
    IDM_TRAY_EXIT    = 1004,
    IDM_TRAY_LOG     = 1005,
};

void TrayCreate(HWND hWnd, HINSTANCE inst);
void TrayRemove();
void TrayUpdateTip();
void TrayShowMenu(HWND hWnd);
void TrayDestroyIcon();

extern bool  g_trayVisible;
extern HICON g_trayIcon;
extern UINT  g_taskbarCreatedMsg;
