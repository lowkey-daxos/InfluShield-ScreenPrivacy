#include "app.h"

std::vector<Hit> g_hits;
int  g_hoverId = 0;
RECT g_closeRect{}, g_minRect{};
bool g_hoverClose = false, g_hoverMin = false;
bool g_dragSlider = false;
int  g_sliderX = 0, g_sliderW = 1;
Gdiplus::Image* g_ovImage = nullptr;

const Swatch kSwatches[8] = {
    { L"Black", 0, 0, 0 },          { L"Dark gray", 30, 30, 46 },
    { L"Navy", 13, 27, 62 },  { L"Forest green", 11, 61, 46 },
    { L"Burgundy", 90, 15, 20 },      { L"Purple", 59, 31, 92 },
    { L"Gray", 128, 128, 128 },     { L"White", 255, 255, 255 },
};
const wchar_t* kOvTextPresets[3] = { L"Protected", L"Recording prohibited", L"Private" };

// palette
const Color kText(255, 255, 255, 255);
const Color kSub(255, 140, 140, 155);
const Color kGreen(255, 76, 175, 80);
const Color kRed(255, 229, 57, 53);
const Color kAmber(255, 255, 179, 0);
const Color kPanel(255, 34, 34, 48);
const Color kPanel2(255, 40, 40, 56);

// ---------- drawing helpers ----------
void AddHit(int l, int t, int r, int b, int id) { g_hits.push_back({ { l, t, r, b }, id }); }

// client pixels -> design (logical) coordinates used by all layout / hit-test code
POINT ToLogical(POINT p) {
    RECT cr{};
    if (g_hWnd) GetClientRect(g_hWnd, &cr);
    double sx = cr.right  > 0 ? (double)cr.right  / WIN_W : g_uiScale;   // same maths as DrawUI
    double sy = cr.bottom > 0 ? (double)cr.bottom / WIN_H : g_uiScale;
    if (sx <= 0.0) sx = 1.0;
    if (sy <= 0.0) sy = 1.0;
    return { (LONG)(p.x / sx + 0.5), (LONG)(p.y / sy + 0.5) };
}

int HitTestAt(POINT pt) {
    for (auto it = g_hits.rbegin(); it != g_hits.rend(); ++it)
        if (PtInRect(&it->r, pt)) return it->id;
    return H_NONE;
}

Color Lighten(Color c, int d) {
    return Color(c.GetA(), (BYTE)(std::min)(255, (int)c.GetR() + d),
                           (BYTE)(std::min)(255, (int)c.GetG() + d),
                           (BYTE)(std::min)(255, (int)c.GetB() + d));
}

void FillRound(Graphics* g, REAL x, REAL y, REAL w, REAL h, REAL rad, Color c) {
    GraphicsPath p; AddRoundedRect(p, RectF(x, y, w, h), rad);
    SolidBrush b(c); g->FillPath(&b, &p);
}

void DrawTxt(Graphics* g, const wchar_t* s, const Font* f, REAL x, REAL y, REAL w, REAL h, Color c,
                    StringAlignment ha, StringAlignment va,
                    bool ellipsis) {
    StringFormat sf; sf.SetAlignment(ha); sf.SetLineAlignment(va);
    if (ellipsis) { sf.SetTrimming(StringTrimmingEllipsisCharacter); sf.SetFormatFlags(StringFormatFlagsNoWrap); }
    SolidBrush b(c);
    g->DrawString(s, -1, f, RectF(x, y, w, h), &sf, &b);
}

// Width of a string in design units (the Graphics scale transform is ignored on purpose).
REAL MeasureTextW(Graphics* g, const wchar_t* s, const Font* f) {
    StringFormat mf(StringFormat::GenericTypographic());
    RectF tb;
    GraphicsState st = g->Save();
    g->ResetTransform();
    g->MeasureString(s, -1, f, PointF(0.0f, 0.0f), &mf, &tb);
    g->Restore(st);
    return tb.Width;
}

