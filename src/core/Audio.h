#pragma once
// 音樂與音效。檔案放在 assets/audio/<名稱>.ogg 或 .wav，
// 找不到檔案時安靜略過（還沒做音樂時遊戲也能跑）。
#include "core/Resources.h"

#include <map>
#include <string>

class Audio {
public:
    bool init();
    void playMusic(const std::string& name);   // 同一首正在播就不重來
    void stopMusic();
    void pauseMusic(bool paused);
    void playSfx(const std::string& name, float gain = 1.0f);
    void setVolume(float v);              // 主音量（整個 mixer）
    float volume() const { return volume_; }
    void setMusicVolume(float v);         // 只有音樂
    float musicVolume() const { return musicVol_; }
    void setSfxVolume(float v);           // 只有音效
    float sfxVolume() const { return sfxVol_; }

private:
    ALLEGRO_SAMPLE* sample(const std::string& name);

    bool ok_ = false;
    std::string musicName_;
    StreamPtr music_;
    std::map<std::string, SamplePtr> samples_;
    std::map<std::string, double> lastPlay_;   // 同一個音效太密集時略過
    float volume_ = 0.8f;
    float musicVol_ = 0.8f;
    float sfxVol_ = 1.0f;
};
