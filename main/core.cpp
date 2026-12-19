#include "core.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <sstream>

namespace mp3 {
std::string ascii_lower(std::string s) {
    for (char &c : s) if (static_cast<unsigned char>(c) < 128) c = std::tolower(c);
    return s;
}
bool valid_name(const std::string &s) {
    if (s.empty() || s == "." || s == ".." || s.size() > 255 || s.back() == '.' || s.back() == ' ') return false;
    for (unsigned char c : s) if (c < 32 || std::string("/\\:*?\"<>|").find(c) != std::string::npos) return false;
    return true;
}
bool safe_path(const std::string &s) {
    if (s.size() >= MAX_PATH_BYTES || (s != SD_ROOT && s.rfind("/sdcard/", 0) != 0)) return false;
    if (s == SD_ROOT) return true;
    std::istringstream in(s.substr(8));
    std::string part;
    while (std::getline(in, part, '/')) if (!valid_name(part)) return false;
    return s.back() != '/';
}
std::string filename(const std::string &s) { return s.substr(s.find_last_of('/') + 1); }
std::string parent_path(const std::string &s) {
    if (s == SD_ROOT || !safe_path(s)) return SD_ROOT;
    return s.substr(0, s.find_last_of('/'));
}
std::string without_extension(const std::string &s) {
    auto n = s.find_last_of('.');
    auto slash = s.find_last_of('/');
    return n != std::string::npos && (slash == std::string::npos || n > slash) ? s.substr(0, n) : s;
}
bool music_file(const std::string &s) {
    auto n = s.find_last_of('.');
    auto e = n == std::string::npos ? "" : ascii_lower(s.substr(n));
    return e == ".mp3" || e == ".m4a" || e == ".wav";
}
std::string t9(const std::string &s) {
    std::string out;
    const char *map = "22233344455566677778889999";
    for (char c : ascii_lower(s)) if (c >= 'a' && c <= 'z') out += map[c - 'a'];
    return out;
}
std::vector<Lyric> parse_lrc(const std::string &text) {
    std::vector<Lyric> out;
    std::istringstream in(text);
    std::string line;
    int64_t offset = 0;
    while (std::getline(in, line)) {
        if (line.rfind("[offset:", 0) == 0) {
            char *end = nullptr; errno = 0;
            auto parsed = std::strtoll(line.c_str() + 8, &end, 10);
            if (!errno && end != line.c_str() + 8 && *end == ']' && parsed >= -86400000 && parsed <= 86400000) offset = parsed;
            continue;
        }
        size_t p = 0;
        std::vector<uint32_t> stamps;
        while (p < line.size() && line[p] == '[') {
            size_t end = line.find(']', p);
            if (end == std::string::npos) break;
            auto stamp = line.substr(p+1, end-p-1);
            auto colon = stamp.find(':');
            if (colon == std::string::npos || colon == 0 || colon > 5 || stamp.substr(0, colon).find_first_not_of("0123456789") != std::string::npos) break;
            auto secs = stamp.substr(colon+1);
            if (secs.empty() || secs.size() > 8 || secs.find_first_not_of("0123456789.") != std::string::npos) break;
            char *tail = nullptr;
            auto min = std::strtoul(stamp.substr(0, colon).c_str(), nullptr, 10);
            double sec = std::strtod(secs.c_str(), &tail);
            if (*tail || !std::isfinite(sec) || sec < 0 || sec >= 60 || min > 10000) break;
            stamps.push_back(min * 60000 + static_cast<uint32_t>(sec * 1000 + 0.5));
            p = end + 1;
        }
        std::string words = line.substr(p);
        if (!words.empty() && words.back() == '\r') words.pop_back();
        for (auto ms : stamps) if (out.size() < 5000) out.push_back({ms, words});
    }
    for (auto &l : out) l.ms = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(l.ms) + offset));
    std::stable_sort(out.begin(), out.end(), [](const Lyric &a, const Lyric &b) { return a.ms < b.ms; });
    return out;
}
std::string lyric_at(const std::vector<Lyric> &ls, uint32_t ms) {
    auto it = std::upper_bound(ls.begin(), ls.end(), ms, [](uint32_t t, const Lyric &l) { return t < l.ms; });
    return it == ls.begin() ? "" : std::prev(it)->text;
}
uint32_t uniform_index(uint32_t count, uint32_t (*rng)()) {
    if (count < 2) return 0;
    uint32_t threshold = -count % count, r;
    do { r = rng(); } while (r < threshold);
    return r % count;
}
std::vector<uint8_t> wav_header(uint32_t bytes, uint32_t rate) {
    std::vector<uint8_t> b(44, 0);
    auto put = [&](size_t pos, uint32_t v, size_t n) { for (size_t i = 0; i < n; ++i) b[pos+i] = v >> (8*i); };
    std::copy_n("RIFF", 4, b.begin()); put(4, bytes + 36, 4);
    std::copy_n("WAVEfmt ", 8, b.begin()+8); put(16, 16, 4); put(20, 1, 2); put(22, 1, 2);
    put(24, rate, 4); put(28, rate*2, 4); put(32, 2, 2); put(34, 16, 2);
    std::copy_n("data", 4, b.begin()+36); put(40, bytes, 4);
    return b;
}
bool supported_cover_header(const std::vector<uint8_t> &b) {
    auto dims = [](uint32_t w, uint32_t h) { return w && h && w <= 1024 && h <= 1024 && static_cast<uint64_t>(w)*h <= 262144; };
    const uint8_t png[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (b.size() >= 29 && std::equal(std::begin(png), std::end(png), b.begin())) {
        auto big = [&](size_t p) { return static_cast<uint32_t>(b[p]) << 24 | static_cast<uint32_t>(b[p+1]) << 16 | static_cast<uint32_t>(b[p+2]) << 8 | b[p+3]; };
        return big(8) == 13 && std::equal(b.begin()+12, b.begin()+16, "IHDR") && b[28] == 0 && dims(big(16), big(20));
    }
    if (b.size() < 4 || b[0] != 0xff || b[1] != 0xd8) return false;
    size_t p = 2;
    while (p + 4 <= b.size()) {
        if (b[p++] != 0xff) return false;
        while (p < b.size() && b[p] == 0xff) ++p;
        if (p + 3 > b.size()) return false;
        uint8_t marker = b[p++];
        if (marker == 0xda || marker == 0xd9) return false;
        if (marker == 1 || (marker >= 0xd0 && marker <= 0xd7)) continue;
        size_t len = (b[p] << 8) | b[p+1];
        if (len < 2 || p + len > b.size()) return false;
        if (marker == 0xc0 && len >= 8) return b[p+2] == 8 && dims((b[p+5] << 8) | b[p+6], (b[p+3] << 8) | b[p+4]);
        if (marker >= 0xc1 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc) return false;
        p += len;
    }
    return false;
}
}
