#pragma once
#include "lvgl.h"
namespace mp3 {
// Reusable input service. Attach to any textarea; focus/click opens the IME.
void ime_init();
void ime_load_dictionary();
void ime_attach(lv_obj_t *textarea);
void ime_show(lv_obj_t *textarea);
void ime_hide();
}
