#include "app.h"

// ---------- dashboard ----------
void DrawDashboard(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawHeader(g, F, cx, cy, L"Dashboard", L"Screen capture protection");

    // One shared grey panel for the status row, the tiles and the recent events.
    int y = cy + 56, h1 = 76;
    int th = 72, gap = 16, tw = (cw - 2 * gap) / 3;
    int eh = 222;
    const int panelH = h1 + 12 + th + 12 + eh;
    FillRound(g, (REAL)cx, (REAL)y, (REAL)cw, (REAL)panelH, 12.0f, kPanel);

    Pen sep(Color(255, 44, 44, 62), 1.0f);

    // --- status row with a small switch ---
    Color sc = g_protected ? kGreen : Color(255, 130, 130, 145);
    SolidBrush dot(sc);
    g->FillEllipse(&dot, (REAL)cx + 26.0f, (REAL)y + (h1 - 14) / 2.0f, 14.0f, 14.0f);
    DrawTxt(g, g_protected ? L"Protection is on" : L"Protection is off", &F->big,
            (REAL)cx + 52, (REAL)y + 14, (REAL)cw - 220, 28, kText);

    const wchar_t* subTxt;
    if (g_protected && IsProtectionActive() && g_captureActive) subTxt = L"Recording detected - the overlay is shown in screenshots & recordings";
    else if (g_protected && IsProtectionActive())                subTxt = L"Armed - the overlay appears as soon as a recording is detected";
    else if (g_protected)                                        subTxt = L"Enabled, but the selected mode does not use protection (see Settings)";
    else if (g_settings.hotkeyEnabled)                           subTxt = L"Turn on with the switch on the right or with Ctrl + Shift + S";
    else                                                         subTxt = L"Turn on with the switch on the right";
    DrawTxt(g, subTxt, &F->smallF, (REAL)cx + 52, (REAL)y + 42, (REAL)cw - 220, 18, kSub);

    int sw = 60, sh = 32;
    int sx = cx + cw - 24 - sw, sy = y + (h1 - sh) / 2;
    DrawSwitch(g, sx, sy, sw, sh, g_protected, g_hoverId == H_TOGGLE);
    DrawTxt(g, g_protected ? L"ON" : L"OFF", &F->pill, (REAL)sx - 46, (REAL)sy, 40, (REAL)sh,
            g_protected ? kGreen : kSub, StringAlignmentFar, StringAlignmentCenter);
    AddHit(sx - 50, sy - 8, sx + sw + 8, sy + sh + 8, H_TOGGLE);

    g->DrawLine(&sep, (REAL)(cx + 18), (REAL)(y + h1 + 6), (REAL)(cx + cw - 18), (REAL)(y + h1 + 6));

    // --- three tiles ---
    y += h1 + 12;
    auto tile = [&](int i, const wchar_t* label, const wchar_t* value, Color vc, const std::wstring& sub) {
        int tx = cx + i * (tw + gap);
        DrawTxt(g, label, &F->sec, (REAL)tx + 18, (REAL)y + 12, (REAL)tw - 36, 14, kSub);
        DrawTxt(g, value, &F->h2, (REAL)tx + 18, (REAL)y + 29, (REAL)tw - 36, 20, vc,
                StringAlignmentNear, StringAlignmentNear, true);
        DrawTxt(g, sub.c_str(), &F->tiny, (REAL)tx + 18, (REAL)y + 51, (REAL)tw - 36, 16, kSub,
                StringAlignmentNear, StringAlignmentNear, true);
    };
    tile(0, L"MODE", g_settings.hideOnCapture ? L"Hide in capture" : L"Show in capture", kText,
         MethodName(g_settings.method));

    tile(1, L"CURSOR", g_cursorHidden ? L"Hidden in capture" : L"Normal", kText,
         g_overlayWnd ? L"Overlay: active" : (g_protected ? L"Overlay: armed" : L"Overlay: inactive"));

    if (!g_settings.detectionEnabled)  tile(2, L"DETECTION", L"Disabled", kSub, L"Enable in the Detection tab");
    else if (g_captureActive)          tile(2, L"DETECTION", L"Recording detected", kRed, JoinDetected(2));
    else {
        std::wstring chk = L"Checked every " + std::to_wstring(g_settings.detectIntervalMs) + L" ms";
        tile(2, L"DETECTION", L"All clear", kGreen, chk);
    }

    // thin dividers between the tiles
    g->DrawLine(&sep, (REAL)(cx + tw + gap / 2), (REAL)(y + 14), (REAL)(cx + tw + gap / 2), (REAL)(y + th - 14));
    g->DrawLine(&sep, (REAL)(cx + 2 * tw + gap + gap / 2), (REAL)(y + 14),
                (REAL)(cx + 2 * tw + gap + gap / 2), (REAL)(y + th - 14));
    g->DrawLine(&sep, (REAL)(cx + 18), (REAL)(y + th + 6), (REAL)(cx + cw - 18), (REAL)(y + th + 6));

    // --- recent events ---
    y += th + 12;
    DrawTxt(g, L"RECENT EVENTS", &F->sec, (REAL)cx + 20, (REAL)y + 16, 300, 14, kSub);

    bool hovLog = g_hoverId == H_GOTO_LOG;
    DrawTxt(g, L"View full log  →", &F->smallF, (REAL)cx + cw - 220, (REAL)y + 13, 200, 18,
            hovLog ? kText : Color(255, 120, 160, 255), StringAlignmentFar);
    AddHit(cx + cw - 220, y + 8, cx + cw - 12, y + 32, H_GOTO_LOG);

    if (g_log.empty()) {
        DrawTxt(g, L"No entries yet.", &F->body, (REAL)cx + 20, (REAL)y + 50, 300, 18, kSub);
    } else {
        // newest entries at the bottom; long messages wrap instead of being trimmed
        const REAL listX = (REAL)cx + 20, listW = (REAL)cw - 40;
        const REAL msgW = listW - 64;
        const REAL top = (REAL)y + 40, bottom = (REAL)(y + eh) - 12;
        const REAL avail = bottom - top;
        int n = (int)g_log.size(), start = n;
        REAL used = 0.0f;
        for (int i = n - 1; i >= 0; i--) {
            REAL h = WrappedLogH(g, F, g_log[i], msgW) + 3.0f;
            if (start != n && used + h > avail) break;
            used += h;
            start = i;
        }
        REAL ry = top;
        for (int i = start; i < n; i++) {
            DrawLogBlock(g, F, g_log[i], listX, ry, listW);
            ry += WrappedLogH(g, F, g_log[i], msgW) + 3.0f;
            if (ry > bottom) break;
        }
    }
    if (g_settings.hotkeyEnabled)
        DrawTxt(g, L"Quick toggle: Ctrl + Shift + S", &F->smallF,
                (REAL)cx, (REAL)(y + eh + 12), 400, 18, kSub);
}

