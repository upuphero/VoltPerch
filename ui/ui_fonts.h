#ifndef OCTANS_UI_FONTS_H
#define OCTANS_UI_FONTS_H

#include "ui_internal.h"

namespace octans_ui {

bool FontsInit();
void FontsShutdown();

bool CreateOctansTextFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    DWRITE_TEXT_ALIGNMENT text_align,
    DWRITE_FONT_STRETCH stretch,
    bool add_ellipsis,
    ComPtr<IDWriteTextFormat> &out
);

bool CreateOctansDigitFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    ComPtr<IDWriteTextFormat> &out
);

bool CreatePulsarDigitFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    ComPtr<IDWriteTextFormat> &out
);

void ApplyCrispTextRenderingParams(IDWriteFactory *dwrite, ID2D1RenderTarget *rt);

const wchar_t *GetEditControlFontFamily();
const wchar_t *GetEditControlFontFamilyForText(const wchar_t *text);

}
#endif
