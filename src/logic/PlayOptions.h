#pragma once
// 遊玩選項：無敵、遊戲加速（設定頁可以改）、難度（告示板可以改），都存在 settings.txt。
// 只有資料和簡單規則，不依賴 Allegro，所以 make test 測得到。
#include "logic/Difficulty.h"

#include <algorithm>
#include <string>

// 和遊戲規則分開：Level、Game 只來這裡查目前的設定
struct PlayOptions {
    bool god = false;     // 無敵：不會受傷（F6 也能切換）
    int speedStep = 0;    // 加速檔位 0~2（F9 也能切換）
    Difficulty difficulty = Difficulty::Normal;

    static constexpr int kSpeedSteps = 3;

    // 一次 1/60 秒的時間要跑幾次 update（1.5 = 一次跑 1 次、下一次跑 2 次）
    float speed() const {
        static constexpr float kSpeed[kSpeedSteps] = {1.0f, 1.5f, 2.0f};
        return kSpeed[std::clamp(speedStep, 0, kSpeedSteps - 1)];
    }
    std::string speedLabel() const {
        static const char* const kLabel[kSpeedSteps] = {"×1", "×1.5", "×2"};
        return kLabel[std::clamp(speedStep, 0, kSpeedSteps - 1)];
    }
    void cycleSpeed(int dir) { speedStep = (speedStep + dir + kSpeedSteps) % kSpeedSteps; }
};