// ---------- detection ----------
void DrawDetection(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    const int total = kMonitoredCount;
    const int cols = 4;
    const int needRows = (total + cols - 1) / cols;
    const int cardY = cy + 382;                               // card top in unscrolled coordinates
    const int rows = g_showAllMonitored ? needRows : (std::min)(needRows, 5);
    const int cardH = rows * 18 + 16;
    const int contentBottom = cardY + cardH + 24;              // card + hint line
    const int maxScroll = g_showAllMonitored ? (std::max)(0, contentBottom - (WIN_H - 12)) : 0;
    if (g_detScroll > maxScroll) g_detScroll = maxScroll;
    if (g_detScroll < 0) g_detScroll = 0;
    const int off = g_detScroll;

    GraphicsState state = g->Save();
    g->SetClip(RectF((REAL)SIDEBAR_W, (REAL)TITLEBAR_H,
                     (REAL)(WIN_W - SIDEBAR_W), (REAL)(WIN_H - TITLEBAR_H)));

    DrawHeader(g, F, cx, cy - off, L"Detection", L"Looking for apps that can capture or share the screen");

    int y = cy + 56 - off, h1 = 68;
    FillRound(g, (REAL)cx, (REAL)y, (REAL)cw, (REAL)h1, 12.0f, kPanel);
    Color dc = !g_settings.detectionEnabled ? Color(255, 130, 130, 145) : (g_captureActive ? kRed : kGreen);
    SolidBrush dd(dc); g->FillEllipse(&dd, (REAL)cx + 26.0f, (REAL)y + (h1 - 16) / 2.0f, 16.0f, 16.0f);

    const wchar_t* t1 = !g_settings.detectionEnabled ? L"Detection is off"
                       : g_captureActive ? L"Recording detected" : L"No recording";
    std::wstring t2 = !g_settings.detectionEnabled ? L"Turn on with the switch on the right"
                    : g_captureActive ? JoinDetected(3) : L"No known capture app was found";
    DrawTxt(g, t1, &F->h2, (REAL)cx + 56, (REAL)y + 14, (REAL)cw - 260, 22, kText);
    DrawTxt(g, t2.c_str(), &F->smallF, (REAL)cx + 56, (REAL)y + 38, (REAL)cw - 260, 18, kSub,
            StringAlignmentNear, StringAlignmentNear, true);

    int sw = 52, sh = 28, sx = cx + cw - 24 - sw, sy = y + (h1 - sh) / 2;
    DrawSwitch(g, sx, sy, sw, sh, g_settings.detectionEnabled, g_hoverId == H_DET_TOGGLE);
    DrawTxt(g, L"Automatic detection", &F->tiny, (REAL)sx - 150, (REAL)sy, 140, (REAL)sh, kSub,
            StringAlignmentFar, StringAlignmentCenter);
    AddHit(sx - 154, sy - 8, sx + sw + 8, sy + sh + 8, H_DET_TOGGLE);

    // --- running apps ---
    y += h1 + 16;
    {
        wchar_t head[64]; swprintf_s(head, L"RUNNING CAPTURE APPS (%zu)", g_detectedApps.size());
        DrawSection(g, F, cx, y + 8, head);
        DrawButton(g, F, cx + cw - 110, y, 110, 30, L"Refresh", H_REFRESH, false);
        y += 36;

        int lh = 5 * 28 + 32;
        FillRound(g, (REAL)cx, (REAL)y, (REAL)cw, (REAL)lh, 12.0f, kPanel);
        if (g_detectedApps.empty()) {
            DrawTxt(g, L"No known capture apps are running.", &F->body,
                    (REAL)cx + 20, (REAL)y + 16, (REAL)cw - 40, 20, kSub);
        } else {
            int n = (int)g_detectedApps.size(), show = (std::min)(5, n);
            for (int i = 0; i < show; i++) {
                REAL ry = (REAL)y + 8 + i * 28.0f;
                SolidBrush rd(kRed); g->FillEllipse(&rd, (REAL)cx + 22.0f, ry + 10.0f, 8.0f, 8.0f);
                DrawTxt(g, g_detectedApps[i].name.c_str(), &F->bold, (REAL)cx + 42, ry, 360, 28, kText,
                        StringAlignmentNear, StringAlignmentCenter);
                wchar_t pid[32]; swprintf_s(pid, L"PID %lu", g_detectedApps[i].pid);
                DrawTxt(g, pid, &F->logF, (REAL)cx + cw - 140, ry, 120, 28, kSub, StringAlignmentFar, StringAlignmentCenter);
            }
            if (n > show) {
                wchar_t more[48]; swprintf_s(more, L"… and %d more", n - show);
                DrawTxt(g, more, &F->tiny, (REAL)cx + 42, (REAL)y + lh - 20, 300, 16, kSub);
            }
        }
        y += lh + 14;
    }

    // --- monitored processes (grows over the whole tab when "Show all" is on) ---
    wchar_t head2[80]; swprintf_s(head2, L"MONITORED PROCESSES (%d)", total);
    DrawSection(g, F, cx, y, head2);

    if (needRows > 5) {
        bool hov = g_hoverId == H_DET_SHOWALL;
        DrawTxt(g, g_showAllMonitored ? L"Show less  ←" : L"Show all  →", &F->smallF,
                (REAL)(cx + cw - 200), (REAL)y, 200, 18,
                hov ? kText : Color(255, 120, 160, 255), StringAlignmentFar);
        AddHit(cx + cw - 200, y - 2, cx + cw, y + 18, H_DET_SHOWALL);
    }

    y += 20;
    FillRound(g, (REAL)cx, (REAL)y, (REAL)cw, (REAL)cardH, 12.0f, kPanel);
    int colW = cw / cols;
    int shown = (std::min)(total, rows * cols);   // never draw rows outside the card
    for (int i = 0; i < shown; i++) {
        int col = i % cols, row = i / cols;
        const wchar_t* name = kMonitoredApps[i].exe;
        bool running = false;
        for (auto& a : g_detectedApps) if (_wcsicmp(a.name.c_str(), name) == 0) running = true;
        for (auto& a : g_shotApps)     if (_wcsicmp(a.name.c_str(), name) == 0) running = true;
        DrawTxt(g, name, &F->logF, (REAL)cx + 20 + col * colW, (REAL)y + 8 + row * 18.0f,
                (REAL)colW - 30, 18, running ? kRed : Color(255, 150, 150, 168),
                StringAlignmentNear, StringAlignmentNear, true);
    }
    DrawTxt(g, L"Name-based detection, checked several times per second. Capture events are logged in the Log tab.",
            &F->tiny, (REAL)cx, (REAL)(y + cardH + 8), (REAL)cw, 16, kSub);

    g->Restore(state);

    // page scrollbar – runs along the whole right side of the Detection tab
    if (maxScroll > 0) {
        REAL tx = (REAL)(WIN_W - 12), ty = (REAL)(TITLEBAR_H + 8);
        REAL tH = (REAL)(WIN_H - TITLEBAR_H - 16);
        REAL totalH = (REAL)(contentBottom - (cy - 8));
        REAL thumb = (std::max)(28.0f, tH * (REAL)(WIN_H - TITLEBAR_H) / totalH);
        REAL frac = (REAL)g_detScroll / (REAL)maxScroll;
        FillRound(g, tx, ty, 4, tH, 2.0f, Color(255, 42, 42, 58));
        FillRound(g, tx, ty + (tH - thumb) * frac, 4, thumb, 2.0f, Color(255, 110, 110, 135));
    }
}

