#include "core.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
#include <limits>
using namespace mp3;
static uint32_t calls = 0;
static uint32_t rng() { return calls++ ? 7 : 0; }
int main() {
    assert(safe_path("/sdcard"));
    assert(safe_path("/sdcard/Music/中文 名字.mp3"));
    for (const char *path : {"/sdcard2/file", "/sdcard/../a", "/sdcard//a", "/sdcard/a/./b", "/sdcard/a/", "/sdcard/a\\b", "/etc/a"}) assert(!safe_path(path));
    assert(!safe_path(std::string("/sdcard/") + std::string(512, 'a')));
    for (const char *name : {"", ".", "..", "a/b", "bad?", "a.", "a "}) assert(!valid_name(name));
    assert(valid_name("新录音 01.wav"));
    assert(parent_path("/sdcard/Music/a.mp3") == "/sdcard/Music");
    assert(parent_path("/sdcard") == "/sdcard");
    assert(music_file("A.MP3") && music_file("b.M4a") && music_file("c.wav"));
    assert(!music_file("mp3") && !music_file("song.mp3.txt"));
    assert(filename("/sdcard/a/b.mp3") == "b.mp3");
    assert(without_extension("/sdcard/a.b/c.mp3") == "/sdcard/a.b/c");
    assert(without_extension("track.mp3") == "track");
    assert(without_extension("/sdcard/a.b/c") == "/sdcard/a.b/c");
    assert(t9("ZhongGuo") == "94664486");
    auto l = parse_lrc("[ti:歌名]\n[offset:-100]\n[00:02.50][00:04.000]第二行\r\n[00:00.05]开头\n[00:01.005]第一行\n[00:61.0]bad\n");
    assert(l.size() == 4 && l[0].ms == 0 && l[1].ms == 905 && l[2].ms == 2400 && l[3].ms == 3900);
    assert(lyric_at(l, 905) == "第一行");
    assert(lyric_at(l, 5000) == "第二行");
    assert(lyric_at({}, 500).empty());
    assert(parse_lrc("[00:nan]bad\n[00:02junk]bad\n[-1:01]bad\n[00:1.2.3]bad\n").empty());
    auto delayed = parse_lrc("[00:10.00]later");
    assert(lyric_at(delayed, 500).empty());
    calls = 0; assert(uniform_index(3, rng) == 1 && calls == 2);
    assert(uniform_index(0, rng) == 0 && uniform_index(1, rng) == 0);
    auto wav = wav_header(48000);
    assert(wav.size() == 44 && !std::memcmp(wav.data(), "RIFF", 4));
    assert(!std::memcmp(wav.data()+8, "WAVEfmt ", 8));
    assert(wav[22] == 1 && wav[34] == 16);
    assert((wav[40] | (wav[41] << 8)) == 48000);
    assert((wav[24] | (wav[25] << 8)) == 24000);
    std::vector<uint8_t> png{137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R',0,0,1,0,0,0,1,0,8,2,0,0,0};
    assert(supported_cover_header(png));
    png[16] = 127; assert(!supported_cover_header(png));
    std::vector<uint8_t> jpeg{0xff,0xd8,0xff,0xc0,0,8,8,1,0,1,0,3};
    assert(supported_cover_header(jpeg));
    jpeg[3] = 0xc2; assert(!supported_cover_header(jpeg));
    jpeg.resize(5); assert(!supported_cover_header(jpeg));
    assert(!supported_cover_header({}));
    std::cout << "Core tests passed\n";
}
