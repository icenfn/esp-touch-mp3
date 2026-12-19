#include "board.hpp"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <sys/time.h>

namespace mp3 {
static i2c_master_dev_handle_t pmu = nullptr;
static i2c_master_dev_handle_t rtc = nullptr;
static bool valid_clock = false;
static bool read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *out, size_t n) {
    return dev && i2c_master_transmit_receive(dev, &reg, 1, out, n, 40) == ESP_OK;
}
static int bcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static uint8_t to_bcd(int v) { return (v / 10) * 16 + v % 10; }
void board_init() {
    if (bsp_i2c_init() != ESP_OK) return;
    i2c_device_config_t cfg{};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7; cfg.device_address = 0x34; cfg.scl_speed_hz = 400000;
    (void)i2c_master_bus_add_device(bsp_i2c_get_handle(), &cfg, &pmu);
    cfg.device_address = 0x51;
    (void)i2c_master_bus_add_device(bsp_i2c_get_handle(), &cfg, &rtc);
    setenv("TZ", "CST-8", 1); tzset();
    uint8_t data[7]{};
    if (read(rtc, 0x04, data, sizeof(data)) && !(data[0] & 0x80)) {
        tm t{};
        t.tm_sec = bcd(data[0] & 0x7f); t.tm_min = bcd(data[1] & 0x7f); t.tm_hour = bcd(data[2] & 0x3f);
        t.tm_mday = bcd(data[3] & 0x3f); t.tm_mon = bcd(data[5] & 0x1f) - 1; t.tm_year = bcd(data[6]) + 100;
        if (t.tm_year >= 124 && t.tm_mon >= 0 && t.tm_mon < 12 && t.tm_mday >= 1 && t.tm_mday <= 31 && t.tm_hour < 24 && t.tm_min < 60 && t.tm_sec < 60) {
            timeval tv{mktime(&t), 0}; settimeofday(&tv, nullptr); valid_clock = true;
        }
    }
}
int battery_percent() {
    if (!pmu) return -1;
    uint8_t present = 0, value = 0;
    if (!read(pmu, 0x00, &present, 1) || !(present & 8) || !read(pmu, 0xA4, &value, 1)) return -1;
    return value > 100 ? -1 : value;
}
bool battery_charging() {
    if (!pmu) return false;
    uint8_t value = 0;
    return read(pmu, 0x01, &value, 1) && (value >> 5) == 1;
}
bool clock_valid() { return valid_clock; }
bool set_datetime(const std::string &value) {
    int y, mon, d, h, min, s = 0, end = 0;
    if (sscanf(value.c_str(), "%d-%d-%d %d:%d:%d%n", &y, &mon, &d, &h, &min, &s, &end) != 6 || static_cast<size_t>(end) != value.size()) return false;
    if (y < 2024 || y > 2099 || mon < 1 || mon > 12 || d < 1 || d > 31 || h < 0 || h > 23 || min < 0 || min > 59 || s < 0 || s > 59) return false;
    tm t{}; t.tm_year = y-1900; t.tm_mon = mon-1; t.tm_mday = d; t.tm_hour = h; t.tm_min = min; t.tm_sec = s;
    auto stamp = mktime(&t);
    if (t.tm_mon != mon-1 || t.tm_mday != d) return false;
    // PCF85063: stop the oscillator while updating all calendar registers.
    uint8_t ctrl = 0;
    if (!read(rtc, 0x00, &ctrl, 1)) return false;
    uint8_t stop[] = {0x00, static_cast<uint8_t>(ctrl | 0x20)};
    uint8_t start[] = {0x00, static_cast<uint8_t>(ctrl & ~0x20)};
    uint8_t data[] = {0x04, to_bcd(s), to_bcd(min), to_bcd(h), to_bcd(d), to_bcd(t.tm_wday), to_bcd(mon), to_bcd(y-2000)};
    if (i2c_master_transmit(rtc, stop, sizeof(stop), 50) != ESP_OK) return false;
    auto result = i2c_master_transmit(rtc, data, sizeof(data), 50);
    auto resumed = i2c_master_transmit(rtc, start, sizeof(start), 50);
    if (result != ESP_OK || resumed != ESP_OK) return false;
    timeval tv{stamp, 0}; settimeofday(&tv, nullptr); valid_clock = true; return true;
}
bool board_shutdown() {
    uint8_t ctrl = 0;
    if (!read(pmu, 0x10, &ctrl, 1)) return false;
    uint8_t data[] = {0x10, static_cast<uint8_t>(ctrl | 1)};
    return i2c_master_transmit(pmu, data, sizeof(data), 50) == ESP_OK;
}
}