// ---------- log ----------
void DrawLogTab(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawTxt(g, L"Log", &F->h1, (REAL)cx, (REAL)cy, 200, 40, kText);
    {
        StringFormat tf(StringFormat::GenericTypographic());
        RectF tb;
        GraphicsState st = g->Save();
        g->ResetTransform();
        g->MeasureString(L"Log", -1, &F->h1, PointF(0.0f, 0.0f), &tf, &tb);
        g->Restore(st);
        DrawTxt(g, L"- kept in memory until you create a file", &F->smallF, (REAL)cx + tb.Width + 8.0f, (REAL)cy + 13, 400, 18, kSub);
    }

    int ly = cy + 46, lh = WIN_H - 40 - ly;
    FillRound(g, (REAL)cx, (REAL)ly, (REAL)cw, (REAL)lh, 12.0f, Color(255, 26, 26, 38));

    // two full-width buttons at the bottom of the grey box
    const int btnH = 36;
    int by = ly + lh - 12 - btnH, bw = (cw - 24 - 8) / 2;
    {
        Pen sep(Color(255, 44, 44, 62), 1.0f);
        g->DrawLine(&sep, (REAL)(cx + 12), (REAL)(by - 8), (REAL)(cx + cw - 12), (REAL)(by - 8));
    }
    DrawButton(g, F, cx + 12,            by, bw, btnH, L"Clear log",     H_LOG_CLEAR, false);
    const wchar_t* logBtn = LogFileExists() ? L"Open log file" : L"Create log file";
    DrawButton(g, F, cx + 12 + bw + 8,   by, bw, btnH, logBtn,           H_LOG_OPEN,  false);

    const int entryGap = 3;                      // gap between two entries
    const int contentTop = ly + 10;
    const int contentBottom = by - 8;            // just above the separator line
    const REAL msgW = (REAL)cw - 44 - 64;        // width of the message column
    int n = (int)g_log.size();

    if (n == 0) {
        DrawTxt(g, L"No entries yet.", &F->body, (REAL)cx + 20, (REAL)ly + 16, 300, 18, kSub);
        return;
    }

    // how many entries fit into the box with the newest one at the bottom
    int fit = 0;
    {
        REAL y = (REAL)contentBottom;
        for (int i = n - 1; i >= 0; i--) {
            REAL h = WrappedLogH(g, F, g_log[i], msgW) + entryGap;
            if (y - h < (REAL)contentTop - 0.01f) break;
            y -= h;
            fit++;
        }
    }
    int maxScroll = (std::max)(0, n - fit);
    if (g_logScroll > maxScroll) g_logScroll = maxScroll;
    if (g_logScroll < 0) g_logScroll = 0;

    int end = (std::max)(1, n - g_logScroll);    // newest entry + 1 shown in the view
    const REAL areaH = (REAL)(contentBottom - contentTop);

    // take as many entries as fit above the newest one
    int start = end;
    REAL used = 0.0f;
    for (int i = end - 1; i >= 0; i--) {
        REAL h = WrappedLogH(g, F, g_log[i], msgW) + entryGap;
        if (start != end && used + h > areaH + 0.01f) break;
        used += h;
        start = i;
    }

    GraphicsPath clip; AddRoundedRect(clip, RectF((REAL)cx, (REAL)ly, (REAL)cw, (REAL)lh), 12.0f);
    g->SetClip(&clip);
    // entries start at the top of the box and grow downwards
    REAL y = (REAL)contentTop;
    for (int i = start; i < end; i++) {
        const LogEntry& e = g_log[i];
        DrawLogBlock(g, F, e, (REAL)cx + 16, y, (REAL)cw - 44);
        y += WrappedLogH(g, F, e, msgW) + entryGap;
        if (y > (REAL)contentBottom) break;
    }
    g->ResetClip();

    if (n > fit) {
        REAL tx = (REAL)cx + cw - 12, ty = (REAL)contentTop;
        REAL tH = (REAL)(contentBottom - contentTop);
        FillRound(g, tx, ty, 4, tH, 2.0f, Color(255, 40, 40, 56));
        REAL thumb = (std::max)(24.0f, tH * fit / n);
        REAL frac = maxScroll > 0 ? 1.0f - (REAL)g_logScroll / (REAL)maxScroll : 1.0f;
        FillRound(g, tx, ty + (tH - thumb) * frac, 4, thumb, 2.0f, Color(255, 110, 110, 135));
    }
    if (g_logScroll > 0)
        DrawTxt(g, L"Scrolled up – scroll down to return to the newest", &F->tiny,
                (REAL)cx + 16, (REAL)(ly + lh + 4), 400, 14, kSub);
}

