#include "core/Audio.h"

#include <allegro5/allegro_acodec.h>

#include <algorithm>
#include <cstdio>

namespace {
std::string findAudioFile(const std::string& name) {
    for (const char* ext : {".ogg", ".wav"}) {
        std::string path = "assets/audio/" + name + ext;
        if (al_filename_exists(path.c_str())) return path;
    }
    return "";
}
}  // namespace

bool Audio::init() {
    if (!al_install_audio()) {
        std::fprintf(stderr, "[Audio] 無法初始化音效，遊戲會以靜音執行\n");
        return false;
    }
    al_init_acodec_addon();
    if (!al_reserve_samples(16)) {
        std::fprintf(stderr, "[Audio] al_reserve_samples 失敗\n");
        return false;
    }
    ok_ = true;
    setVolume(volume_);
    return true;
}

void Audio::playMusic(const std::string& name) {
    if (!ok_ || name == musicName_) return;
    music_.reset();   // 先釋放舊的串流（解構時會自動 detach）
    musicName_ = name;
    std::string path = findAudioFile(name);
    if (path.empty()) return;
    music_.reset(al_load_audio_stream(path.c_str(), 4, 2048));
    if (!music_) {
        std::fprintf(stderr, "[Audio] 無法讀取音樂 %s\n", path.c_str());
        return;
    }
    al_set_audio_stream_playmode(music_.get(), ALLEGRO_PLAYMODE_LOOP);
    al_set_audio_stream_gain(music_.get(), musicVol_);
    al_attach_audio_stream_to_mixer(music_.get(), al_get_default_mixer());
}

void Audio::stopMusic() {
    music_.reset();
    musicName_.clear();
}

void Audio::pauseMusic(bool paused) {
    if (music_) al_set_audio_stream_playing(music_.get(), !paused);
}

ALLEGRO_SAMPLE* Audio::sample(const std::string& name) {
    auto it = samples_.find(name);
    if (it != samples_.end()) return it->second.get();
    std::string path = findAudioFile(name);
    ALLEGRO_SAMPLE* s = path.empty() ? nullptr : al_load_sample(path.c_str());
    if (!path.empty() && !s) std::fprintf(stderr, "[Audio] 無法讀取音效 %s\n", path.c_str());
    samples_.emplace(name, SamplePtr(s));   // 找不到也記一筆 nullptr，之後不再重讀
    return s;
}

void Audio::playSfx(const std::string& name, float gain) {
    if (!ok_) return;
    double now = al_get_time();
    auto it = lastPlay_.find(name);
    if (it != lastPlay_.end() && now - it->second < 0.05) return;
    lastPlay_[name] = now;
    if (ALLEGRO_SAMPLE* s = sample(name)) {
        al_play_sample(s, gain * sfxVol_, 0.0f, 1.0f, ALLEGRO_PLAYMODE_ONCE, nullptr);
    }
}

void Audio::setMusicVolume(float v) {
    musicVol_ = std::clamp(v, 0.0f, 1.0f);
    if (music_) al_set_audio_stream_gain(music_.get(), musicVol_);
}

void Audio::setSfxVolume(float v) { sfxVol_ = std::clamp(v, 0.0f, 1.0f); }

void Audio::setVolume(float v) {
    volume_ = std::clamp(v, 0.0f, 1.0f);
    if (ok_) al_set_mixer_gain(al_get_default_mixer(), volume_);
}
