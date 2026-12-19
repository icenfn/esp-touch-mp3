#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mp3 {
constexpr const char *VERSION = "0.1.0";
constexpr const char *SD_ROOT = "/sdcard";
constexpr const char *MUSIC_ROOT = "/sdcard/Music";
constexpr size_t MAX_TRACKS = 1500;
constexpr size_t MAX_PATH_BYTES = 512;
enum class PlayMode { Sequential, RepeatOne, Random };
struct Track { std::string path; std::string title; };
struct Lyric { uint32_t ms; std::string text; };
bool safe_path(const std::string &path);
bool valid_name(const std::string &name);
bool music_file(const std::string &path);
std::string filename(const std::string &path);
std::string parent_path(const std::string &path);
std::string without_extension(const std::string &path);
std::string ascii_lower(std::string s);
std::string t9(const std::string &letters);
std::vector<Lyric> parse_lrc(const std::string &text);
std::string lyric_at(const std::vector<Lyric> &lyrics, uint32_t ms);
// Rejection sampling: no modulo bias. RNG is supplied by the caller.
uint32_t uniform_index(uint32_t count, uint32_t (*rng)());
std::vector<uint8_t> wav_header(uint32_t bytes, uint32_t sample_rate = 24000);
// Validate dimensions before passing an external image to LVGL (bounded RAM).
bool supported_cover_header(const std::vector<uint8_t> &bytes);
}