// ---------- overlay ----------
int DrawSectionHead(Graphics* g, UiFonts* F, int x, int y, int w, const wchar_t* title);

void DrawOverlayTab(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawHeader(g, F, cx, cy, L"Overlay", L"cover shown in screenshots and recordings");
    const wchar_t* pillText = L"APPLIED – shown in screenshots & recordings";
    int pillW = (int)(MeasureTextW(g, pillText, &F->pill) + 24 + 0.5);   // 12 px of air on each side
    FillRound(g, (REAL)(cx + cw - pillW), (REAL)cy + 6, (REAL)pillW, 26, 13.0f, Color(40, 76, 175, 80));
    DrawTxt(g, pillText, &F->pill, (REAL)(cx + cw - pillW), (REAL)cy + 6,
            (REAL)pillW, 26, kGreen, StringAlignmentCenter, StringAlignmentCenter);

    OverlayCfg& o = g_ov;
    const Swatch& cs = kSwatches[o.swatch];
    const int leftW = 396, gap = 24;
    const int lx = cx;
    const int px = cx + leftW + gap;
    const int pw = cw - leftW - gap;
    const bool hasImg = !o.imagePath.empty();
    const int mode = OvMode();
    int y = cy + 52;

    // One shared grey panel for the whole tab: background / image / text on the left
    // and the live preview with its summary on the right.
    const int bgH = 204, imgH = 116, txtH = 124;
    const int panelH = bgH + imgH + txtH + 24;
    FillRound(g, (REAL)cx, (REAL)y, (REAL)cw, (REAL)panelH, 12.0f, kPanel);
    Pen sep(Color(255, 44, 44, 62), 1.0f);
    g->DrawLine(&sep, (REAL)(px - gap / 2), (REAL)(y + 18),
                (REAL)(px - gap / 2), (REAL)(y + panelH - 18));

    // ---------- background: colour + how it is drawn + opacity ----------
    {
        const int h = bgH;
        int yy = DrawSectionHead(g, F, lx, y, leftW, L"BACKGROUND");

        const int inner = leftW - 36, n = 8, sw = 30;
        const int sg = (inner - n * sw) / (n - 1);
        for (int i = 0; i < n; i++) {
            int sx = lx + 18 + i * (sw + sg);
            const Swatch& s = kSwatches[i];
            SolidBrush sb(Color(255, s.r, s.g, s.b));
            g->FillEllipse(&sb, (REAL)sx, (REAL)yy, (REAL)sw, (REAL)sw);
            Pen ring(i == o.swatch ? Color(255, 255, 255, 255)
                                   : (g_hoverId == H_OV_SWATCH0 + i ? Color(255, 170, 170, 185) : Color(255, 70, 70, 90)),
                     i == o.swatch ? 2.5f : 1.5f);
            g->DrawEllipse(&ring, (REAL)sx, (REAL)yy, (REAL)sw, (REAL)sw);
            AddHit(sx - 2, yy - 2, sx + sw + 2, yy + sw + 2, H_OV_SWATCH0 + i);
        }

        wchar_t hex[96];
        swprintf_s(hex, L"#%02X%02X%02X   %s", cs.r, cs.g, cs.b, cs.name);
        DrawTxt(g, hex, &F->logF, (REAL)(lx + 18), (REAL)(yy + 38), (REAL)inner, 18,
                hasImg ? Color(255, 115, 115, 132) : kSub);

        DrawTxt(g, L"DRAW AS", &F->sec, (REAL)(lx + 18), (REAL)(yy + 64), 140, 14, kSub);
        const wchar_t* styles[2] = { L"Solid color", L"Gradient" };
        DrawSegmented(g, F, lx + 18, yy + 82, 250, 28, styles, 2, o.mode == 2 ? 1 : 0, H_OV_STYLE0, !hasImg);

        DrawTxt(g, L"OPACITY", &F->sec, (REAL)(lx + 18), (REAL)(yy + 120), 140, 14, kSub);
        int trk = yy + 142;
        g_sliderX = lx + 18; g_sliderW = 240;
        FillRound(g, (REAL)g_sliderX, (REAL)trk, (REAL)g_sliderW, 6, 3.0f, Color(255, 50, 50, 70));
        FillRound(g, (REAL)g_sliderX, (REAL)trk, (REAL)(g_sliderW * o.opacity / 100), 6, 3.0f, kGreen);
        REAL kx = (REAL)(g_sliderX + g_sliderW * o.opacity / 100);
        SolidBrush kb(Color(255, 255, 255, 255));
        g->FillEllipse(&kb, kx - 9, (REAL)trk - 6, 18.0f, 18.0f);
        wchar_t pc[16]; swprintf_s(pc, L"%d %%", o.opacity);
        DrawTxt(g, pc, &F->bold, (REAL)(g_sliderX + g_sliderW + 16), (REAL)(trk - 9), 70, 20, kText,
                StringAlignmentNear, StringAlignmentCenter);
        AddHit(g_sliderX - 10, trk - 12, g_sliderX + g_sliderW + 10, trk + 18, H_OV_SLIDER);
        y += h + 6;
        g->DrawLine(&sep, (REAL)(lx + 18), (REAL)y, (REAL)(lx + leftW - 18), (REAL)y);
        y += 6;
    }

    // ---------- image ----------
    {
        const int h = imgH;
        int yy = DrawSectionHead(g, F, lx, y, leftW, L"IMAGE");
        const int browseW = 96;
        const int boxW = leftW - 36 - browseW - 8;

        FillRound(g, (REAL)(lx + 18), (REAL)yy, (REAL)boxW, 30, 8.0f, Color(255, 25, 25, 38));
        std::wstring shown = hasImg ? o.imagePath : L"No image – the color background is used";
        DrawTxt(g, shown.c_str(), &F->smallF, (REAL)(lx + 30), (REAL)yy, (REAL)(boxW - 24), 30,
                hasImg ? Color(255, 205, 205, 215) : Color(255, 130, 130, 148),
                StringAlignmentNear, StringAlignmentCenter, true);
        DrawButton(g, F, lx + 18 + boxW + 8, yy, browseW, 30, L"Browse…", H_OV_IMGPICK, false);

        DrawTxt(g, L"FIT", &F->sec, (REAL)(lx + 18), (REAL)(yy + 38), 34, 28, kSub,
                StringAlignmentNear, StringAlignmentCenter);
        const wchar_t* fits[3] = { L"Fill", L"Stretch", L"Center" };
        DrawSegmented(g, F, lx + 52, yy + 38, 190, 28, fits, 3, o.fit, H_OV_FIT0, hasImg);
        if (hasImg)
            DrawButton(g, F, lx + leftW - 18 - 104, yy + 37, 104, 30, L"Remove", H_OV_IMGCLEAR, false);
        y += h + 6;
        g->DrawLine(&sep, (REAL)(lx + 18), (REAL)y, (REAL)(lx + leftW - 18), (REAL)y);
        y += 6;
    }

    // ---------- text ----------
    {
        const int h = txtH;
        int yy = DrawSectionHead(g, F, lx, y, leftW, L"TEXT");
        DrawCheckRow(g, F, lx + 8, yy, leftW - 16, 38, o.showText, L"Show text on overlay",
                     L"Short caption in the centre of the screen", H_OV_TEXTCHK);

        bool thov = g_hoverId == H_OV_TEXTSEL;
        BYTE ta = o.showText ? 255 : 110;
        FillRound(g, (REAL)(lx + 18), (REAL)(yy + 44), (REAL)(leftW - 36), 30, 8.0f,
                  thov && o.showText ? Color(255, 40, 40, 58) : Color(255, 25, 25, 38));
        DrawTxt(g, kOvTextPresets[o.textPreset], &F->smallF, (REAL)(lx + 30), (REAL)(yy + 44),
                (REAL)(leftW - 110), 30, Color(ta, 215, 215, 228), StringAlignmentNear, StringAlignmentCenter);
        DrawTxt(g, L"change ›", &F->tiny, (REAL)(lx + 18), (REAL)(yy + 44), (REAL)(leftW - 48), 30,
                Color(ta, 120, 120, 140), StringAlignmentFar, StringAlignmentCenter);
        if (o.showText) AddHit(lx + 18, yy + 44, lx + leftW - 18, yy + 74, H_OV_TEXTSEL);
    }

    // ---------- preview (right half of the shared panel) ----------
    int py = cy + 52;
    const int prevW = pw - 36;
    const int prevH = prevW * 9 / 16;
    DrawTxt(g, L"PREVIEW", &F->sec, (REAL)(px + 18), (REAL)(py + 14), (REAL)(pw - 36), 16, kSub);
    RectF pv((REAL)(px + 18), (REAL)(py + 40), (REAL)prevW, (REAL)prevH);

    GraphicsPath clip; AddRoundedRect(clip, pv, 10.0f);
    g->SetClip(&clip);
    {   // desktop mockup
        LinearGradientBrush bgG(pv, Color(255, 60, 92, 150), Color(255, 22, 30, 58), 45.0f);
        g->FillRectangle(&bgG, pv);
        SolidBrush w1(Color(255, 236, 238, 244)), w2(Color(255, 52, 56, 74)), bar(Color(255, 200, 204, 216));
        g->FillRectangle(&w1, pv.X + 14, pv.Y + 14, pv.Width * 0.52f, pv.Height * 0.52f);
        g->FillRectangle(&bar, pv.X + 14, pv.Y + 14, pv.Width * 0.52f, 10.0f);
        g->FillRectangle(&w2, pv.X + pv.Width * 0.40f, pv.Y + pv.Height * 0.38f, pv.Width * 0.5f, pv.Height * 0.5f);
        SolidBrush tb(Color(200, 20, 24, 36));
        g->FillRectangle(&tb, pv.X, pv.Y + pv.Height - 12, pv.Width, 12.0f);
    }
    BYTE a = (BYTE)(o.opacity * 255 / 100);
    if (mode == 0) {
        SolidBrush ob(Color(a, cs.r, cs.g, cs.b)); g->FillRectangle(&ob, pv);
    } else if (mode == 2) {
        LinearGradientBrush gb(pv, Color(a, cs.r, cs.g, cs.b),
                               Color(a, (BYTE)(cs.r / 4), (BYTE)(cs.g / 4), (BYTE)(cs.b / 4)), 60.0f);
        g->FillRectangle(&gb, pv);
    } else {
        SolidBrush base(Color(a, 24, 24, 34)); g->FillRectangle(&base, pv);
        if (g_ovImage && g_ovImage->GetLastStatus() == Ok && g_ovImage->GetWidth() > 0) {
            REAL iw = (REAL)g_ovImage->GetWidth(), ih = (REAL)g_ovImage->GetHeight();
            RectF dst = pv;
            if (o.fit == 0) {               // fill (cover)
                REAL sc = (std::max)(pv.Width / iw, pv.Height / ih);
                dst = RectF(pv.X + (pv.Width - iw * sc) / 2, pv.Y + (pv.Height - ih * sc) / 2, iw * sc, ih * sc);
            } else if (o.fit == 2) {        // center (fits)
                REAL sc = (std::min)(1.0f, (std::min)(pv.Width / iw, pv.Height / ih));
                dst = RectF(pv.X + (pv.Width - iw * sc) / 2, pv.Y + (pv.Height - ih * sc) / 2, iw * sc, ih * sc);
            }
            ColorMatrix cm = { 1,0,0,0,0,  0,1,0,0,0,  0,0,1,0,0,  0,0,0,(REAL)o.opacity / 100.0f,0,  0,0,0,0,1 };
            ImageAttributes ia2; ia2.SetColorMatrix(&cm);
            g->DrawImage(g_ovImage, dst, 0, 0, iw, ih, UnitPixel, &ia2);
        } else {
            DrawTxt(g, L"Image cannot be loaded", &F->smallF,
                    pv.X, pv.Y, pv.Width, pv.Height, Color(255, 150, 150, 168),
                    StringAlignmentCenter, StringAlignmentCenter);
        }
    }
    if (o.showText)
        DrawTxt(g, kOvTextPresets[o.textPreset], &F->h2, pv.X, pv.Y, pv.Width, pv.Height,
                Color(a, 255, 255, 255), StringAlignmentCenter, StringAlignmentCenter);
    g->ResetClip();
    Pen pb(Color(255, 60, 60, 82), 1.5f);
    GraphicsPath bp; AddRoundedRect(bp, pv, 10.0f); g->DrawPath(&pb, &bp);

    // ---------- summary (inside the same panel) ----------
    // The divider sits at the same height as the one under OPACITY.
    const int divY = cy + 52 + bgH + 6;
    g->DrawLine(&sep, (REAL)(px + 18), (REAL)divY, (REAL)(px + pw - 18), (REAL)divY);
    int iy = divY + 8;
    const wchar_t* fitName = o.fit == 0 ? L"Fill" : o.fit == 1 ? L"Stretch" : L"Center";
    const wchar_t* bgName = mode == 1 ? (hasImg ? L"Image" : L"No image")
                          : (mode == 2 ? L"Gradient" : L"Solid color");
    wchar_t l1[128], l2[96], l3[96], l4[96];
    if (mode == 1) swprintf_s(l1, L"Background:  %s (%s)", bgName, fitName);
    else           swprintf_s(l1, L"Background:  %s", bgName);
    swprintf_s(l2, L"Color:  #%02X%02X%02X", cs.r, cs.g, cs.b);
    swprintf_s(l3, L"Opacity:  %d %%", o.opacity);
    swprintf_s(l4, L"Text:  %s", o.showText ? kOvTextPresets[o.textPreset] : L"off");
    DrawTxt(g, l1, &F->smallF, (REAL)px + 18, (REAL)iy + 6, (REAL)pw - 36, 18, Color(255, 200, 200, 215));
    DrawTxt(g, l2, &F->smallF, (REAL)px + 18, (REAL)iy + 30, (REAL)pw - 36, 18, Color(255, 200, 200, 215));
    DrawTxt(g, l3, &F->smallF, (REAL)px + 18, (REAL)iy + 54, (REAL)pw - 36, 18, Color(255, 200, 200, 215));
    DrawTxt(g, l4, &F->smallF, (REAL)px + 18, (REAL)iy + 78, (REAL)pw - 36, 18, Color(255, 200, 200, 215),
            StringAlignmentNear, StringAlignmentNear, true);
    DrawTxt(g, L"Changes apply immediately.", &F->tiny,
            (REAL)px + 18, (REAL)iy + 104, (REAL)pw - 36, 18, kSub);
}

