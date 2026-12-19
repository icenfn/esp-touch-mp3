#include "audio.hpp"
#include "board.hpp"
#include "storage.hpp"
#include "ui.hpp"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "esp_log.h"
#include "bootloader_random.h"

extern "C" void app_main() {
    mp3::storage.init();
    // S3 SAR entropy source; this application does not enable RF or use ADC.
    // Disable this before adding Wi-Fi/BLE/ADC features in future revisions.
    bootloader_random_enable();
    mp3::board_init();
    if (!bsp_display_start()) { ESP_LOGE("app", "Display initialization failed"); return; }
    // Missing SD/audio must not prevent access to the settings and recovery UI.
    mp3::storage.mount();
    mp3::audio.init(mp3::storage.settings.volume);
    bsp_display_lock(0);
    mp3::ui_start();
    bsp_display_unlock();
    (void)bsp_display_brightness_set(mp3::storage.settings.brightness);
    mp3::storage.scan();
}
