#include "core.h"

// Overlay palette and the loaded image. The GUI uses them for the Overlay tab
// preview; the real capture cover is always black. The no-GUI build links this
// file only because LoadOverlayImage still reads the shared setting.

Gdiplus::Image* g_ovImage = nullptr;

const Swatch kSwatches[8] = {
    { L"Black", 0, 0, 0 },          { L"Dark gray", 30, 30, 46 },
    { L"Navy", 13, 27, 62 },  { L"Forest green", 11, 61, 46 },
    { L"Burgundy", 90, 15, 20 },      { L"Purple", 59, 31, 92 },
    { L"Gray", 128, 128, 128 },     { L"White", 255, 255, 255 },
};
const wchar_t* kOvTextPresets[3] = { L"Protected", L"Recording prohibited", L"Private" };