// ---------- settings ----------
// Section heading inside one shared panel (no card background of its own).
int DrawSectionHead(Graphics* g, UiFonts* F, int x, int y, int w, const wchar_t* title) {
    DrawTxt(g, title, &F->sec, (REAL)(x + 18), (REAL)(y + 14), (REAL)(w - 36), 16, kSub);
    return y + 40;
}

// Shared diagnostics data (used by the Tools tab and by "Copy diagnostics").
void GetDiagnostics(std::vector<std::pair<std::wstring, std::wstring>>& out) {
    DWORD aff = 0; GetWindowDisplayAffinity(g_hWnd, &aff);
    const wchar_t* affName = L"None (WDA_NONE)";
    if (aff == WDA_EXCLUDEFROMCAPTURE) affName = L"WDA_EXCLUDEFROMCAPTURE";
    else if (aff == WDA_MONITOR)       affName = L"WDA_MONITOR";

    wchar_t errBuf[96];
    if (g_lastAffinityError != 0) swprintf_s(errBuf, L"%lu (0x%08lX)", g_lastAffinityError, g_lastAffinityError);
    else wcscpy_s(errBuf, L"none");

    out.push_back({ L"System", GetWindowsVersion() });
    out.push_back({ L"Window affinity", affName });
    out.push_back({ L"Full-screen overlay", g_overlayWnd ? L"Active" : (g_protected ? L"Armed" : L"Inactive") });
    out.push_back({ L"Mouse cursor", g_cursorHidden ? L"Hidden in capture" : L"Visible" });
    out.push_back({ L"Mode", g_settings.hideOnCapture ? L"Hide in capture" : L"Show in capture" });
    out.push_back({ L"Method", MethodName(g_settings.method) });
    out.push_back({ L"Detection interval", std::to_wstring(g_settings.detectIntervalMs) + L" ms" });
    out.push_back({ L"Hotkey", g_settings.hotkeyEnabled ? L"Ctrl+Shift+S" : L"Disabled" });
    out.push_back({ L"Last API error", errBuf });
}

