#pragma once
#include "core.hpp"
#include <atomic>
#include <mutex>
#include <set>

namespace mp3 {
struct Settings {
    int volume = 45;
    int brightness = 65;
    int font_size = 16;
    bool noise_gate = false;
    bool power_save = true;
    PlayMode mode = PlayMode::Sequential;
    std::string record_dir = "/sdcard/Recordings";
};
struct Entry { std::string path; bool directory; uint64_t bytes; };
class Storage {
public:
    Settings settings;
    std::set<std::string> favorites;
    bool mounted = false;
    std::atomic<bool> scanning{false};
    void init();
    bool save();
    bool mount();
    bool scan();
    bool take_scan(std::vector<Track> &tracks, std::string &notice);
    bool favorite(const std::string &path);
    std::vector<Entry> list(const std::string &dir, std::string &error);
    bool rename_file(const std::string &path, const std::string &name, std::string &error);
    bool remove_file(const std::string &path, std::string &error);
    bool mkdirs(const std::string &path);
    std::string read_text(const std::string &path, size_t limit = 256 * 1024);
    std::string cover(const std::string &track);
    std::string capacity();
private:
    std::mutex mutex_;
    std::vector<Track> pending_;
    std::string notice_;
    bool ready_ = false;
    static void scan_task(void *arg);
    void walk(const std::string &dir, std::vector<Track> &out, unsigned depth, bool &truncated);
};
extern Storage storage;
}
