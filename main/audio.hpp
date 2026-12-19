#pragma once
#include "core.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <atomic>
#include <mutex>

namespace mp3 {
enum class AudioState { Idle, Playing, Paused, Recording };
struct AudioStatus {
    AudioState state = AudioState::Idle;
    std::string path;
    std::string notice;
    uint32_t position_ms = 0;
    uint32_t finished = 0;
    uint32_t revision = 0;
    uint32_t countdown = 0;
    uint32_t sleep_left = 0;
    bool sleep_expired = false;
    bool ready = false;
    bool pending = false;
};
// A single worker owns all codec, decoder and open-file state. UI never waits
// for I2S, changes its clock, or closes a FILE owned by the worker.
class Audio {
public:
    bool init(int volume);
    bool play(const std::string &path);
    bool stop();
    bool toggle_pause();
    bool volume(int value);
    bool record(const std::string &path, uint32_t delay_s, uint32_t duration_s, bool gate);
    bool sleep(uint32_t seconds);
    AudioStatus status();
private:
    enum class Op { Play, Stop, Pause, Record, Sleep };
    struct Command {
        Op op;
        char path[MAX_PATH_BYTES]{};
        uint32_t a = 0, b = 0;
        bool flag = false;
    };
    QueueHandle_t queue_ = nullptr;
    std::mutex mutex_;
    AudioStatus status_;
    int initial_volume_ = 45;
    std::atomic<unsigned> pending_{0};
    std::atomic<int> requested_volume_{45};
    bool send(Command c);
    static void run(void *arg);
};
extern Audio audio;
}