void DrawSettings(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawHeader(g, F, cx, cy, L"Settings", L"Protection, detection and capture behaviour");
    const int top = cy + 56, gap = 16;
    const int colW = (cw - gap) / 2;
    const int lx = cx, rx = cx + colW + gap;

    const int gh = 40 + 4 * 38 + 12;              // GENERAL
    const int sh = 40 + 32 + 10 + 18 + 12;        // DETECTION SPEED
    const int ph = 40 + 2 * 38 + 12;              // PROTECTION
    const int mh = 40 + 3 * 42;                   // PROTECTION METHOD
    const int panelH = (std::max)(gh + gap + sh, ph + gap + mh) + 12;

    // One shared grey panel holds all four sections; thin dividers separate them.
    FillRound(g, (REAL)cx, (REAL)top, (REAL)cw, (REAL)panelH, 12.0f, kPanel);

    // ---- left column ----
    int y = top;
    {
        int yy = DrawSectionHead(g, F, lx, y, colW, L"GENERAL");
        int ix = lx + 8, iw = colW - 16;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.autoStart, L"Start protection on launch", L"Enable protection when the app starts", H_SET_AUTO); yy += 38;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.hotkeyEnabled, L"Global hotkey (Ctrl+Shift+S)", L"Toggle protection from any app", H_SET_HOTKEY); yy += 38;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.alwaysOnTop, L"Always on top", L"Keep the window above others", H_SET_TOP); yy += 38;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.detectionEnabled, L"Automatic detection", L"Scan for running capture apps", H_SET_DETECT); yy += 38;
        y += gh + gap;
    }
    {
        int yy = DrawSectionHead(g, F, lx, y, colW, L"DETECTION SPEED");
        const wchar_t* labels[3] = { L"Instant", L"Fast", L"Slow" };
        int sel = g_settings.detectIntervalMs <= 200 ? 0 : (g_settings.detectIntervalMs <= 450 ? 1 : 2);
        DrawSegmented(g, F, lx + 16, yy, colW - 32, 32, labels, 3, sel, H_DETSPD0);
        DrawTxt(g, L"Checked every 150 / 300 / 600 ms.", &F->tiny, (REAL)(lx + 18), (REAL)(yy + 40), (REAL)(colW - 36), 18, kSub);
    }

    // ---- right column ----
    y = top;
    {
        int yy = DrawSectionHead(g, F, rx, y, colW, L"PROTECTION");
        int ix = rx + 8, iw = colW - 16;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.hideOnCapture, L"Hide app window in capture", L"Left out of screenshots & recordings", H_SET_HIDEWIN); yy += 38;
        DrawCheckRow(g, F, ix, yy, iw, 38, g_settings.hideCursor, L"Hide mouse cursor in capture", L"Cursor stays out of recordings", H_SET_HIDECUR); yy += 38;
        y += ph + gap;
    }
    {
        int yy = DrawSectionHead(g, F, rx, y, colW, L"PROTECTION METHOD");
        const wchar_t* descs[3] = {
            OsSupportsExcludeFromCapture() ? L"Invisible in capture – recommended"
                                           : L"Not on this build – black box is used",
            L"Black box in capture",
            L"No protection"
        };
        for (int i = 0; i < 3; i++) {
            bool sel = g_settings.method == i, hov = g_hoverId == H_METHOD0 + i;
            int bx = rx + 16, bw = colW - 32;
            FillRound(g, (REAL)bx, (REAL)yy, (REAL)bw, 38.0f, 8.0f,
                      sel ? Color(255, 44, 44, 62) : (hov ? Color(255, 37, 37, 53) : Color(255, 32, 32, 46)));
            if (sel) { SolidBrush acc(kGreen); g->FillRectangle(&acc, (REAL)bx, (REAL)yy + 6.0f, 3.0f, 26.0f); }
            Pen rp(sel ? kGreen : Color(255, 90, 90, 105), 2.0f);
            g->DrawEllipse(&rp, (REAL)bx + 14, (REAL)yy + 11, 16.0f, 16.0f);
            if (sel) { SolidBrush in(kGreen); g->FillEllipse(&in, (REAL)bx + 18, (REAL)yy + 15, 8.0f, 8.0f); }
            DrawTxt(g, MethodName(i), &F->bold, (REAL)bx + 40, (REAL)yy + 2, (REAL)bw - 52, 20, kText);
            DrawTxt(g, descs[i], &F->tiny, (REAL)bx + 40, (REAL)yy + 19, (REAL)bw - 52, 16, kSub);
            AddHit(bx, yy, bx + bw, yy + 38, H_METHOD0 + i);
            yy += 42;
        }
    }

    // ---- dividers inside the shared panel ----
    Pen sep(Color(255, 44, 44, 62), 1.0f);
    int midX = cx + colW + gap / 2;
    g->DrawLine(&sep, (REAL)midX, (REAL)(top + 18), (REAL)midX, (REAL)(top + panelH - 18));
    g->DrawLine(&sep, (REAL)(lx + 18), (REAL)(top + gh + 8), (REAL)(lx + colW - 18), (REAL)(top + gh + 8));
    g->DrawLine(&sep, (REAL)(rx + 18), (REAL)(top + ph + 8), (REAL)(rx + colW - 18), (REAL)(top + ph + 8));

    DrawTxt(g, L"Settings are saved automatically to InfluShield.ini.",
            &F->tiny, (REAL)cx, (REAL)(top + panelH + 14), (REAL)cw, 16, kSub);
}