// Height of a message when GDI+ wraps it into maxW (same format the log uses to draw it).
REAL MeasureWrappedH(Graphics* g, const std::wstring& s, const Font* f, REAL maxW) {
    StringFormat mf;                       // default flags = word wrap, no trimming
    SizeF sz;
    GraphicsState st = g->Save();
    g->ResetTransform();
    g->MeasureString(s.c_str(), -1, f, SizeF(maxW, 100000.0f), &mf, &sz);
    g->Restore(st);
    return sz.Height;
}

void DrawHeader(Graphics* g, UiFonts* F, int cx, int cy, const wchar_t* title, const wchar_t* sub) {
    // Title and subtitle on one line: "Title - subtitle".
    StringFormat mf(StringFormat::GenericTypographic());
    RectF tb;
    {
        // Measure in design units (the Graphics has the UI scale transform applied).
        GraphicsState st = g->Save();
        g->ResetTransform();
        g->MeasureString(title, -1, &F->h1, PointF(0.0f, 0.0f), &mf, &tb);
        g->Restore(st);
    }
    DrawTxt(g, title, &F->h1, (REAL)cx, (REAL)cy, 700, 40, kText);   // 40 = room for descenders (y, g, p)
    if (sub) {
        // Keep the string as "- subtitle" and put the gap before the dash into the offset
        // (GDI+ trims a leading space). This matches the Log tab's "Log - ..." look.
        std::wstring line = std::wstring(L"- ") + sub;
        DrawTxt(g, line.c_str(), &F->smallF, (REAL)cx + tb.Width + 8.0f, (REAL)cy + 13, 640, 18, kSub);
    }
}

void DrawSection(Graphics* g, UiFonts* F, int x, int y, const wchar_t* text) {
    DrawTxt(g, text, &F->sec, (REAL)x, (REAL)y, 500, 16, kSub);
}

void DrawButton(Graphics* g, UiFonts* F, int x, int y, int w, int h,
                       const wchar_t* label, int id, bool primary) {
    bool hov = g_hoverId == id;
    Color c = primary ? (hov ? Lighten(kGreen, 14) : kGreen)
                      : (hov ? Color(255, 56, 56, 78) : Color(255, 42, 42, 60));
    FillRound(g, (REAL)x, (REAL)y, (REAL)w, (REAL)h, 8.0f, c);
    DrawTxt(g, label, &F->bold, (REAL)x, (REAL)y, (REAL)w, (REAL)h,
            primary ? kText : Color(255, 205, 205, 215), StringAlignmentCenter, StringAlignmentCenter);
    AddHit(x, y, x + w, y + h, id);
}

void DrawSwitch(Graphics* g, int x, int y, int w, int h, bool on, bool hover) {
    Color c = on ? kGreen : Color(255, 70, 70, 88);
    if (hover) c = Lighten(c, 15);
    FillRound(g, (REAL)x, (REAL)y, (REAL)w, (REAL)h, h / 2.0f, c);
    REAL k = (REAL)h - 8.0f;
    REAL kx = on ? (REAL)(x + w) - k - 4.0f : (REAL)x + 4.0f;
    SolidBrush kb(Color(255, 255, 255, 255));
    g->FillEllipse(&kb, kx, (REAL)y + 4.0f, k, k);
}

