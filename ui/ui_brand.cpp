#include "ui_brand.h"
#include "ui_fonts.h"

namespace octans_ui {

void DrawVoltPerchLogo(ID2D1Factory *factory, ID2D1RenderTarget *rt, float x, float y,
                       float radius, bool dark, bool compact, float progress, float alpha) {
    if (!factory || !rt || radius <= 0) return;
    float scale = radius / 32.f;
    float opacity = alpha * ClampF(progress, 0.f, 1.f);
    auto point = [&](float u, float v) { return MakePt(x + (u-32)*scale, y + (v-32)*scale); };
    auto rect = [&](float l, float t, float r, float b, float round) {
        auto a = point(l,t), z = point(r,b);
        return MakeRoundedRect(MakeRect(a.x,a.y,z.x,z.y), round*scale, round*scale);
    };
    ComPtr<ID2D1SolidColorBrush> brush;
    auto color = compact ? (dark ? 0xf8fafc : 0x0f172a) : (dark ? 0x06b6d4 : 0x2563eb);
    if (FAILED(rt->CreateSolidColorBrush(HexColor(color, opacity), brush.Put()))) return;
    rt->FillRoundedRectangle(rect(23,2,41,11,3), brush.Get());
    rt->FillRoundedRectangle(rect(10,9,54,62,11), brush.Get());

    ComPtr<ID2D1PathGeometry> bolt;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(bolt.Put())) || FAILED(bolt->Open(sink.Put()))) return;
    sink->BeginFigure(point(35,14), D2D1_FIGURE_BEGIN_FILLED);
    D2D1_POINT_2F path[] = {point(18,39), point(30,39), point(26,57), point(47,29), point(34,29), point(40,14)};
    sink->AddLines(path, ARRAYSIZE(path));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) return;
    brush->SetColor(HexColor(dark ? 0x0f172a : 0xf8fafc, opacity));
    rt->FillGeometry(bolt.Get(), brush.Get());
}

void DrawVoltPerchWordmark(ID2D1Factory *factory, ID2D1RenderTarget *rt,
                           const D2D1_RECT_F &box, bool dark, float progress, float alpha) {
    float h = box.bottom - box.top;
    DrawVoltPerchLogo(factory, rt, box.left+h*.4f, box.top+h*.5f, h*.43f, dark, false, progress, alpha);
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteTextFormat> fmt;
    ComPtr<ID2D1SolidColorBrush> brush;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                    reinterpret_cast<IUnknown **>(dw.Put()))) ||
        !CreateOctansTextFormat(dw.Get(), DWRITE_FONT_WEIGHT_BOLD, 12.f, DWRITE_TEXT_ALIGNMENT_LEADING,
                                DWRITE_FONT_STRETCH_NORMAL, false, fmt) ||
        FAILED(rt->CreateSolidColorBrush(HexColor(dark ? 0xf8fafc : 0x0f172a, alpha*progress), brush.Put()))) return;
    auto label = box;
    label.left += h*.8f;
    rt->DrawText(L"VoltPerch", 9, fmt.Get(), label, brush.Get());
}
}
