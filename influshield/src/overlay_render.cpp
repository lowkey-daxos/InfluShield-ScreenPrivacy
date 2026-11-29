#include "app.h"

// ---------- real overlay rendering ----------
// Draws the configured overlay (solid color / gradient / image / text) into a
// per-pixel-alpha DIB and applies it to the layered overlay window. The window has
// WDA_NONE affinity, so the overlay is visible both on the monitor and in every
// screenshot / recording / screen share.
void RenderOverlay() {
    if (!g_overlayWnd) return;
    int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (w <= 0 || h <= 0) return;

    HDC screen = GetDC(nullptr);

    BITMAPINFO bi{};
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = -h;              // top-down
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* pb = nullptr;
    HBITMAP hb = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &pb, nullptr, 0);
    if (!hb || !pb) {
        if (hb) DeleteObject(hb);
        ReleaseDC(nullptr, screen);
        return;
    }

    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, hb);

    {
        Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)pb);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.Clear(Color(0, 0, 0, 0));

        const Swatch& s = kSwatches[g_ov.swatch];
        RectF area(0.0f, 0.0f, (REAL)w, (REAL)h);
        const int mode = OvMode();

        if (mode == 0) {
            SolidBrush b(Color(255, s.r, s.g, s.b));
            g.FillRectangle(&b, area);
        } else if (mode == 2) {
            LinearGradientBrush gb(area, Color(255, s.r, s.g, s.b),
                                   Color(255, (BYTE)(s.r / 4), (BYTE)(s.g / 4), (BYTE)(s.b / 4)), 60.0f);
            g.FillRectangle(&gb, area);
        } else {
            SolidBrush base(Color(255, 24, 24, 34));
            g.FillRectangle(&base, area);
            if (g_ovImage && g_ovImage->GetLastStatus() == Ok && g_ovImage->GetWidth() > 0) {
                REAL iw = (REAL)g_ovImage->GetWidth();
                REAL ih = (REAL)g_ovImage->GetHeight();
                RectF dst = area;
                if (g_ov.fit == 0) {                       // fill (cover)
                    REAL sc = (std::max)(area.Width / iw, area.Height / ih);
                    dst = RectF((area.Width - iw * sc) / 2, (area.Height - ih * sc) / 2, iw * sc, ih * sc);
                } else if (g_ov.fit == 2) {                // center (fit)
                    REAL sc = (std::min)(1.0f, (std::min)(area.Width / iw, area.Height / ih));
                    dst = RectF((area.Width - iw * sc) / 2, (area.Height - ih * sc) / 2, iw * sc, ih * sc);
                }
                g.DrawImage(g_ovImage, dst);
            }
        }

        if (g_ov.showText) {
            REAL fs = (std::max)(32.0f, (REAL)h / 12.0f);
            FontFamily ff(L"Segoe UI");
            Font font(&ff, fs, FontStyleBold, UnitPixel);
            StringFormat sf;
            sf.SetAlignment(StringAlignmentCenter);
            sf.SetLineAlignment(StringAlignmentCenter);
            REAL shOff = (std::max)(1.0f, fs / 24.0f);
            SolidBrush shadow(Color(150, 0, 0, 0));
            g.DrawString(kOvTextPresets[g_ov.textPreset], -1, &font,
                         RectF(shOff, shOff, (REAL)w, (REAL)h), &sf, &shadow);
            SolidBrush text(Color(255, 255, 255, 255));
            g.DrawString(kOvTextPresets[g_ov.textPreset], -1, &font, area, &sf, &text);
        }
    }

    POINT dst{ x, y };
    SIZE  sz{ w, h };
    POINT src{ 0, 0 };
    BYTE alpha = (BYTE)(g_ov.opacity * 255 / 100);
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_overlayWnd, screen, &dst, &sz, mem, &src, 0, &bf, ULW_ALPHA);

    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}
