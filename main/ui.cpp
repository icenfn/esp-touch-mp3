#include "ui.hpp"
#include "audio.hpp"
#include "board.hpp"
#include "storage.hpp"
#include "ime.hpp"
#include "fonts.hpp"
#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "lvgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <string>
#include <utility>

namespace mp3 {
namespace {
constexpr uint32_t BG = 0x101318, SURFACE = 0x191C20, CARD = 0x20242A;
constexpr uint32_t HIGH = 0x292E35, OUTLINE = 0x343A40, ACCENT = 0xB7C7FF;
constexpr uint32_t ON_ACCENT = 0x1D2B4D, MUTED = 0xAEB5BF, WHITE = 0xF2F4F8, DANGER = 0xFFB4AB;
enum class Page { Home, Music, Songs, Favorites, Player, Lyrics, Timer, Recorder, Files, File, Settings, Sound, Display, RecordSettings, SD, System, Bluetooth };
struct Route { Page page; std::string path; };
std::vector<Route> history{{Page::Home, ""}};
std::vector<Track> library;
std::vector<std::string> random_history;
size_t random_cursor = 0;
lv_obj_t *body = nullptr, *clock_label = nullptr, *battery_fill = nullptr, *battery_text = nullptr, *back_button = nullptr;
lv_obj_t *appbar_title = nullptr, *nav_bar = nullptr;
lv_obj_t *nav_pills[4]{}, *nav_icons[4]{}, *nav_texts[4]{};
lv_obj_t *toast_obj = nullptr, *toast_text = nullptr, *player_state = nullptr, *position_label = nullptr, *lyric_label = nullptr, *record_label = nullptr;
lv_obj_t *song_rows = nullptr;
lv_obj_t *modal = nullptr;
std::string search_query, player_path;
std::vector<Lyric> lyrics;
AudioStatus status;
uint32_t seen_finished = 0, seen_revision = 0, toast_until = 0;
uint32_t last_battery = 0;
int battery = -1, baseline_battery = -1;
int64_t baseline_at = 0;
bool charging = false, redraw = false, dimmed = false, shutdown_requested = false;
bool favorites_only = false;
size_t list_page = 0;
uint32_t record_delay = 0, record_duration = 120;
int64_t recording_requested_until = 0;
void render();
void go(Page page, const std::string &path = "");
void toast(const std::string &text);

void callback(lv_obj_t *object, lv_event_code_t code, std::function<void(lv_event_t *)> fn) {
    auto data = new std::function<void(lv_event_t *)>(std::move(fn));
    lv_obj_add_event_cb(object, [](lv_event_t *e) { (*static_cast<std::function<void(lv_event_t *)> *>(lv_event_get_user_data(e)))(e); }, code, data);
    lv_obj_add_event_cb(object, [](lv_event_t *e) { delete static_cast<std::function<void(lv_event_t *)> *>(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, data);
}
lv_obj_t *label(lv_obj_t *parent, const std::string &text, uint32_t color = 0xF4F4F7) {
    auto l = lv_label_create(parent); lv_label_set_text(l, text.c_str());
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(l, ui_font(storage.settings.font_size), 0);
    lv_obj_set_width(l, LV_PCT(100)); lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP); return l;
}
lv_obj_t *box(lv_obj_t *parent, int height = LV_SIZE_CONTENT) {
    auto obj = lv_obj_create(parent);
    lv_obj_set_width(obj, LV_PCT(100)); lv_obj_set_height(obj, height);
    lv_obj_set_style_bg_color(obj, lv_color_hex(SURFACE), 0);
    lv_obj_set_style_border_width(obj, 1, 0); lv_obj_set_style_border_color(obj, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_radius(obj, 22, 0);
    lv_obj_set_style_pad_all(obj, 16, 0); lv_obj_set_style_pad_row(obj, 10, 0);
    lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_COLUMN); return obj;
}
lv_obj_t *button(lv_obj_t *parent, const std::string &text, std::function<void()> action, bool accent = false) {
    auto b = lv_button_create(parent); lv_obj_set_width(b, LV_PCT(100)); lv_obj_set_height(b, 48);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(accent ? ACCENT : HIGH), 0);
    lv_obj_set_style_text_color(b, lv_color_hex(accent ? ON_ACCENT : WHITE), 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_radius(b, 18, 0); lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_hor(b, 14, 0);
    auto l = label(b, text, accent ? ON_ACCENT : WHITE); lv_obj_set_width(l, LV_PCT(100)); lv_obj_center(l);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    callback(b, LV_EVENT_CLICKED, [action](lv_event_t *) { action(); }); return b;
}
lv_obj_t *horizontal(lv_obj_t *parent, int height = 48) {
    auto r = lv_obj_create(parent); lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), height); lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 8, 0); lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE); return r;
}
void mini(lv_obj_t *row, const std::string &text, std::function<void()> action, bool accent = false) {
    auto b = button(row, text, action, accent); lv_obj_set_width(b, 0); lv_obj_set_flex_grow(b, 1);
    lv_obj_set_height(b, LV_PCT(100));
    auto l = lv_obj_get_child(b, 0); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}
