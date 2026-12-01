#include "core.h"

// The cover is a full-screen layered window with WDA_MONITOR applied (set in
// CreateOverlayWindow). WDA_MONITOR is the official Windows API: the window is
// displayed normally on the monitor and every capture (screen recording,
// screenshot, desktop duplication) sees a black rectangle instead.
//
// To keep the user's monitor untouched, the real cover is layered at alpha 1:
// effectively invisible locally, fully black in the capture (alpha 0 is not
// enough - Windows then leaves it out of the capture completely). The preview
// and the fallback for systems without WDA_MONITOR use alpha 255, which paints
// the black cover on screen as well.
void RenderOverlay() {
    if (!g_overlayWnd) return;

    const BYTE alpha = (g_overlayPreview || g_overlayForceOpaque) ? 255 : 1;

    // do not touch the window when the state has not changed; this runs from
    // the detection timer.
    COLORREF key = 0;
    BYTE current = 0;
    DWORD flags = 0;
    if (GetLayeredWindowAttributes(g_overlayWnd, &key, &current, &flags) &&
        (flags & LWA_ALPHA) && current == alpha)
        return;

    SetLayeredWindowAttributes(g_overlayWnd, 0, alpha, LWA_ALPHA);
    InvalidateRect(g_overlayWnd, nullptr, TRUE);   // WM_PAINT fills it black
}
