#include "ui_fonts.h"

namespace octans_ui {
static ComPtr<IDWriteRenderingParams> crisp;

bool FontsInit() { return true; }
void FontsShutdown() { crisp.Reset(); }
const wchar_t *GetEditControlFontFamily() { return L"Segoe UI"; }
const wchar_t *GetEditControlFontFamilyForText(const wchar_t *) { return L"Segoe UI"; }

bool CreateOctansTextFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    DWRITE_TEXT_ALIGNMENT text_align,
    DWRITE_FONT_STRETCH stretch,
    bool add_ellipsis,
    ComPtr<IDWriteTextFormat> &out
) {
    if (!dwrite) return false;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                        stretch, font_size, L"en-US", out.Put()))) return false;
    out->SetTextAlignment(text_align);
    out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (add_ellipsis) {
        ComPtr<IDWriteInlineObject> mark;
        DWRITE_TRIMMING trim = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(out.Get(), mark.Put())))
            out->SetTrimming(&trim, mark.Get());
    }
    return true;
}

bool CreateOctansDigitFormat(IDWriteFactory *d, DWRITE_FONT_WEIGHT w, float px,
                             ComPtr<IDWriteTextFormat> &out) {
    return CreateOctansTextFormat(d, w, px, DWRITE_TEXT_ALIGNMENT_CENTER,
                                  DWRITE_FONT_STRETCH_NORMAL, false, out);
}

bool CreatePulsarDigitFormat(IDWriteFactory *d, DWRITE_FONT_WEIGHT w, float px,
                             ComPtr<IDWriteTextFormat> &out) {
    if (!CreateOctansDigitFormat(d, w, px, out)) return false;
    out->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    return true;
}

void ApplyCrispTextRenderingParams(IDWriteFactory *dwrite, ID2D1RenderTarget *rt) {
    if (!rt) return;
    if (!crisp) {
        IDWriteFactory *f = dwrite;
        if (f) {
            f->CreateCustomRenderingParams(
                1.50f,
                1.0f,
                0.0f,
                DWRITE_PIXEL_GEOMETRY_FLAT,
                DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                crisp.Put()
            );
        }
    }
    if (crisp) {
        rt->SetTextRenderingParams(crisp.Get());
    }
}

}
