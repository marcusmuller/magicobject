#pragma once

#include <windows.h>
#include <cstdint>
#include <vector>

namespace desktop {
enum class Icon {
    None,
#define ICON(name, color, path) name,
#include "Icons.inc"
#undef ICON
};

void DrawIcon(HDC dc, Icon icon, int x, int y, int size, bool inverse = false);
void DrawMark(HDC dc, int x, int y, int size);
std::vector<std::uint32_t> MarkPixels(int size);
inline constexpr int DonateWidth=102, DonateHeight=24;
std::vector<std::uint32_t> DonatePixels(const wchar_t* text);
void DrawHero(HDC dc, RECT area, bool dark);
void SetDialogTheme(HWND dialog, bool dark);
bool DialogDark(HWND dialog);
bool OwnerDark(HWND owner);
INT_PTR DialogPalette(HWND dialog,UINT message,WPARAM w,LPARAM l);
void DialogButton(const DRAWITEMSTRUCT& item,bool dark,Icon icon=Icon::None,bool active=false,COLORREF background=CLR_INVALID);
void Glass(HDC dc, RECT area, COLORREF base, COLORREF edge, float radius, bool lifted = false, bool focused = false);
}
