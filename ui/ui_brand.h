#ifndef OCTANS_UI_BRAND_H
#define OCTANS_UI_BRAND_H

#include "ui_internal.h"

namespace octans_ui {

void DrawVoltPerchWordmark(
    ID2D1Factory *factory,
    ID2D1RenderTarget *rt,
    const D2D1_RECT_F &bounds,
    bool is_dark,
    float progress,
    float alpha
);

void DrawVoltPerchLogo(
    ID2D1Factory *factory,
    ID2D1RenderTarget *rt,
    float cx,
    float cy,
    float radius,
    bool is_dark,
    bool compact_tray,
    float progress,
    float alpha
);

} /* namespace octans_ui */

#endif /* OCTANS_UI_BRAND_H */
