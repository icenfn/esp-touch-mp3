#pragma once
#include "lvgl.h"
namespace mp3 {
inline const lv_font_t *ui_font(int size = 16) {
    // Keep the upstream const fonts intact. The CJK fonts do not necessarily
    // contain LVGL's private-use icon glyphs; use Montserrat as fallback.
    static lv_font_t small = [] { auto f = lv_font_source_han_sans_sc_14_cjk; f.fallback = &lv_font_montserrat_14; return f; }();
    static lv_font_t normal = [] { auto f = lv_font_source_han_sans_sc_16_cjk; f.fallback = &lv_font_montserrat_16; return f; }();
    return size == 14 ? &small : &normal;
}
}