// ---------- tools ----------
void DrawTools(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawHeader(g, F, cx, cy, L"Tools", L"Preview, maintenance and diagnostics");
    const int top = cy + 56, gap = 16;
    const int colW = (cw - gap) / 2;
    const int lx = cx, rx = cx + colW + gap;

    std::vector<std::pair<std::wstring, std::wstring>> rows;
    GetDiagnostics(rows);
    int n = (int)rows.size();

    // One shared grey panel holds all three sections; thin dividers separate them.
    const int topH = 176;                       // maintenance + overlay preview
    const int diagH = 40 + n * 22 + 12;
    const int diagTop = top + topH;
    const int panelH = topH + diagH;
    FillRound(g, (REAL)cx, (REAL)top, (REAL)cw, (REAL)panelH, 12.0f, kPanel);

    // --- overlay preview (right) ---
    DrawTxt(g, L"OVERLAY PREVIEW", &F->sec, (REAL)(rx + 18), (REAL)(top + 14),
            (REAL)(colW - 36), 16, kSub);
    DrawTxt(g, L"See exactly what appears in a screenshot or recording.", &F->tiny,
            (REAL)(rx + 18), (REAL)(top + 40), (REAL)(colW - 36), 18, kSub);
    DrawButton(g, F, rx + 16, top + 66, 210, 34, L"Show overlay for 5 s", H_TOOL_PREVIEW, true);
    DrawTxt(g, L"It is shown on the monitor too and hides itself automatically.", &F->tiny,
            (REAL)(rx + 18), (REAL)(top + 110), (REAL)(colW - 36), 34, kSub);

    // --- maintenance (left) ---
    DrawTxt(g, L"MAINTENANCE", &F->sec, (REAL)(lx + 18), (REAL)(top + 14),
            (REAL)(colW - 36), 16, kSub);
    int bw = (colW - 32 - 10) / 2;
    DrawButton(g, F, lx + 16, top + 40, bw, 34, L"Reset settings", H_TOOL_RESET, false);
    DrawButton(g, F, lx + 16 + bw + 10, top + 40, bw, 34, L"Open config", H_TOOL_FOLDER, false);
    DrawButton(g, F, lx + 16, top + 84, colW - 32, 34, L"Copy diagnostics", H_TOOL_COPYDIAG, false);
    DrawTxt(g, L"Reset restores defaults. The config folder holds InfluShield.ini.",
            &F->tiny, (REAL)(lx + 18), (REAL)(top + 124), (REAL)(colW - 36), 34, kSub);

    // divider between the two halves of the panel
    Pen sep(Color(255, 44, 44, 62), 1.0f);
    g->DrawLine(&sep, (REAL)(cx + 18), (REAL)(diagTop - 1), (REAL)(cx + cw - 18), (REAL)(diagTop - 1));

    // --- diagnostics (full width, inside the same panel) ---
    DrawTxt(g, L"DIAGNOSTICS", &F->sec, (REAL)(cx + 18), (REAL)(diagTop + 14),
            (REAL)(cw - 36), 16, kSub);
    for (int i = 0; i < n; i++) {
        int ry = diagTop + 40 + i * 22;
        DrawTxt(g, rows[i].first.c_str(), &F->smallF, (REAL)(cx + 20), (REAL)ry, 220, 22, kSub, StringAlignmentNear, StringAlignmentCenter);
        DrawTxt(g, rows[i].second.c_str(), &F->body, (REAL)(cx + 250), (REAL)ry, (REAL)(cw - 270), 22,
                Color(255, 225, 225, 235), StringAlignmentNear, StringAlignmentCenter, true);
    }
}

