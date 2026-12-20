#pragma once
#include "lvgl.h"
extern "C" {
extern const lv_font_t mp3_font_noto_sc_14;
extern const lv_font_t mp3_font_noto_sc_16;
extern const lv_font_t lv_font_source_han_sans_sc_14_cjk;
extern const lv_font_t lv_font_source_han_sans_sc_16_cjk;
}
namespace mp3 {
inline const lv_font_t *ui_font(int size = 16) {
    // Covers GB2312 level-1 plus every built-in screen and keyboard string.
    // Keep the upstream CJK font and Montserrat in the fallback chain for
    // user media titles and LVGL's private-use icon glyphs.
    static lv_font_t small_fallback = [] {
        auto f = lv_font_source_han_sans_sc_14_cjk;
        f.fallback = &lv_font_montserrat_14;
        return f;
    }();
    static lv_font_t normal_fallback = [] {
        auto f = lv_font_source_han_sans_sc_16_cjk;
        f.fallback = &lv_font_montserrat_16;
        return f;
    }();
    static lv_font_t small = [] {
        auto f = mp3_font_noto_sc_14;
        return f;
    }();
    static lv_font_t normal = [] {
        auto f = mp3_font_noto_sc_16;
        return f;
    }();
    small.fallback = &small_fallback;
    normal.fallback = &normal_fallback;
    return size == 14 ? &small : &normal;
}
}
