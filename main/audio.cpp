#include "audio.hpp"
#include "bsp_board_extra.h"
#include "esp_audio_dec_default.h"
#include "esp_audio_simple_dec.h"
#include "esp_audio_simple_dec_default.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace mp3 {
Audio audio;
static int64_t now_us() { return esp_timer_get_time(); }
namespace {
class Engine {
public:
    AudioStatus s;
    FILE *file = nullptr;
    esp_audio_simple_dec_handle_t decoder = nullptr;
    esp_audio_simple_dec_raw_t raw{};
    std::vector<uint8_t> input = std::vector<uint8_t>(4096);
    std::vector<uint8_t> output = std::vector<uint8_t>(16384);
    esp_audio_simple_dec_info_t info{};
    int volume = 45;
    uint64_t samples = 0, recorded = 0;
    uint32_t header_at = 0, stalls = 0;
    bool eof = false, configured = false, gate = false;
    int64_t record_start = 0, record_end = 0, shutdown_at = 0;
    uint32_t record_duration = 0;
    std::string scheduled_path;

    void message(const std::string &text) { s.notice = text; ++s.revision; }
    void checkpoint() {
        if (!file) return;
        long pos = ftell(file);
        auto h = wav_header(static_cast<uint32_t>(recorded));
        if (pos < 0 || fseek(file, 0, SEEK_SET) || fwrite(h.data(), 1, h.size(), file) != h.size() || fseek(file, pos, SEEK_SET)) {
            message("录音头写入失败，请检查 SD 卡");
        }
        fflush(file);
        fsync(fileno(file));
    }
    void close(bool cancel_timer = false) {
        if (decoder) { esp_audio_simple_dec_close(decoder); decoder = nullptr; }
        bool was_recording = s.state == AudioState::Recording;
        if (file) {
            if (was_recording) checkpoint();
            fclose(file); file = nullptr;
            if (was_recording) {
                auto temp = s.path + ".part";
                if (::rename(temp.c_str(), s.path.c_str())) message("录音保存在 .part 文件中，请检查 SD 卡");
                else message("录音已保存");
            }
        }
        (void)bsp_extra_codec_dev_stop();
        s.state = AudioState::Idle;
        raw = {}; configured = eof = false; stalls = 0;
        if (cancel_timer) { record_start = 0; scheduled_path.clear(); s.countdown = 0; }
    }
    void play(const std::string &path) {
        if (s.state == AudioState::Recording) { message("请先停止录音"); return; }
        close(); s.path = path; s.position_ms = 0; samples = 0; info = {};
        file = fopen(path.c_str(), "rb");
        if (!file) { message("无法打开音乐文件"); return; }
        esp_audio_simple_dec_cfg_t cfg{};
        auto ext = ascii_lower(path.substr(path.find_last_of('.') + 1));
        cfg.dec_type = ext == "m4a" ? ESP_AUDIO_SIMPLE_DEC_TYPE_M4A : ext == "wav" ? ESP_AUDIO_SIMPLE_DEC_TYPE_WAV : ESP_AUDIO_SIMPLE_DEC_TYPE_MP3;
        esp_m4a_dec_cfg_t m4a{}; m4a.aac_plus_enable = true;
        if (ext == "m4a") { cfg.dec_cfg = &m4a; cfg.cfg_size = sizeof(m4a); }
        if (esp_audio_simple_dec_open(&cfg, &decoder) != ESP_AUDIO_ERR_OK) { close(); message("解码器初始化失败"); return; }
        s.state = AudioState::Playing; message("正在播放");
    }
    void playback_step() {
        if (!raw.len && !eof) {
            size_t n = fread(input.data(), 1, input.size(), file);
            if (ferror(file)) { close(); message("SD 卡读取失败"); return; }
            eof = n < input.size();
            raw = {}; raw.buffer = input.data(); raw.len = n; raw.eos = eof;
        }
        raw.consumed = 0;
        esp_audio_simple_dec_out_t out{};
        out.buffer = output.data(); out.len = output.size();
        auto err = esp_audio_simple_dec_process(decoder, &raw, &out);
        if (err == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
            if (out.needed_size <= output.size() || out.needed_size > 131072) { close(); message("音频帧超出内存限制"); return; }
            output.resize(out.needed_size); return;
        }
        if (err != ESP_AUDIO_ERR_OK || raw.consumed > raw.len) {
            // Some parsers report data-not-enough at the final empty flush.
            if (eof && !raw.len && samples) { close(false); ++s.finished; }
            else { close(); message("解码失败：文件损坏或编码不支持"); }
            return;
        }
        raw.len -= raw.consumed; raw.buffer += raw.consumed;
        if (out.decoded_size) {
            if (!configured) {
                if (esp_audio_simple_dec_get_info(decoder, &info) != ESP_AUDIO_ERR_OK || info.bits_per_sample != 16 || info.channel < 1 || info.channel > 2 || info.sample_rate < 8000 || info.sample_rate > 96000) {
                    close(); message("仅支持 8–96kHz、16-bit 单/双声道音频"); return;
                }
                if (bsp_extra_codec_set_fs(info.sample_rate, info.bits_per_sample, static_cast<i2s_slot_mode_t>(info.channel)) != ESP_OK) {
                    close(); message("音频硬件配置失败"); return;
                }
                (void)bsp_extra_codec_volume_set(volume, nullptr); configured = true;
            }
            if (bsp_extra_i2s_write(out.buffer, out.decoded_size, nullptr, 500) != ESP_OK) { close(); message("音频输出失败"); return; }
            samples += out.decoded_size / (info.channel * 2);
            s.position_ms = samples * 1000 / info.sample_rate;
        }
        if (raw.consumed) stalls = 0;
        else if (!out.decoded_size && eof && !raw.len) {
            bool had_pcm = samples != 0;
            close(false);
            if (had_pcm) ++s.finished; else message("文件没有可播放的音频");
        } else if (++stalls > 64) { close(); message("解码器无进展，已停止"); return; }
    }
    void start_record() {
        std::string path = scheduled_path;
        close(false); s.path = path; s.position_ms = 0; s.countdown = 0; record_start = 0;
        struct stat st{};
        auto temp = path + ".part";
        if (stat(path.c_str(), &st) == 0 || stat(temp.c_str(), &st) == 0) { message("录音名称已存在，未覆盖"); return; }
        if (bsp_extra_codec_set_voice_fs(24000, 16, 4, BSP_EXTRA_ES7210_TDM_ALL_SLOTS_MASK, BSP_EXTRA_ES7210_PHYSICAL_FRONT_MIC_MASK) != ESP_OK) {
            message("麦克风初始化失败"); return;
        }
        // Disable the amplifier during recording; the reference TDM slot is not saved.
        (void)bsp_extra_codec_mute_set(true);
        file = fopen(temp.c_str(), "wb");
        if (!file) { close(); message("无法创建录音文件"); return; }
        recorded = 0; header_at = 0;
        auto h = wav_header(0);
        if (fwrite(h.data(), 1, h.size(), file) != h.size()) { fclose(file); file = nullptr; close(); message("SD 卡写入失败"); return; }
        s.state = AudioState::Recording;
        record_end = record_duration ? now_us() + record_duration * 1000000LL : 0;
        message("正在录音");
    }
    void record_step() {
        // ES7210 serial order: MIC1, echo-reference, MIC2, unused MIC4.
        size_t n = 0;
        if (bsp_extra_i2s_read(input.data(), 4096, &n, 500) != ESP_OK || n % 8) { close(); message("麦克风读取失败"); return; }
        auto src = reinterpret_cast<const int16_t *>(input.data());
        auto dst = reinterpret_cast<int16_t *>(output.data());
        size_t frames = n / 8;
        for (size_t i = 0; i < frames; ++i) {
            int value = (static_cast<int>(src[i*4]) + src[i*4+2]) / 2;
            dst[i] = gate && std::abs(value) < 220 ? 0 : value;
        }
        size_t bytes = frames * 2;
        if (fwrite(output.data(), 1, bytes, file) != bytes) { close(); message("录音写入失败：SD 卡可能已满"); return; }
        recorded += bytes; s.position_ms = recorded * 1000 / 48000;
        if (s.position_ms - header_at >= 5000) { checkpoint(); header_at = s.position_ms; }
        if ((record_end && now_us() >= record_end) || recorded >= 0xE0000000ULL) close();
    }
};
}
bool Audio::init(int volume) {
    initial_volume_ = volume;
    requested_volume_ = volume;
    queue_ = xQueueCreate(12, sizeof(Command));
    if (!queue_) return false;
    if (xTaskCreate(run, "audio", 12288, this, 5, nullptr) == pdPASS) return true;
    vQueueDelete(queue_); queue_ = nullptr; return false;
}
bool Audio::send(Command c) {
    if (!queue_) return false;
    ++pending_;
    if (xQueueSend(queue_, &c, 0) == pdTRUE) return true;
    --pending_; return false;
}
bool Audio::play(const std::string &path) {
    if (!safe_path(path) || !music_file(path)) return false;
    Command c{Op::Play}; std::snprintf(c.path, sizeof(c.path), "%s", path.c_str()); return send(c);
}
bool Audio::stop() { return send(Command{Op::Stop}); }
bool Audio::toggle_pause() { return send(Command{Op::Pause}); }
bool Audio::volume(int v) {
    if (!queue_) return false;
    // Coalesce high-frequency slider events instead of filling the command
    // queue and potentially dropping its final release value.
    requested_volume_ = std::clamp(v, 0, 100); return true;
}
bool Audio::sleep(uint32_t seconds) { Command c{Op::Sleep}; c.a = std::min<uint32_t>(seconds, 86400); return send(c); }
bool Audio::record(const std::string &path, uint32_t delay_s, uint32_t duration_s, bool gate) {
    if (!safe_path(path) || path.size() + 5 >= MAX_PATH_BYTES || delay_s > 86400 || duration_s > 86400) return false;
    Command c{Op::Record}; std::snprintf(c.path, sizeof(c.path), "%s", path.c_str());
    c.a = delay_s; c.b = duration_s; c.flag = gate; return send(c);
}
AudioStatus Audio::status() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto copy = status_; copy.pending = pending_.load() != 0; return copy;
}
void Audio::run(void *arg) {
    auto self = static_cast<Audio *>(arg);
    Engine e;
    e.volume = self->initial_volume_;
    e.s.ready = bsp_extra_codec_init() == ESP_OK && esp_audio_dec_register_default() == ESP_AUDIO_ERR_OK && esp_audio_simple_dec_register_default() == ESP_AUDIO_ERR_OK;
    if (!e.s.ready) e.message("音频硬件或解码组件初始化失败");
    else { (void)bsp_extra_codec_dev_stop(); e.message("音频已就绪"); }
    while (true) {
        Command c{};
        TickType_t wait = e.s.state == AudioState::Playing || e.s.state == AudioState::Recording ? 0 : pdMS_TO_TICKS(50);
        if (xQueueReceive(self->queue_, &c, wait) == pdTRUE) {
            switch (c.op) {
            case Op::Play: if (e.s.ready) e.play(c.path); break;
            case Op::Stop: e.close(true); e.message("已停止"); break;
            case Op::Pause:
                if (e.s.state == AudioState::Playing) { e.s.state = AudioState::Paused; (void)bsp_extra_codec_mute_set(true); }
                else if (e.s.state == AudioState::Paused) { e.s.state = AudioState::Playing; (void)bsp_extra_codec_mute_set(false); }
                break;
            case Op::Record:
                if (!e.s.ready || e.s.state == AudioState::Recording) { e.message("音频未就绪或正在录音"); break; }
                if (!c.a && e.s.state != AudioState::Idle) { e.message("请先停止当前音频"); break; }
                e.scheduled_path = c.path; e.record_duration = c.b; e.gate = c.flag;
                e.s.countdown = 0;
                e.record_start = now_us() + static_cast<int64_t>(c.a) * 1000000LL; e.message("录音计划已设置"); break;
            case Op::Sleep: e.shutdown_at = c.a ? now_us() + c.a * 1000000LL : 0; e.s.sleep_expired = false; break;
            }
            // Publish before clearing pending_, so file-management callers
            // never observe an idle snapshot after a queued play/record.
            { std::lock_guard<std::mutex> lock(self->mutex_); self->status_ = e.s; }
            --self->pending_;
        }
        int requested_volume = self->requested_volume_.load();
        if (e.volume != requested_volume) {
            e.volume = requested_volume;
            if (e.configured) (void)bsp_extra_codec_volume_set(e.volume, nullptr);
        }
        if (e.shutdown_at && now_us() >= e.shutdown_at) {
            e.close(true); e.shutdown_at = 0; e.s.sleep_expired = true; e.message("定时结束，音频已停止");
        }
        if (e.record_start && now_us() >= e.record_start) {
            if (e.s.state != AudioState::Idle) {
                if (e.s.state == AudioState::Playing || e.s.state == AudioState::Paused) e.close(false);
                else e.record_start = now_us() + 100000;
            } else e.start_record();
        }
        if (!e.record_start && !e.s.countdown && e.s.state != AudioState::Recording && !e.s.scheduled_path.empty()) e.s.scheduled_path.clear();
        e.s.countdown = e.record_start ? std::max<int64_t>(0, (e.record_start - now_us() + 999999) / 1000000) : 0;
        e.s.sleep_left = e.shutdown_at ? std::max<int64_t>(0, (e.shutdown_at - now_us() + 999999) / 1000000) : 0;
        if (e.s.state == AudioState::Playing) e.playback_step();
        else if (e.s.state == AudioState::Recording) e.record_step();
        { std::lock_guard<std::mutex> lock(self->mutex_); self->status_ = e.s; }
        // Yield even for parsers consuming metadata without producing samples.
        vTaskDelay(1);
    }
}
}