void title(const std::string &text, const std::string &subtitle = "") {
    if (appbar_title) lv_label_set_text(appbar_title, text.c_str());
    if (!subtitle.empty()) {
        auto l = label(body, subtitle, MUTED);
        lv_obj_set_style_text_font(l, ui_font(14), 0);
        lv_obj_set_style_pad_left(l, 4, 0);
    }
}
std::string duration(uint32_t ms) {
    char b[32]; std::snprintf(b, sizeof(b), "%02lu:%02lu", static_cast<unsigned long>(ms/60000), static_cast<unsigned long>((ms/1000)%60)); return b;
}
void toast(const std::string &text) {
    lv_label_set_text(toast_text, text.c_str()); lv_obj_remove_flag(toast_obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(toast_obj); toast_until = lv_tick_get() + 3500;
}
void saved() { if (!storage.save()) toast("保存失败：请检查 NVS 空间"); }
void go(Page page, const std::string &path) {
    if (history.size() < 24) history.push_back({page, path});
    redraw = true; ime_hide();
}
void back() {
    if (modal) { ime_hide(); lv_obj_delete_async(modal); modal = nullptr; return; }
    if (history.size() > 1) history.pop_back();
    redraw = true; ime_hide();
}
bool busy_files() {
    auto s = audio.status();
    return storage.scanning || s.pending || s.state != AudioState::Idle || s.countdown || esp_timer_get_time() < recording_requested_until;
}
bool command(bool result) { if (!result) toast("操作队列已满或参数无效，请稍后重试"); return result; }

void dismiss_modal() {
    ime_hide();
    if (modal) { lv_obj_delete_async(modal); modal = nullptr; }
}
void prompt(const std::string &heading, const std::string &initial, std::function<void(std::string)> accept, size_t max = 255) {
    dismiss_modal();
    modal = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(modal, 8, 57); lv_obj_set_size(modal, 394, 196);
    lv_obj_set_style_bg_color(modal, lv_color_hex(SURFACE), 0); lv_obj_set_style_border_color(modal, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_text_font(modal, ui_font(), 0);
    lv_obj_set_style_text_color(modal, lv_color_white(), 0);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_all(modal, 10, 0);
    label(modal, heading);
    auto ta = lv_textarea_create(modal); lv_obj_set_size(ta, LV_PCT(100), 47);
    lv_obj_set_style_text_font(ta, ui_font(), 0);
    lv_obj_set_style_bg_color(ta, lv_color_hex(HIGH), 0);
    lv_obj_set_style_border_color(ta, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_radius(ta, 14, 0);
    lv_textarea_set_one_line(ta, true); lv_textarea_set_max_length(ta, max);
    lv_textarea_set_text(ta, initial.c_str()); ime_attach(ta);
    auto commit = [ta, accept]() { std::string text = lv_textarea_get_text(ta); dismiss_modal(); accept(text); };
    auto r = horizontal(modal); mini(r, "取消", [] { dismiss_modal(); }); mini(r, "确定", commit, true);
    callback(ta, LV_EVENT_READY, [commit](lv_event_t *) { commit(); });
    ime_show(ta);
}
void confirm(const std::string &text, std::function<void()> accept) {
    dismiss_modal();
    modal = lv_obj_create(lv_layer_top()); lv_obj_set_size(modal, 374, LV_SIZE_CONTENT); lv_obj_center(modal);
    lv_obj_set_style_bg_color(modal, lv_color_hex(CARD), 0); lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_text_font(modal, ui_font(), 0);
    label(modal, text);
    auto r = horizontal(modal); mini(r, "取消", [] { dismiss_modal(); });
    mini(r, "确认", [accept] { dismiss_modal(); accept(); }, true);
}
void minutes_prompt(const std::string &heading, uint32_t current, std::function<void(uint32_t)> accept) {
    prompt(heading + "（分钟，0–1440）", std::to_string(current/60), [accept](std::string s) {
        if (s.empty() || s.size() > 4 || s.find_first_not_of("0123456789") != std::string::npos) { toast("请输入 0–1440 的整数分钟"); return; }
        unsigned long n = std::strtoul(s.c_str(), nullptr, 10);
        if (n > 1440) { toast("最大 1440 分钟"); return; }
        accept(n * 60); redraw = true;
    }, 4);
}
void play_track(const std::string &path, bool reset_history = true) {
    auto s = audio.status();
    if (s.state == AudioState::Recording) { toast("请先停止录音"); return; }
    if (command(audio.play(path))) {
        player_path = path;
        lyrics = parse_lrc(storage.read_text(without_extension(path) + ".lrc"));
        if (reset_history) { random_history = {path}; random_cursor = 0; }
    }
}
void next_track(bool manual = true, bool previous = false) {
    if (library.empty()) return;
    auto it = std::find_if(library.begin(), library.end(), [](const Track &t) { return t.path == player_path; });
    size_t index = it == library.end() ? 0 : static_cast<size_t>(it - library.begin());
    if (storage.settings.mode == PlayMode::Random && library.size() > 1) {
        if (previous && random_cursor > 0) { play_track(random_history[--random_cursor], false); return; }
        if (!previous && random_cursor + 1 < random_history.size()) { play_track(random_history[++random_cursor], false); return; }
        // Hardware entropy is explicitly enabled in main; rejection sampling
        // removes bias and excludes only the currently playing track.
        uint32_t r = uniform_index(library.size()-1, esp_random);
        index = r >= index ? r + 1 : r;
        if (random_history.size() >= 256) random_history.erase(random_history.begin());
        random_history.push_back(library[index].path); random_cursor = random_history.size()-1;
    } else if (!(storage.settings.mode == PlayMode::RepeatOne && !manual)) {
        if (!previous && index + 1 >= library.size()) {
            if (!manual) { toast("列表已播放完毕"); return; }
            index = 0;
        } else index = previous ? (index ? index-1 : library.size()-1) : index+1;
    }
    play_track(library[index].path, false); redraw = true;
}
const char *mode_name() {
    switch (storage.settings.mode) {
    case PlayMode::RepeatOne: return "单曲循环";
    case PlayMode::Random: return "真随机";
    default: return "顺序播放";
    }
}
void scan() { if (!storage.scan()) toast(storage.mounted ? "正在扫描或任务创建失败" : "请先挂载 SD 卡"); else toast("后台扫描 /Music 及子目录…"); }

void fill_song_rows() {
    if (!song_rows) return;
    lv_obj_clean(song_rows);
    std::vector<const Track *> matches;
    auto q = ascii_lower(search_query);
    for (auto &t : library) if ((!favorites_only || storage.favorites.count(t.path)) && ascii_lower(t.path).find(q) != std::string::npos) matches.push_back(&t);
    size_t pages = std::max<size_t>(1, (matches.size() + 39) / 40);
    list_page = std::min(list_page, pages-1);
    label(song_rows, std::to_string(matches.size()) + " 首 · " + std::to_string(list_page+1) + "/" + std::to_string(pages), MUTED);
    for (size_t i = list_page*40; i < std::min(matches.size(), (list_page+1)*40); ++i) {
        auto t = *matches[i];
        button(song_rows, (storage.favorites.count(t.path) ? LV_SYMBOL_OK "  " : LV_SYMBOL_AUDIO "  ") + t.title,
            [path=t.path] { play_track(path); go(Page::Player); });
    }
    if (matches.empty()) label(song_rows, storage.scanning ? "正在扫描…" : "没有匹配的歌曲\n请把音乐放在 SD 卡 /Music/ 目录", MUTED);
    if (pages > 1) {
        auto r = horizontal(song_rows);
        mini(r, "上一页", [] { if (list_page) --list_page; redraw = true; });
        mini(r, "下一页", [pages] { if (list_page+1 < pages) ++list_page; redraw = true; });
    }
}
void song_list(bool favorites) {
    favorites_only = favorites;
    title(favorites ? "我的收藏" : "本地歌曲", "点按播放 · 扫描包含子目录");
    auto ta = lv_textarea_create(body); lv_obj_set_size(ta, LV_PCT(100), 44);
    lv_textarea_set_one_line(ta, true); lv_textarea_set_max_length(ta, 80); lv_textarea_set_placeholder_text(ta, "搜索歌曲或目录");
    lv_textarea_set_text(ta, search_query.c_str()); ime_attach(ta);
    callback(ta, LV_EVENT_VALUE_CHANGED, [ta](lv_event_t *) { search_query = lv_textarea_get_text(ta); list_page = 0; fill_song_rows(); });
    song_rows = lv_obj_create(body); lv_obj_remove_style_all(song_rows);
    lv_obj_set_size(song_rows, LV_PCT(100), LV_SIZE_CONTENT); lv_obj_set_flex_flow(song_rows, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(song_rows, 8, 0);
    fill_song_rows();
}
void player() {
    title("正在播放", "板载扬声器 · 本地音乐");
    auto card = box(body, 158);
    lv_obj_set_style_pad_all(card, 12, 0);
    auto info = horizontal(card, 132);
    auto disc = lv_obj_create(info); lv_obj_set_size(disc, 126, 126); lv_obj_set_style_radius(disc, 22, 0);
    lv_obj_set_style_bg_color(disc, lv_color_hex(HIGH), 0); lv_obj_set_style_border_width(disc, 0, 0);
    lv_obj_remove_flag(disc, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(disc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(disc, 0, 0);
    auto art = storage.cover(player_path);
    if (!art.empty()) {
        auto image = lv_image_create(disc); lv_image_set_src(image, art.c_str());
        lv_obj_set_size(image, 126, 126); lv_image_set_inner_align(image, LV_IMAGE_ALIGN_CONTAIN); lv_obj_center(image);
    } else {
        auto dot = lv_obj_create(disc); lv_obj_set_size(dot, 70, 70); lv_obj_center(dot);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0); lv_obj_set_style_bg_color(dot, lv_color_hex(ACCENT), 0); lv_obj_set_style_border_width(dot, 0, 0);
        auto l = label(dot, LV_SYMBOL_AUDIO, ON_ACCENT); lv_obj_set_width(l, LV_SIZE_CONTENT); lv_obj_center(l);
    }
    auto detail = lv_obj_create(info); lv_obj_remove_style_all(detail);
    lv_obj_set_width(detail, 0); lv_obj_set_flex_grow(detail, 1); lv_obj_set_height(detail, 118);
    lv_obj_set_flex_flow(detail, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(detail, 10, 0);
    auto name = label(detail, player_path.empty() ? "选择一首喜欢的歌" : without_extension(filename(player_path)));
    lv_obj_set_height(name, 52); lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    label(detail, "本地音频", MUTED);
    position_label = label(detail, duration(status.path == player_path ? status.position_ms : 0), ACCENT);
    auto controls = horizontal(body, 60);
    mini(controls, LV_SYMBOL_PREV, [] { next_track(true, true); redraw = true; });
    auto b = button(controls, status.state == AudioState::Playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, [] {
        auto s = audio.status();
        if (s.state == AudioState::Playing || s.state == AudioState::Paused) command(audio.toggle_pause());
        else if (!player_path.empty()) play_track(player_path);
        else { list_page = 0; go(Page::Songs); }
    }, true);
    lv_obj_set_height(b, LV_PCT(100));
    lv_obj_set_width(b, 0); lv_obj_set_flex_grow(b, 1); player_state = lv_obj_get_child(b, 0); lv_obj_set_style_text_align(player_state, LV_TEXT_ALIGN_CENTER, 0);
    mini(controls, LV_SYMBOL_NEXT, [] { next_track(); redraw = true; });
    auto tools = horizontal(body, 44);
    mini(tools, storage.favorites.count(player_path) ? "已收藏" : "+ 收藏", [] {
        if (player_path.empty()) return;
        if (!storage.favorite(player_path)) toast("收藏保存失败或已达 256 首上限");
        redraw = true;
    });
    mini(tools, "歌词", [] { go(Page::Lyrics); }); mini(tools, "定时", [] { go(Page::Timer); });
    auto actions = horizontal(body, 44);
    mini(actions, mode_name(), [] {
        storage.settings.mode = static_cast<PlayMode>((static_cast<int>(storage.settings.mode)+1)%3); saved(); redraw = true;
    });
    mini(actions, "停止播放", [] { command(audio.stop()); });
}
void start_recording() {
    auto s = audio.status();
    if (s.state == AudioState::Recording || s.countdown || esp_timer_get_time() < recording_requested_until) { toast("录音或计划已在运行"); return; }
    if (!storage.mounted || !storage.mkdirs(storage.settings.record_dir)) { toast("录音目录不可写，请检查 SD 卡"); return; }
    auto launch = [] {
        time_t now = time(nullptr); tm t{}; localtime_r(&now, &t); char b[64];
        strftime(b, sizeof(b), "REC_%Y%m%d_%H%M%S", &t);
        auto path = storage.settings.record_dir + "/" + b + "_" + std::to_string(esp_timer_get_time()/1000) + ".wav";
        if (command(audio.record(path, record_delay, record_duration, storage.settings.noise_gate))) {
            recording_requested_until = esp_timer_get_time() + 1000000;
            toast(record_delay ? "录音倒计时已设置" : "录音启动中");
        }
    };
    if (s.state == AudioState::Playing || s.state == AudioState::Paused) confirm("开始录音将停止音乐，是否继续？", launch);
    else launch();
}
void recorder() {
    title("录音", "24kHz / 16-bit / 单声道 WAV");
    auto card = box(body, 105);
    record_label = label(card, "准备录音", ACCENT);
    label(card, storage.settings.noise_gate ? "轻量噪声门已开（非 AI 降噪）" : "原始麦克风采集", MUTED);
    auto r = horizontal(body); mini(r, "开始 / 预约", start_recording, true); mini(r, "停止 / 取消", [] { command(audio.stop()); });
    button(body, "倒计时开始：" + std::to_string(record_delay/60) + " 分钟", [] {
        minutes_prompt("开始延迟", record_delay, [](uint32_t s) { record_delay = s; });
    });
    button(body, "录音时长：" + (record_duration ? std::to_string(record_duration/60) + " 分钟" : "手动结束"), [] {
        minutes_prompt("录音时长（0 = 手动结束）", record_duration, [](uint32_t s) { record_duration = s; });
    });
    auto times = horizontal(body);
    for (uint32_t minutes : {2u, 30u, 60u}) mini(times, std::to_string(minutes) + " min", [minutes] { record_duration = minutes*60; redraw = true; });
    button(body, LV_SYMBOL_DIRECTORY "  录音文件 / 重命名", [] { go(Page::Files, storage.settings.record_dir); });
    label(body, "倒计时与时长可同时设置；离开页面仍继续。计划不跨关机保存。", MUTED);
}
void timer_page() {
    title("睡眠定时", "结束后停止音频、保存录音并请求 PMU 关机");
    label(body, status.sleep_left ? "剩余 " + duration(status.sleep_left*1000) : "未启用", ACCENT);
    for (uint32_t n : {15u, 30u, 60u}) button(body, std::to_string(n) + " 分钟后关闭", [n] { command(audio.sleep(n*60)); toast("定时已设置"); redraw = true; });
    button(body, "自定义", [] { minutes_prompt("定时关闭", 900, [](uint32_t s) { command(audio.sleep(s)); toast("定时已更新"); }); });
    button(body, "取消定时", [] { command(audio.sleep(0)); toast("定时已取消"); redraw = true; });
    label(body, "USB 供电时 PMU 不一定完全断电；至少会停止音频并熄屏。", MUTED);
}

void file_browser(const std::string &path) {
    title("文件管理", path.substr(7).empty() ? "/" : path.substr(7));
    std::string error;
    auto entries = storage.list(path, error);
    auto tools = horizontal(body);
    mini(tools, LV_SYMBOL_REFRESH " 刷新", [] { redraw = true; });
    mini(tools, "+ 文件夹", [path] {
        if (busy_files()) { toast("请先停止音频、录音计划及扫描"); return; }
        prompt("新建文件夹", "", [path](std::string name) {
            if (busy_files() || !valid_name(name) || !storage.mkdirs(path + "/" + name)) toast("创建失败或名称无效");
            else redraw = true;
        });
    });
    if (!error.empty()) label(body, error, DANGER);
    if (entries.empty()) label(body, "目录为空", MUTED);
    for (const auto &entry : entries) {
        button(body, std::string(entry.directory ? LV_SYMBOL_DIRECTORY "  " : LV_SYMBOL_FILE "  ") + filename(entry.path), [entry] {
            go(entry.directory ? Page::Files : Page::File, entry.path);
        });
    }
    label(body, "点按文件可查看、重命名、删除。", MUTED);
    if (path != SD_ROOT && path != MUSIC_ROOT && path != storage.settings.record_dir) {
        button(body, "管理此目录", [path] { go(Page::File, path); });
    }
}
void file_details(const std::string &path) {
    title(filename(path), path.substr(7));
    std::string error;
    if (music_file(path)) button(body, LV_SYMBOL_PLAY "  播放文件", [path] { play_track(path); go(Page::Player); }, true);
    button(body, "重命名", [path] {
        if (busy_files()) { toast("请先停止音频、录音计划及扫描"); return; }
        prompt("新名称（包含扩展名）", filename(path), [path](std::string name) {
            std::string error;
            if (busy_files() || !storage.rename_file(path, name, error)) { toast(error.empty() ? "文件正在使用" : error); return; }
            if (player_path == path || player_path.rfind(path + "/", 0) == 0) {
                player_path = parent_path(path) + "/" + name + player_path.substr(path.size());
                lyrics = parse_lrc(storage.read_text(without_extension(player_path) + ".lrc"));
            }
            toast(error.empty() ? "重命名成功" : error); history.pop_back(); redraw = true; scan();
        });
    });
    button(body, LV_SYMBOL_TRASH "  删除", [path] {
        if (busy_files()) { toast("请先停止音频、录音计划及扫描"); return; }
        confirm("永久删除：" + filename(path) + "？\n目录必须为空，此操作无法撤销。", [path] {
            std::string error;
            if (busy_files() || !storage.remove_file(path, error)) { toast(error.empty() ? "文件正在使用" : error); return; }
            toast(error.empty() ? "已删除" : error); history.pop_back(); redraw = true; scan();
        });
    });
    auto ext = ascii_lower(path.substr(path.find_last_of('.')+1));
    if (ext == "txt" || ext == "lrc" || ext == "tsv") {
        label(body, "UTF-8 文本预览（最多 4 KiB）", MUTED);
        auto text = storage.read_text(path, 4096);
        label(body, text.empty() ? "文件为空或无法读取" : text);
    }
}
void slider(const std::string &name, int value, int min, int max, std::function<void(int, bool)> changed) {
    auto card = box(body);
    auto text = label(card, name + "  " + std::to_string(value) + "%");
    auto s = lv_slider_create(card); lv_obj_set_size(s, LV_PCT(100), 12); lv_slider_set_range(s, min, max); lv_slider_set_value(s, value, LV_ANIM_OFF);
    lv_obj_set_style_margin_ver(s, 14, 0); lv_obj_set_style_bg_color(s, lv_color_hex(ACCENT), LV_PART_INDICATOR);
    callback(s, LV_EVENT_VALUE_CHANGED, [s, text, name, changed](lv_event_t *) {
        int v = lv_slider_get_value(s); lv_label_set_text(text, (name + "  " + std::to_string(v) + "%").c_str()); changed(v, false);
    });
    callback(s, LV_EVENT_RELEASED, [s, changed](lv_event_t *) { changed(lv_slider_get_value(s), true); });
}
void toggle(const std::string &name, bool initial, std::function<void(bool)> changed) {
    auto row = horizontal(body, 50);
    auto l = label(row, name); lv_obj_set_width(l, 0); lv_obj_set_flex_grow(l, 1); lv_obj_set_style_pad_top(l, 12, 0);
    auto sw = lv_switch_create(row); lv_obj_set_size(sw, 56, 30); lv_obj_set_style_margin_top(sw, 10, 0);
    if (initial) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, lv_color_hex(ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    callback(sw, LV_EVENT_VALUE_CHANGED, [sw, changed](lv_event_t *) { changed(lv_obj_has_state(sw, LV_STATE_CHECKED)); });
}
void settings_row(lv_obj_t *group, const char *icon, const std::string &name, const std::string &detail, Page page) {
    auto row = lv_obj_create(group);
    lv_obj_set_width(row, LV_PCT(100)); lv_obj_set_height(row, 58);
    lv_obj_set_style_bg_color(row, lv_color_hex(HIGH), 0);
    lv_obj_set_style_border_width(row, 0, 0); lv_obj_set_style_radius(row, 16, 0);
    lv_obj_set_style_pad_all(row, 0, 0); lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    auto icon_bg = lv_obj_create(row); lv_obj_set_pos(icon_bg, 8, 9); lv_obj_set_size(icon_bg, 40, 40);
    lv_obj_set_style_bg_color(icon_bg, lv_color_hex(SURFACE), 0); lv_obj_set_style_border_width(icon_bg, 0, 0);
    lv_obj_set_style_radius(icon_bg, 14, 0); lv_obj_remove_flag(icon_bg, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(icon_bg, LV_OBJ_FLAG_CLICKABLE);
    auto icon_label = label(icon_bg, icon, ACCENT); lv_obj_set_width(icon_label, LV_SIZE_CONTENT); lv_obj_center(icon_label);
    auto heading = label(row, name, WHITE); lv_obj_set_pos(heading, 60, 7); lv_obj_set_size(heading, 245, 24);
    lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
    auto sub = label(row, detail, MUTED); lv_obj_set_pos(sub, 60, 31); lv_obj_set_size(sub, 250, 20);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT); lv_obj_set_style_text_font(sub, ui_font(14), 0);
    auto arrow = label(row, LV_SYMBOL_RIGHT, MUTED); lv_obj_set_width(arrow, LV_SIZE_CONTENT); lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -12, 0);
    callback(row, LV_EVENT_CLICKED, [page](lv_event_t *) { go(page); });
}
void settings_page() {
    title("设置", "偏好与收藏自动保存到 NVS");
    auto playback = box(body);
    label(playback, "播放与录音", MUTED);
    settings_row(playback, LV_SYMBOL_VOLUME_MAX, "声音", "音量 · 板载扬声器", Page::Sound);
    settings_row(playback, LV_SYMBOL_BLUETOOTH, "蓝牙 / 输出", "ESP32-S3 不支持经典蓝牙 A2DP", Page::Bluetooth);
    settings_row(playback, LV_SYMBOL_AUDIO, "录音", "噪声门与录音文件夹", Page::RecordSettings);
    auto device = box(body);
    label(device, "设备", MUTED);
    settings_row(device, LV_SYMBOL_EYE_OPEN, "显示", "亮度 · 字体大小 · 省电", Page::Display);
    settings_row(device, LV_SYMBOL_SD_CARD, "SD 卡", "容量 · 挂载 · 文件浏览", Page::SD);
    settings_row(device, LV_SYMBOL_SETTINGS, "系统", "时间 · 电池 · 安全关机", Page::System);
}
std::string battery_runtime() {
    if (battery < 0) return "未检测到电池";
    if (charging) return "充电中，暂不估算续航";
    int64_t elapsed = esp_timer_get_time() - baseline_at;
    int drop = baseline_battery - battery;
    if (baseline_battery < 0 || drop < 3 || elapsed < 600000000) return "续航估算中（需至少 10 分钟放电样本）";
    double minutes = elapsed / 60000000.0 / drop * battery;
    return "估算剩余约 " + std::to_string(static_cast<unsigned>(minutes)) + " 分钟（非保证值）";
}
void system_page() {
    title("系统", std::string("esp-touch-mp3 v") + VERSION);
    button(body, "设置日期 / 时间", [] {
        time_t now = time(nullptr); tm t{}; localtime_r(&now, &t); char b[32];
        strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &t);
        prompt("日期时间 YYYY-MM-DD HH:MM:SS", clock_valid() ? b : "2026-12-20 12:00:00", [](std::string s) {
            toast(set_datetime(s) ? "日期时间已写入 RTC" : "日期时间无效或 RTC 写入失败"); redraw = true;
        }, 19);
    });
    toggle("省电：闲置 30 秒降低亮度", storage.settings.power_save, [](bool v) { storage.settings.power_save = v; saved(); });
    label(body, battery_runtime(), MUTED);
    label(body, "RTC：PCF85063 · 时区 UTC+8\nESP32-S3 N32R8 / 32MB Flash / 8MB PSRAM\nESP-IDF 5.5.5 · LVGL 9.5", MUTED);
    button(body, "停止音频", [] { command(audio.stop()); });
    button(body, "安全关机", [] {
        confirm("保存并停止音频后关机？", [] { command(audio.sleep(1)); });
    });
}
struct NavItem { Page page; const char *icon; const char *text; const char *path; };
constexpr NavItem NAV_ITEMS[] = {
    {Page::Home, LV_SYMBOL_PLAY, "音乐", ""},
    {Page::Recorder, LV_SYMBOL_AUDIO, "录音", ""},
    {Page::Files, LV_SYMBOL_DIRECTORY, "文件", SD_ROOT},
    {Page::Settings, LV_SYMBOL_SETTINGS, "设置", ""},
};
Page root_page_for(Page page) {
    switch (page) {
    case Page::Recorder: case Page::RecordSettings: return Page::Recorder;
    case Page::Files: case Page::File: return Page::Files;
    case Page::Settings: case Page::Sound: case Page::Display: case Page::SD:
    case Page::System: case Page::Bluetooth: return Page::Settings;
    default: return Page::Home;
    }
}
void select_root(Page page, const std::string &path = "") {
    history.clear(); history.push_back({page, path});
    ime_hide(); redraw = true;
}
void update_nav_bar();
void build_nav_bar() {
    if (nav_bar) lv_obj_delete(nav_bar);
    for (size_t i = 0; i < 4; ++i) nav_pills[i] = nav_icons[i] = nav_texts[i] = nullptr;
    nav_bar = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(nav_bar, 0, 430); lv_obj_set_size(nav_bar, 410, 72);
    lv_obj_set_style_bg_color(nav_bar, lv_color_hex(SURFACE), 0);
    lv_obj_set_style_bg_opa(nav_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(nav_bar, 1, 0);
    lv_obj_set_style_border_color(nav_bar, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_border_side(nav_bar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_radius(nav_bar, 0, 0); lv_obj_set_style_pad_all(nav_bar, 2, 0);
    lv_obj_set_style_pad_column(nav_bar, 0, 0);
    lv_obj_set_flex_flow(nav_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav_bar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(nav_bar, LV_OBJ_FLAG_SCROLLABLE);
    for (size_t i = 0; i < 4; ++i) {
        const auto &item = NAV_ITEMS[i];
        bool active = item.page == root_page_for(history.back().page);
        auto b = lv_button_create(nav_bar);
        lv_obj_set_size(b, 98, 64);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_style_radius(b, 0, 0);
        auto pill = lv_obj_create(b); lv_obj_set_size(pill, 54, 26); lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, 4);
        lv_obj_set_style_radius(pill, 18, 0);
        lv_obj_set_style_bg_color(pill, lv_color_hex(active ? ACCENT : SURFACE), 0);
        lv_obj_set_style_bg_opa(pill, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(pill, 0, 0); lv_obj_remove_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(pill, LV_OBJ_FLAG_CLICKABLE);
        auto icon = lv_label_create(pill); lv_label_set_text(icon, item.icon);
        lv_obj_set_style_text_font(icon, ui_font(16), 0);
        lv_obj_set_style_text_color(icon, lv_color_hex(active ? ON_ACCENT : MUTED), 0);
        lv_obj_center(icon);
        auto text = lv_label_create(b); lv_label_set_text(text, item.text);
        lv_obj_set_style_text_font(text, ui_font(14), 0);
        lv_obj_set_style_text_color(text, lv_color_hex(active ? ACCENT : MUTED), 0);
        lv_obj_align(text, LV_ALIGN_BOTTOM_MID, 0, -3);
        nav_pills[i] = pill; nav_icons[i] = icon; nav_texts[i] = text;
        callback(b, LV_EVENT_CLICKED, [item](lv_event_t *) { select_root(item.page, item.path); });
    }
    update_nav_bar();
}
void update_nav_bar() {
    if (!nav_bar) return;
    Page selected = root_page_for(history.back().page);
    for (size_t i = 0; i < 4; ++i) {
        bool active = NAV_ITEMS[i].page == selected;
        lv_obj_set_style_bg_color(nav_pills[i], lv_color_hex(active ? ACCENT : SURFACE), 0);
        lv_obj_set_style_bg_opa(nav_pills[i], active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(nav_icons[i], lv_color_hex(active ? ON_ACCENT : MUTED), 0);
        lv_obj_set_style_text_color(nav_texts[i], lv_color_hex(active ? ACCENT : MUTED), 0);
    }
}
void render() {
    ime_hide(); lv_obj_clean(body);
    player_state = position_label = lyric_label = record_label = song_rows = nullptr;
    if (history.size() > 1) lv_obj_remove_flag(back_button, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(back_button, LV_OBJ_FLAG_HIDDEN);
    bool root = history.size() == 1;
    if (root) lv_obj_remove_flag(nav_bar, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(nav_bar, LV_OBJ_FLAG_HIDDEN);
    update_nav_bar();
    lv_obj_set_height(body, root ? 330 : 396);
    lv_obj_set_style_text_font(body, ui_font(storage.settings.font_size), 0);
    auto route = history.back();
    switch (route.page) {
    case Page::Home: {
        title("随身听", "本地音乐 · 离线也能听");
        auto card = box(body, 154);
        auto current = horizontal(card, 58);
        auto art = lv_obj_create(current); lv_obj_set_size(art, 54, 54);
        lv_obj_set_style_radius(art, 16, 0); lv_obj_set_style_bg_color(art, lv_color_hex(HIGH), 0);
        lv_obj_set_style_border_width(art, 0, 0); lv_obj_remove_flag(art, LV_OBJ_FLAG_SCROLLABLE);
        auto art_icon = label(art, LV_SYMBOL_AUDIO, ACCENT); lv_obj_set_width(art_icon, LV_SIZE_CONTENT); lv_obj_center(art_icon);
        auto detail = lv_obj_create(current); lv_obj_remove_style_all(detail);
        lv_obj_set_width(detail, 0); lv_obj_set_flex_grow(detail, 1); lv_obj_set_height(detail, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(detail, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_left(detail, 12, 0);
        auto name = label(detail, player_path.empty() ? "从本地音乐开始" : without_extension(filename(player_path)), WHITE);
        lv_obj_set_height(name, 25); lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        label(detail, storage.mounted ? std::to_string(library.size()) + " 首歌曲" : "请插入 FAT32 SD 卡", MUTED);
        auto action = horizontal(card, 40);
        mini(action, status.state == AudioState::Playing ? "暂停" : "继续播放", [] {
            auto s = audio.status();
            if (s.state == AudioState::Playing || s.state == AudioState::Paused) command(audio.toggle_pause());
            else if (!player_path.empty()) play_track(player_path);
            else go(Page::Songs);
        }, true);
        mini(action, "全部歌曲", [] { list_page = 0; go(Page::Songs); });
        auto actions = horizontal(body, 48);
        mini(actions, LV_SYMBOL_REFRESH " 扫描", scan);
        mini(actions, LV_SYMBOL_OK " 收藏", [] { list_page = 0; go(Page::Favorites); });
        auto links = horizontal(body, 44);
        mini(links, "播放器", [] { go(Page::Player); });
        mini(links, "睡眠定时", [] { go(Page::Timer); });
        break;
    }
    case Page::Music:
        title("音乐", "从 /Music/ 中发现你的收藏");
        button(body, LV_SYMBOL_PLAY "  继续播放", [] { go(Page::Player); }, true);
        button(body, LV_SYMBOL_LIST "  全部歌曲 / 搜索", [] { list_page = 0; go(Page::Songs); });
        button(body, LV_SYMBOL_OK "  我的收藏", [] { list_page = 0; go(Page::Favorites); });
        button(body, LV_SYMBOL_REFRESH "  扫描歌曲", scan);
        button(body, "睡眠定时", [] { go(Page::Timer); });
        label(body, "支持 MP3、M4A（AAC）、WAV\n歌词：同名 .lrc · 封面：同名 .jpg/.png 或 cover.jpg/.png", MUTED); break;
    case Page::Songs: song_list(false); break;
    case Page::Favorites: song_list(true); break;
    case Page::Player: player(); break;
    case Page::Lyrics:
        title("歌词", player_path.empty() ? "尚未选择歌曲" : without_extension(filename(player_path)));
        lyric_label = label(body, lyrics.empty() ? "没有找到歌词\n请放置同名 UTF-8 .lrc 文件" : lyric_at(lyrics, status.position_ms), ACCENT);
        lv_obj_set_style_text_align(lyric_label, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_style_pad_ver(lyric_label, 35, 0);
        for (size_t i = 0; i < std::min<size_t>(lyrics.size(), 160); ++i) label(body, lyrics[i].text, MUTED);
        break;
    case Page::Timer: timer_page(); break;
    case Page::Recorder: recorder(); break;
    case Page::Files: file_browser(route.path.empty() ? SD_ROOT : route.path); break;
    case Page::File: file_details(route.path); break;
    case Page::Settings: settings_page(); break;
    case Page::Sound:
        title("声音", "输出：板载 ES8311 + 扬声器");
        slider("音量", storage.settings.volume, 0, 100, [](int v, bool commit) { storage.settings.volume = v; command(audio.volume(v)); if (commit) saved(); });
        label(body, "音量范围 0–100%，拖动连续调节。建议先用低音量试听。", MUTED); break;
    case Page::Display:
        title("显示");
        slider("亮度", storage.settings.brightness, 1, 100, [](int v, bool commit) { storage.settings.brightness = v; dimmed = false; (void)bsp_display_brightness_set(v); if (commit) saved(); });
        button(body, "字体大小：" + std::to_string(storage.settings.font_size) + " px", [] { storage.settings.font_size = storage.settings.font_size == 14 ? 16 : 14; saved(); redraw = true; });
        label(body, "中文字体覆盖常用简体字与应用文字；生僻字可能显示占位符。", MUTED); break;
    case Page::RecordSettings:
        title("录音设置");
        toggle("轻量降噪（噪声门）", storage.settings.noise_gate, [](bool v) { storage.settings.noise_gate = v; saved(); });
        label(body, "当前为双麦混音 + 噪声门，不是 AI 降噪。设置对下一次录音生效。", MUTED);
        button(body, "存储目录：" + storage.settings.record_dir.substr(7), [] {
            if (busy_files()) { toast("请先停止音频和计划"); return; }
            prompt("SD 根目录下的路径，以 / 开头", storage.settings.record_dir.substr(7), [](std::string value) {
                auto path = std::string(SD_ROOT) + value;
                if (busy_files() || value.empty() || value[0] != '/' || !safe_path(path) || !storage.mkdirs(path)) { toast("目录无效或无法创建"); return; }
                storage.settings.record_dir = path; saved(); redraw = true;
            }, 160);
        }); break;
    case Page::SD:
        title("SD 卡", storage.mounted ? "FAT32 · 已挂载（不支持热插拔）" : "未挂载，请插卡后重试");
        label(body, storage.capacity());
        button(body, "挂载 / 重新扫描", [] {
            if (storage.mount()) { ime_load_dictionary(); scan(); redraw = true; } else toast("挂载失败，请使用 FAT32 并检查插卡");
        });
        button(body, "浏览 SD 卡", [] { go(Page::Files, SD_ROOT); });
        label(body, "为保护文件，不提供格式化按钮。\n请停止播放和录音并关机后再取出 SD 卡。", MUTED); break;
    case Page::System: system_page(); break;
    case Page::Bluetooth:
        title("蓝牙 / 音频输出");
        label(body, "ESP32-S3 仅支持 BLE，不支持经典蓝牙 A2DP。", ACCENT);
        label(body, "因此无法直接连接常见蓝牙耳机，也不提供无效的配对、扫描和延时断开开关。\n\n当前使用板载扬声器。若需要耳机输出，必须增加外置蓝牙音频发射模块或更换硬件。", MUTED); break;
    }
    lv_obj_scroll_to_y(body, 0, LV_ANIM_OFF);
    redraw = false;
}
void tick(lv_timer_t *) {
    status = audio.status();
    if (status.finished != seen_finished) { seen_finished = status.finished; if (!player_path.empty() && player_path.rfind(std::string(MUSIC_ROOT) + "/", 0) == 0) next_track(false); }
    if (status.revision != seen_revision) { seen_revision = status.revision; if (!status.notice.empty()) toast(status.notice); }
    if (status.sleep_expired && !shutdown_requested) {
        shutdown_requested = true; (void)bsp_display_backlight_off();
        if (!board_shutdown()) { toast("PMU 关机失败，音频已停止"); (void)bsp_display_brightness_set(storage.settings.brightness); }
    }
    if (!status.sleep_expired) shutdown_requested = false;
    std::string notice;
    if (storage.take_scan(library, notice)) {
        toast(notice + " · " + std::to_string(library.size()) + " 首");
        if (history.back().page == Page::Songs || history.back().page == Page::Favorites || history.back().page == Page::Home) redraw = true;
    }
    uint32_t now = lv_tick_get();
    if (now - last_battery >= 5000 || last_battery == 0) {
        battery = battery_percent(); charging = battery_charging(); last_battery = now;
        if (baseline_battery < 0 || charging || battery > baseline_battery) { baseline_battery = battery; baseline_at = esp_timer_get_time(); }
        lv_obj_set_width(battery_fill, battery < 0 ? 0 : 43*battery/100);
        lv_obj_set_style_bg_color(battery_fill, lv_color_hex(battery >= 0 && battery < 20 ? DANGER : ACCENT), 0);
        lv_label_set_text(battery_text, battery < 0 ? "--" : std::to_string(battery).c_str());
    }
    char timebuf[16] = "--:--";
    if (clock_valid()) { time_t stamp = time(nullptr); tm t{}; localtime_r(&stamp, &t); strftime(timebuf, sizeof(timebuf), "%H:%M", &t); }
    lv_label_set_text(clock_label, timebuf);
    uint32_t music_position = status.path == player_path ? status.position_ms : 0;
    if (position_label) lv_label_set_text(position_label, (duration(music_position) + (status.state == AudioState::Paused ? " · 已暂停" : "")).c_str());
    if (player_state) lv_label_set_text(player_state, status.state == AudioState::Playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    if (lyric_label && !lyrics.empty()) lv_label_set_text(lyric_label, lyric_at(lyrics, music_position).c_str());
    if (record_label) {
        std::string text = status.state == AudioState::Recording ? "正在录音  " + duration(status.position_ms) : status.countdown ? "距离开始  " + duration(status.countdown*1000) : "准备录音";
        lv_label_set_text(record_label, text.c_str());
    }
    if (toast_until && static_cast<int32_t>(now - toast_until) >= 0) { lv_obj_add_flag(toast_obj, LV_OBJ_FLAG_HIDDEN); toast_until = 0; }
    bool should_dim = storage.settings.power_save && lv_display_get_inactive_time(nullptr) >= 30000;
    if (should_dim != dimmed && !status.sleep_expired) {
        dimmed = should_dim; (void)bsp_display_brightness_set(dimmed ? std::min(8, storage.settings.brightness) : storage.settings.brightness);
    }
    if (redraw && !modal) render();
}
}
void ui_start() {
    auto screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(BG), 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_font(screen, ui_font(), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    back_button = button(screen, LV_SYMBOL_LEFT, back);
    lv_obj_set_pos(back_button, 12, 43); lv_obj_set_size(back_button, 46, 42);
    lv_obj_set_style_bg_opa(back_button, LV_OPA_TRANSP, 0);
    clock_label = lv_label_create(screen); lv_label_set_text(clock_label, "--:--"); lv_obj_align(clock_label, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_text_font(clock_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(clock_label, lv_color_hex(WHITE), 0);
    auto battery_obj = lv_obj_create(screen); lv_obj_set_pos(battery_obj, 329, 8); lv_obj_set_size(battery_obj, 49, 24);
    lv_obj_set_style_pad_all(battery_obj, 0, 0); lv_obj_set_style_radius(battery_obj, 5, 0);
    lv_obj_set_style_border_width(battery_obj, 1, 0); lv_obj_set_style_border_color(battery_obj, lv_color_hex(0xADADB8), 0);
    lv_obj_set_style_bg_opa(battery_obj, LV_OPA_TRANSP, 0); lv_obj_remove_flag(battery_obj, LV_OBJ_FLAG_SCROLLABLE);
    battery_fill = lv_obj_create(battery_obj); lv_obj_set_pos(battery_fill, 2, 2); lv_obj_set_size(battery_fill, 0, 18);
    lv_obj_set_style_border_width(battery_fill, 0, 0); lv_obj_set_style_radius(battery_fill, 3, 0);
    battery_text = lv_label_create(battery_obj); lv_label_set_text(battery_text, "--"); lv_obj_center(battery_text);
    lv_obj_set_style_text_font(battery_text, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(battery_text, lv_color_hex(WHITE), 0);
    auto tip = lv_obj_create(screen); lv_obj_set_pos(tip, 379, 15); lv_obj_set_size(tip, 3, 9); lv_obj_set_style_border_width(tip, 0, 0); lv_obj_set_style_radius(tip, 1, 0);
    appbar_title = lv_label_create(screen); lv_label_set_text(appbar_title, "随身听");
    lv_obj_set_style_text_font(appbar_title, ui_font(16), 0);
    lv_obj_set_style_text_color(appbar_title, lv_color_hex(WHITE), 0);
    lv_obj_set_pos(appbar_title, 68, 47); lv_obj_set_size(appbar_title, 320, 34);
    lv_label_set_long_mode(appbar_title, LV_LABEL_LONG_DOT);
    auto divider = lv_obj_create(screen); lv_obj_set_pos(divider, 16, 88); lv_obj_set_size(divider, 378, 1);
    lv_obj_set_style_bg_color(divider, lv_color_hex(OUTLINE), 0); lv_obj_set_style_border_width(divider, 0, 0);
    lv_obj_remove_flag(divider, LV_OBJ_FLAG_SCROLLABLE);
    body = lv_obj_create(screen); lv_obj_remove_style_all(body); lv_obj_set_pos(body, 16, 94); lv_obj_set_size(body, 378, 330);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(body, 8, 0); lv_obj_set_style_pad_bottom(body, 12, 0);
    lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);
    build_nav_bar();
    toast_obj = lv_obj_create(lv_layer_top()); lv_obj_set_size(toast_obj, 370, LV_SIZE_CONTENT); lv_obj_align(toast_obj, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_set_style_bg_color(toast_obj, lv_color_hex(HIGH), 0); lv_obj_set_style_bg_opa(toast_obj, LV_OPA_90, 0);
    lv_obj_set_style_border_width(toast_obj, 0, 0); lv_obj_set_style_radius(toast_obj, 12, 0);
    lv_obj_set_style_text_font(toast_obj, ui_font(), 0);
    toast_text = label(toast_obj, ""); lv_obj_add_flag(toast_obj, LV_OBJ_FLAG_HIDDEN);
    ime_init(); ime_load_dictionary(); render(); lv_timer_create(tick, 250, nullptr);
}
}