// ---------- about ----------
void AboutRow(Graphics* g, UiFonts* F, int x, int y, int w,
                     const wchar_t* label, const wchar_t* value) {
    DrawTxt(g, label, &F->smallF, (REAL)x, (REAL)y, 104, 24, kSub,
            StringAlignmentNear, StringAlignmentCenter);
    DrawTxt(g, value, &F->smallF, (REAL)(x + 106), (REAL)y, (REAL)(w - 106), 24,
            Color(255, 220, 220, 230), StringAlignmentNear, StringAlignmentCenter);
}

void DrawAbout(Graphics* g, UiFonts* F, int cx, int cy, int cw) {
    DrawHeader(g, F, cx, cy, L"About", L"Version, privacy and compatibility");

    int y = cy + 54;

    // ---- one dark panel from above the name down to the privacy line ----
    const int padX = 24, padY = 20, gap = 48;
    const int colW = (cw - 2 * padX - gap) / 2;
    const int rx = cx + padX + colW + gap;
    const int py = y - 9;                        // panel starts just above the product name

    const int rowH = 24, rows = 6;
    const int labelY = y + 86;
    const int listTop = labelY + 26;
    const int divY = listTop + rows * rowH + 14;
    const int statY = divY + 22;
    const int subY = statY + 30;
    const int panelH = (subY + 16 + padY) - py;

    FillRound(g, (REAL)cx, (REAL)py, (REAL)cw, (REAL)panelH, 12.0f, kPanel);

    // ---- name, version, one-line description ----
    DrawTxt(g, kAppName, &F->h1, (REAL)(cx + padX), (REAL)y, 400, 42, kText);
    REAL nameW = MeasureTextW(g, kAppName, &F->h1);
    DrawTxt(g, kAppVersion, &F->smallF, (REAL)(cx + padX) + nameW + 12.0f, (REAL)(y + 15), 60, 18, kSub);
    DrawTxt(g, L"Screen capture protection for Windows 10 and Windows 11.",
            &F->smallF, (REAL)(cx + padX), (REAL)(y + 40), (REAL)(cw - 2 * padX - 40), 18, kSub);

    std::wstring sys = GetWindowsVersion();
    DrawTxt(g, sys.c_str(), &F->tiny, (REAL)(cx + cw - padX - 320), (REAL)(y + 10), 320, 16, kSub,
            StringAlignmentFar);

    DrawSection(g, F, cx + padX, labelY, L"DETAILS");
    DrawSection(g, F, rx, labelY, L"HOW IT WORKS");

    int ry = listTop;
    wchar_t di[32];
    swprintf_s(di, L"%d ms", g_settings.detectIntervalMs);
    AboutRow(g, F, cx + padX, ry, colW, L"Version", kAppVersion);                          ry += rowH;
    AboutRow(g, F, cx + padX, ry, colW, L"System", sys.c_str());                          ry += rowH;
    AboutRow(g, F, cx + padX, ry, colW, L"Method", MethodName(g_settings.method));        ry += rowH;
    AboutRow(g, F, cx + padX, ry, colW, L"Affinity", AffinityName(g_lastAppliedAffinity)); ry += rowH;
    AboutRow(g, F, cx + padX, ry, colW, L"Detection", g_settings.detectionEnabled ? di : L"Disabled"); ry += rowH;
    AboutRow(g, F, cx + padX, ry, colW, L"Hotkey", g_settings.hotkeyEnabled ? L"Ctrl+Shift+S" : L"Disabled");

    static const wchar_t* how[5] = {
        L"Window excluded from captures",
        L"Full-screen cover while a capture app runs",
        L"Mouse cursor replaced while protected",
        L"Capture tools checked constantly",
        L"Cover hidden again when the app stops",
    };
    int hy = listTop;
    for (int i = 0; i < 5; i++) {
        DrawTxt(g, how[i], &F->smallF, (REAL)rx, (REAL)hy, (REAL)colW, 24,
                Color(255, 205, 205, 215), StringAlignmentNear, StringAlignmentCenter);
        hy += rowH;
    }

    Pen sep(Color(255, 44, 44, 62), 1.0f);
    g->DrawLine(&sep, (REAL)(cx + padX), (REAL)divY, (REAL)(cx + cw - padX), (REAL)divY);

    DrawTxt(g, L"Everything runs locally - no data leaves your PC.",
            &F->h2, (REAL)(cx + padX), (REAL)statY, (REAL)(cw - 2 * padX), 26, kText);
    DrawTxt(g, L"No telemetry or network requests. Settings stay on this PC; the log file is only written on demand.",
            &F->tiny, (REAL)(cx + padX), (REAL)subY, (REAL)(cw - 2 * padX), 16, kSub);

    // ---- compatibility footnote ----
    if (!OsSupportsExcludeFromCapture())
        DrawTxt(g, L"This Windows build has no WDA_EXCLUDEFROMCAPTURE - the window is covered instead (black box).",
                &F->tiny, (REAL)cx, (REAL)(WIN_H - 92), (REAL)cw, 16, kSub);
    DrawTxt(g, L"Windows 10 2004+ and Windows 11. Capture cards and hardware capture may bypass software protection.",
            &F->tiny, (REAL)cx, (REAL)(WIN_H - 66), (REAL)cw, 16, kSub);
}