void DrawCheckRow(Graphics* g, UiFonts* F, int x, int y, int w, int h, bool checked,
                         const wchar_t* title, const wchar_t* desc, int id, bool enabled) {
    bool hov = enabled && g_hoverId == id;
    if (hov) FillRound(g, (REAL)x, (REAL)y, (REAL)w, (REAL)h, 8.0f, Color(255, 37, 37, 53));

    int sz = 20, bx = x + 12, by = y + (h - sz) / 2;
    GraphicsPath cb; AddRoundedRect(cb, RectF((REAL)bx, (REAL)by, (REAL)sz, (REAL)sz), 5.0f);
    if (checked) {
        SolidBrush f(kGreen); g->FillPath(&f, &cb);
        Pen chk(Color(255, 255, 255, 255), 2.0f);
        g->DrawLine(&chk, (REAL)(bx + 5), (REAL)(by + 10), (REAL)(bx + 8), (REAL)(by + 14));
        g->DrawLine(&chk, (REAL)(bx + 8), (REAL)(by + 14), (REAL)(bx + 15), (REAL)(by + 5));
    } else {
        Pen b(Color(255, 90, 90, 105), 1.5f); g->DrawPath(&b, &cb);
    }
    BYTE a = enabled ? 255 : 110;
    DrawTxt(g, title, &F->bold, (REAL)x + 46, (REAL)(y + (h - 36) / 2), (REAL)w - 56, 20, Color(a, 230, 230, 235));
    DrawTxt(g, desc, &F->tiny, (REAL)x + 46, (REAL)(y + (h - 36) / 2 + 19), (REAL)w - 56, 18, Color(a, 140, 140, 155));
    if (enabled) AddHit(x, y, x + w, y + h, id);
}

void DrawSegmented(Graphics* g, UiFonts* F, int x, int y, int w, int h,
                          const wchar_t* const* labels, int n, int sel, int idBase, bool enabled) {
    FillRound(g, (REAL)x, (REAL)y, (REAL)w, (REAL)h, 8.0f,
              enabled ? Color(255, 28, 28, 42) : Color(255, 24, 24, 34));
    int sw = w / n;
    for (int i = 0; i < n; i++) {
        int sx = x + i * sw;
        bool hov = enabled && g_hoverId == idBase + i;
        if (i == sel) FillRound(g, (REAL)sx + 3, (REAL)y + 3, (REAL)sw - 6, (REAL)h - 6, 6.0f,
                                enabled ? Color(255, 62, 62, 86) : Color(255, 38, 38, 52));
        else if (hov) FillRound(g, (REAL)sx + 3, (REAL)y + 3, (REAL)sw - 6, (REAL)h - 6, 6.0f, Color(255, 40, 40, 58));
        DrawTxt(g, labels[i], &F->bold, (REAL)sx, (REAL)y, (REAL)sw, (REAL)h,
                !enabled ? Color(255, 110, 110, 128) : (i == sel ? kText : Color(255, 170, 170, 185)),
                StringAlignmentCenter, StringAlignmentCenter);
        if (enabled) AddHit(sx, y, sx + sw, y + h, idBase + i);
    }
}

const wchar_t* MethodName(int m) {
    return m == 0 ? L"WDA_EXCLUDEFROMCAPTURE" : m == 1 ? L"WDA_MONITOR" : L"Disabled";
}

Color LogMsgColor(const LogEntry& e) {
    if (e.lv == LogLevel::Warn)         return kAmber;            // only warnings / errors are tinted
    if (e.lv == LogLevel::Error)        return kRed;
    if (e.lv == LogLevel::Capture)      return kGreen;            // capture covered by the overlay
    return Color(255, 215, 215, 228);                             // normal message color
}

void FormatLogTime(const LogEntry& e, wchar_t t[16]) {
    swprintf_s(t, 16, L"%02d:%02d:%02d", e.t.wHour, e.t.wMinute, e.t.wSecond);
}

// Wrapped height of a log entry's message, cached on the entry.
REAL WrappedLogH(Graphics* g, UiFonts* F, const LogEntry& e, REAL maxW) {
    if (e.wrappedW != maxW || e.wrappedH <= 0) {
        e.wrappedH = (std::max)(MeasureWrappedH(g, e.msg, &F->smallF, maxW), 18.0f);
        e.wrappedW = maxW;
    }
    return e.wrappedH;
}

