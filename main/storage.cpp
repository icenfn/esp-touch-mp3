#include "storage.hpp"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "bsp/esp-bsp.h"
#include "cJSON.h"
#include "esp_vfs_fat.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace mp3 {
Storage storage;
void Storage::init() {
    // Never erase NVS implicitly: preserve user preferences on storage errors.
    if (nvs_flash_init() != ESP_OK) return;
    nvs_handle_t h;
    if (nvs_open("touch_mp3", NVS_READONLY, &h) != ESP_OK) return;
    size_t len = 0;
    if (nvs_get_blob(h, "prefs_v1", nullptr, &len) == ESP_OK && len > 0 && len <= 24576) {
        std::string data(len, '\0');
        if (nvs_get_blob(h, "prefs_v1", data.data(), &len) == ESP_OK) {
            cJSON *j = cJSON_Parse(data.c_str());
            auto number = [&](const char *key, int fallback, int lo, int hi) {
                auto v = cJSON_GetObjectItemCaseSensitive(j, key);
                return cJSON_IsNumber(v) ? std::clamp(v->valueint, lo, hi) : fallback;
            };
            if (j) {
                settings.volume = number("volume", 45, 0, 100);
                settings.brightness = number("brightness", 65, 1, 100);
                settings.font_size = number("font", 16, 14, 16) == 14 ? 14 : 16;
                settings.noise_gate = number("gate", 0, 0, 1);
                settings.power_save = number("save", 1, 0, 1);
                settings.mode = static_cast<PlayMode>(number("mode", 0, 0, 2));
                auto dir = cJSON_GetObjectItemCaseSensitive(j, "record_dir");
                if (cJSON_IsString(dir) && safe_path(dir->valuestring)) settings.record_dir = dir->valuestring;
                auto fav = cJSON_GetObjectItemCaseSensitive(j, "favorites");
                cJSON *v;
                cJSON_ArrayForEach(v, fav) if (favorites.size() < 256 && cJSON_IsString(v) && safe_path(v->valuestring)) favorites.insert(v->valuestring);
                cJSON_Delete(j);
            }
        }
    }
    nvs_close(h);
}
bool Storage::save() {
    cJSON *j = cJSON_CreateObject();
    if (!j) return false;
    cJSON_AddNumberToObject(j, "volume", settings.volume);
    cJSON_AddNumberToObject(j, "brightness", settings.brightness);
    cJSON_AddNumberToObject(j, "font", settings.font_size);
    cJSON_AddNumberToObject(j, "gate", settings.noise_gate);
    cJSON_AddNumberToObject(j, "save", settings.power_save);
    cJSON_AddNumberToObject(j, "mode", static_cast<int>(settings.mode));
    cJSON_AddStringToObject(j, "record_dir", settings.record_dir.c_str());
    auto arr = cJSON_AddArrayToObject(j, "favorites");
    for (auto &s : favorites) cJSON_AddItemToArray(arr, cJSON_CreateString(s.c_str()));
    char *data = cJSON_PrintUnformatted(j);
    nvs_handle_t h;
    bool ok = false;
    if (data && strlen(data) + 1 <= 24576 && nvs_open("touch_mp3", NVS_READWRITE, &h) == ESP_OK) {
        ok = nvs_set_blob(h, "prefs_v1", data, strlen(data)+1) == ESP_OK && nvs_commit(h) == ESP_OK;
        nvs_close(h);
    }
    cJSON_free(data); cJSON_Delete(j);
    return ok;
}
bool Storage::mount() {
    if (mounted) return true;
    mounted = bsp_sdcard_mount() == ESP_OK;
    if (mounted) { mkdirs(MUSIC_ROOT); mkdirs(settings.record_dir); mkdirs("/sdcard/System"); }
    return mounted;
}
bool Storage::mkdirs(const std::string &path) {
    if (!mounted || !safe_path(path)) return false;
    for (size_t p = 8; p <= path.size(); ++p) if (p == path.size() || path[p] == '/') {
        std::string sub = path.substr(0, p);
        if (::mkdir(sub.c_str(), 0755) != 0 && errno != EEXIST) return false;
    }
    return true;
}
bool Storage::favorite(const std::string &path) {
    bool had = favorites.count(path);
    if (!had && favorites.size() >= 256) return false;
    if (had) favorites.erase(path); else favorites.insert(path);
    if (save()) return true;
    if (had) favorites.insert(path); else favorites.erase(path);
    return false;
}
void Storage::walk(const std::string &dir, std::vector<Track> &out, unsigned depth, bool &truncated) {
    if (depth > 12 || out.size() >= MAX_TRACKS) { truncated = true; return; }
    DIR *d = opendir(dir.c_str());
    if (!d) { truncated = true; return; }
    std::vector<std::string> children;
    dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        std::string path = dir + "/" + e->d_name;
        if (!safe_path(path)) { truncated = true; continue; }
        struct stat st{};
        if (stat(path.c_str(), &st)) continue;
        if (S_ISDIR(st.st_mode)) { if (children.size() < 512) children.push_back(path); else truncated = true; }
        else if (S_ISREG(st.st_mode) && music_file(path)) {
            if (out.size() < MAX_TRACKS) out.push_back({path, without_extension(filename(path))});
            else { truncated = true; break; }
        }
        vTaskDelay(1);
    }
    closedir(d); // Close before recursion: BSP allows five open files.
    for (auto &child : children) {
        if (out.size() >= MAX_TRACKS) { truncated = true; break; }
        walk(child, out, depth + 1, truncated);
    }
}
void Storage::scan_task(void *arg) {
    auto self = static_cast<Storage *>(arg);
    std::vector<Track> tracks;
    bool partial = false;
    self->walk(MUSIC_ROOT, tracks, 0, partial);
    std::sort(tracks.begin(), tracks.end(), [](const Track &a, const Track &b) { return a.path < b.path; });
    {
        std::lock_guard<std::mutex> lock(self->mutex_);
        self->pending_ = std::move(tracks);
        self->notice_ = partial ? "扫描完成（部分目录不可读或达到容量/深度限制）" : "扫描完成";
        self->ready_ = true;
    }
    self->scanning = false;
    vTaskDelete(nullptr);
}
bool Storage::scan() {
    if (!mounted || scanning.exchange(true)) return false;
    if (xTaskCreate(scan_task, "music_scan", 6144, this, 2, nullptr) != pdPASS) { scanning = false; return false; }
    return true;
}
bool Storage::take_scan(std::vector<Track> &tracks, std::string &notice) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ready_) return false;
    tracks = std::move(pending_); notice = notice_; ready_ = false; return true;
}
std::vector<Entry> Storage::list(const std::string &dir, std::string &error) {
    std::vector<Entry> out;
    if (!mounted || !safe_path(dir)) { error = "SD 卡未就绪或路径无效"; return out; }
    DIR *d = opendir(dir.c_str());
    if (!d) { error = "无法读取目录"; return out; }
    dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        std::string path = dir + "/" + e->d_name;
        struct stat st{};
        if (!safe_path(path) || stat(path.c_str(), &st)) continue;
        if (out.size() >= 500) { error = "仅显示前 500 项"; break; }
        out.push_back({path, S_ISDIR(st.st_mode), static_cast<uint64_t>(st.st_size)});
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) { return a.directory != b.directory ? a.directory : a.path < b.path; });
    return out;
}
bool Storage::rename_file(const std::string &path, const std::string &name, std::string &error) {
    if (!mounted || scanning || !safe_path(path) || path == SD_ROOT || !valid_name(name)) { error = "名称无效、正在扫描或 SD 未就绪"; return false; }
    auto target = parent_path(path) + "/" + name;
    struct stat st{};
    if (!safe_path(target) || stat(target.c_str(), &st) == 0) { error = "名称过长或目标已存在"; return false; }
    if (::rename(path.c_str(), target.c_str())) { error = strerror(errno); return false; }
    // Update favorites for the renamed file, and descendants of renamed directories.
    std::set<std::string> updated;
    for (auto &f : favorites) updated.insert(f == path || f.rfind(path + "/", 0) == 0 ? target + f.substr(path.size()) : f);
    favorites = std::move(updated);
    if (settings.record_dir == path || settings.record_dir.rfind(path + "/", 0) == 0)
        settings.record_dir = target + settings.record_dir.substr(path.size());
    if (!save()) error = "文件已重命名，但收藏更新保存失败";
    return true;
}
bool Storage::remove_file(const std::string &path, std::string &error) {
    if (!mounted || scanning || !safe_path(path) || path == SD_ROOT) { error = "正在扫描或路径不可操作"; return false; }
    if (settings.record_dir == path || settings.record_dir.rfind(path + "/", 0) == 0) { error = "不能删除当前录音目录或其上级目录"; return false; }
    struct stat st{};
    if (stat(path.c_str(), &st)) { error = "文件不存在"; return false; }
    int r = S_ISDIR(st.st_mode) ? ::rmdir(path.c_str()) : ::unlink(path.c_str());
    if (r) { error = "删除失败（目录必须为空）"; return false; }
    if (favorites.erase(path) && !save()) error = "文件已删除，但收藏保存失败";
    return true;
}
std::string Storage::read_text(const std::string &path, size_t limit) {
    if (!mounted || !safe_path(path)) return "";
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return "";
    std::string out;
    char b[512]; size_t n;
    while (out.size() < limit && (n = fread(b, 1, std::min(sizeof(b), limit - out.size()), f))) out.append(b, n);
    fclose(f); return out;
}
std::string Storage::cover(const std::string &track) {
    for (const auto &p : {without_extension(track) + ".jpg", without_extension(track) + ".png", parent_path(track) + "/cover.jpg", parent_path(track) + "/cover.png"}) {
        struct stat st{};
        if (safe_path(p) && stat(p.c_str(), &st) == 0 && st.st_size > 0 && st.st_size <= 512 * 1024) {
            FILE *f = fopen(p.c_str(), "rb");
            if (!f) continue;
            std::vector<uint8_t> header(std::min<size_t>(st.st_size, 65536));
            auto n = fread(header.data(), 1, header.size(), f); fclose(f); header.resize(n);
            if (supported_cover_header(header)) return "S:" + p.substr(7);
        }
    }
    return "";
}
std::string Storage::capacity() {
    if (!mounted) return "SD 卡未挂载";
    uint64_t total = 0, free = 0;
    if (esp_vfs_fat_info(SD_ROOT, &total, &free) != ESP_OK) return "容量读取失败";
    char b[96]; snprintf(b, sizeof(b), "总计 %.2f GB\n可用 %.2f GB", total / 1073741824.0, free / 1073741824.0); return b;
}
}
