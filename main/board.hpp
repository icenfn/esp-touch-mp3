#pragma once
#include <cstdint>
#include <string>
namespace mp3 {
void board_init();
int battery_percent();
bool battery_charging();
bool clock_valid();
bool set_datetime(const std::string &value);
bool board_shutdown();
}