// Draws one log entry as a block that may span several lines (Log tab).
// The time stamp stays on the first line, the message continues below it.
void DrawLogBlock(Graphics* g, UiFonts* F, const LogEntry& e, REAL x, REAL yTop, REAL w) {
    wchar_t t[16];
    FormatLogTime(e, t);
    DrawTxt(g, t, &F->smallF, x, yTop, 60, 18, kSub);

    const REAL tw = w - 64;
    const REAL h = WrappedLogH(g, F, e, tw);
    StringFormat sf; sf.SetAlignment(StringAlignmentNear); sf.SetLineAlignment(StringAlignmentNear);
    SolidBrush b(LogMsgColor(e));
    g->DrawString(e.msg.c_str(), -1, &F->smallF, RectF(x + 64, yTop, tw, h), &sf, &b);
}

// ---------- sidebar ----------
void DrawSidebarIcon(Graphics* g, int idx, RectF r, Color c) {
    Pen pen(c, 1.8f);
    SolidBrush br(c);
    REAL cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;

    if (idx == 0) {                         // dashboard – grid
        REAL s = r.Width * 0.32f, gap = r.Width * 0.12f;
        REAL x = cx - s - gap / 2, y = cy - s - gap / 2;
        GraphicsPath p;
        AddRoundedRect(p, RectF(x, y, s, s), 2.0f);
        AddRoundedRect(p, RectF(x + s + gap, y, s, s), 2.0f);
        AddRoundedRect(p, RectF(x, y + s + gap, s, s), 2.0f);
        AddRoundedRect(p, RectF(x + s + gap, y + s + gap, s, s), 2.0f);
        g->FillPath(&br, &p);
    } else if (idx == 1) {                  // detection – magnifier
        REAL rad = r.Width * 0.30f;
        REAL ox = cx - 2, oy = cy - 2;
        g->DrawEllipse(&pen, ox - rad, oy - rad, rad * 2, rad * 2);
        g->DrawLine(&pen, ox + rad - 1.0f, oy + rad - 1.0f, ox + rad + 5.0f, oy + rad + 5.0f);
    } else if (idx == 2) {                  // log – lines
        REAL x0 = cx - 8, w = 16;
        g->DrawLine(&pen, x0, cy - 6, x0 + w, cy - 6);
        g->DrawLine(&pen, x0, cy,     x0 + w * 0.7f, cy);
        g->DrawLine(&pen, x0, cy + 6, x0 + w * 0.85f, cy + 6);
    } else if (idx == 3) {                  // overlay – layers
        GraphicsPath p1, p2;
        AddRoundedRect(p1, RectF(cx - 9, cy - 9, 12, 12), 2.0f);
        AddRoundedRect(p2, RectF(cx - 3, cy - 3, 12, 12), 2.0f);
        g->DrawPath(&pen, &p1);
        g->FillPath(&br, &p2);
    } else if (idx == 4) {                  // settings – gear
        REAL out = r.Width * 0.40f;
        g->DrawEllipse(&pen, cx - out, cy - out, out * 2, out * 2);
        g->FillEllipse(&br, cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
        for (int i = 0; i < 6; i++) {
            float a = (float)i * 3.14159f / 3.0f;
            g->DrawLine(&pen, cx + cosf(a) * out, cy + sinf(a) * out,
                             cx + cosf(a) * (out + 2.5f), cy + sinf(a) * (out + 2.5f));
        }
    } else if (idx == 5) {                  // tools – wrench
        g->DrawEllipse(&pen, cx + 1, cy - 9, 8.0f, 8.0f);
        g->DrawLine(&pen, cx + 2, cy - 2, cx - 8, cy + 8);
    } else {                                // about
        REAL rad = r.Width * 0.40f;
        g->DrawEllipse(&pen, cx - rad, cy - rad, rad * 2, rad * 2);
        FontFamily ff(L"Segoe UI");
        Font f(&ff, 14, FontStyleBold, UnitPixel);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        g->DrawString(L"i", -1, &f, RectF(cx - rad, cy - rad, rad * 2, rad * 2), &sf, &br);
    }
}

void DrawSidebar(Graphics* g, UiFonts* F) {
    SolidBrush sbg(Color(255, 24, 24, 36));       // NOTE: the protection test samples this color
    g->FillRectangle(&sbg, 0.0f, (REAL)TITLEBAR_H, (REAL)SIDEBAR_W, (REAL)(WIN_H - TITLEBAR_H));

    const wchar_t* labels[TAB_COUNT] = { L"Dashboard", L"Detection", L"Log", L"Overlay",
                                         L"Settings", L"Tools", L"About" };
    SolidBrush tN(Color(255, 180, 180, 195)), tA(Color(255, 255, 255, 255));
    SolidBrush selB(Color(255, 40, 40, 56)), hovB(Color(255, 32, 32, 48));
    SolidBrush acc(kGreen);

    int y = TITLEBAR_H + 20;
    for (int i = 0; i < TAB_COUNT; i++) {
        RECT r{ 12, y, SIDEBAR_W - 12, y + 42 };
        AddHit(r.left, r.top, r.right, r.bottom, H_TAB0 + i);
        bool act = (int)g_tab == i, hov = g_hoverId == H_TAB0 + i;
        GraphicsPath p;
        AddRoundedRect(p, RectF((REAL)r.left, (REAL)r.top, (REAL)(r.right - r.left), 42.0f), 8.0f);
        if (act) g->FillPath(&selB, &p); else if (hov) g->FillPath(&hovB, &p);
        if (act) g->FillRectangle(&acc, (REAL)r.left, (REAL)r.top + 10.0f, 3.0f, 22.0f);

        DrawSidebarIcon(g, i, RectF((REAL)(r.left + 16), (REAL)(r.top + 11), 20.0f, 20.0f),
                        act ? Color(255, 255, 255, 255) : Color(255, 180, 180, 195));

        StringFormat sf; sf.SetLineAlignment(StringAlignmentCenter);
        g->DrawString(labels[i], -1, act ? &F->bold : &F->body,
                      RectF((REAL)(r.left + 52), (REAL)r.top, (REAL)(r.right - r.left - 52), 42.0f),
                      &sf, act ? (Brush*)&tA : (Brush*)&tN);

        if (i == (int)Tab::Detection && g_captureActive) {        // red dot on detection
            SolidBrush rd(kRed);
            g->FillEllipse(&rd, (REAL)r.right - 22.0f, (REAL)r.top + 17.0f, 8.0f, 8.0f);
        }
        y += 46;
    }
}


// ---------- chrome ----------
void DrawWindowChrome(Graphics* g, UiFonts* F) {
    SolidBrush tbBg(Color(255, 26, 26, 40));
    g->FillRectangle(&tbBg, 0.0f, 0.0f, (REAL)WIN_W, (REAL)TITLEBAR_H);
    SolidBrush border(Color(255, 42, 42, 58));
    g->FillRectangle(&border, 0.0f, (REAL)(TITLEBAR_H - 1), (REAL)WIN_W, 1.0f);

    DrawTxt(g, kAppName, &F->sec, 16.0f, 0.0f, 200.0f, (REAL)TITLEBAR_H, Color(255, 230, 230, 235),
            StringAlignmentNear, StringAlignmentCenter);
    REAL brandW = MeasureTextW(g, kAppName, &F->sec);
    DrawTxt(g, L"- screen privacy", &F->smallF, 16.0f + brandW + 8.0f, 0.0f, 160.0f, (REAL)TITLEBAR_H, kSub,
            StringAlignmentNear, StringAlignmentCenter);
    REAL titleW = brandW + 8.0f + MeasureTextW(g, L"- screen privacy", &F->smallF);

    // status word right after the name: green / amber / red, in a rounded pill
    const wchar_t* state = L"not recording";
    Color stateCol = kGreen;
    if (g_captureActive) {
        state = L"recording"; stateCol = kRed;
    } else if (!g_protected || !g_settings.detectionEnabled) {
        state = L"unprotected"; stateCol = kAmber;
    }
    const int pillH = 22;
    const int pillX = (int)(16.0f + titleW + 12.0f + 0.5f);
    const int pillY = (TITLEBAR_H - pillH) / 2;
    const int pillW = (int)(MeasureTextW(g, state, &F->pill) + 24 + 0.5f);
    FillRound(g, (REAL)pillX, (REAL)pillY, (REAL)pillW, (REAL)pillH, (REAL)(pillH / 2),
              Color(40, stateCol.GetR(), stateCol.GetG(), stateCol.GetB()));
    DrawTxt(g, state, &F->pill, (REAL)pillX, (REAL)pillY, (REAL)pillW, (REAL)pillH, stateCol,
            StringAlignmentCenter, StringAlignmentCenter);

    if (g_hoverMin) {
        GraphicsPath p;
        AddRoundedRect(p, RectF((REAL)g_minRect.left, (REAL)g_minRect.top, 32.0f, 32.0f), 6.0f);
        SolidBrush h(Color(255, 60, 60, 80)); g->FillPath(&h, &p);
    }
    Pen mp(Color(255, 200, 200, 210), 1.5f);
    g->DrawLine(&mp, (REAL)(g_minRect.left + 10), (REAL)TITLEBAR_H / 2.0f,
                     (REAL)(g_minRect.right - 10), (REAL)TITLEBAR_H / 2.0f);

    if (g_hoverClose) {
        GraphicsPath p;
        AddRoundedRect(p, RectF((REAL)g_closeRect.left, (REAL)g_closeRect.top, 32.0f, 32.0f), 6.0f);
        SolidBrush h(kRed); g->FillPath(&h, &p);
    }
    Pen cp(g_hoverClose ? Color(255, 255, 255, 255) : Color(255, 200, 200, 210), 1.5f);
    int off = 10;
    g->DrawLine(&cp, (REAL)(g_closeRect.left + off), (REAL)(g_closeRect.top + off),
                     (REAL)(g_closeRect.right - off), (REAL)(g_closeRect.bottom - off));
    g->DrawLine(&cp, (REAL)(g_closeRect.right - off), (REAL)(g_closeRect.top + off),
                     (REAL)(g_closeRect.left + off), (REAL)(g_closeRect.bottom - off));
}

// ---------- DrawUI ----------
void DrawUI(HDC hdc, HWND hWnd) {
    RECT cr; GetClientRect(hWnd, &cr);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, cr.right, cr.bottom);
    HBITMAP old = (HBITMAP)SelectObject(mem, bmp);
    g_hits.clear();
    {
        Graphics g(mem);
        g.ScaleTransform((REAL)cr.right / (REAL)WIN_W, (REAL)cr.bottom / (REAL)WIN_H);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        UiFonts F;

        SolidBrush bg(Color(255, 30, 30, 46));
        g.FillRectangle(&bg, 0.0f, 0.0f, (REAL)WIN_W + 2.0f, (REAL)WIN_H + 2.0f);

        DrawWindowChrome(&g, &F);
        DrawSidebar(&g, &F);

        int cx = SIDEBAR_W + PAD;
        int cy = TITLEBAR_H + 24;
        int cw = WIN_W - SIDEBAR_W - 2 * PAD;
        switch (g_tab) {
        case Tab::Dashboard: DrawDashboard(&g, &F, cx, cy, cw); break;
        case Tab::Detection: DrawDetection(&g, &F, cx, cy, cw); break;
        case Tab::Log:       DrawLogTab(&g, &F, cx, cy, cw);    break;
        case Tab::Overlay:   DrawOverlayTab(&g, &F, cx, cy, cw); break;
        case Tab::Settings:  DrawSettings(&g, &F, cx, cy, cw);  break;
        case Tab::Tools:     DrawTools(&g, &F, cx, cy, cw);     break;
        case Tab::About:     DrawAbout(&g, &F, cx, cy, cw);     break;
        }
    }
    BitBlt(hdc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

// ======================================================================
//                         actions / controls
// ======================================================================
