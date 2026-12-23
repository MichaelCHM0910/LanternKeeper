#pragma once
// 鍵盤／滑鼠狀態。down = 正被按著；pressed = 這一幀剛按下（每幀結束清掉）
#include "core/Vec2.h"

#include <allegro5/allegro.h>

#include <array>

class Input {
public:
    void handle(const ALLEGRO_EVENT& ev);
    void endFrame();
    void reset();
    // 視窗縮放：滑鼠的視窗座標要換回遊戲的 1280x720 座標
    void setView(float scale, float ox, float oy) {
        scale_ = scale;
        ox_ = ox;
        oy_ = oy;
    }
    // 程式注入按鍵（開發用自動截圖）：pressed=true 代表「這一幀剛按下」
    void press(int key, bool newPress = true) {
        if (key <= 0 || key >= ALLEGRO_KEY_MAX) return;
        down_[key] = true;
        if (newPress) { pressed_[key] = true; anyPressed_ = true; }
    }
    void release(int key) {
        if (key > 0 && key < ALLEGRO_KEY_MAX) down_[key] = false;
    }

    bool down(int key) const { return key > 0 && key < ALLEGRO_KEY_MAX && down_[key]; }
    bool pressed(int key) const { return key > 0 && key < ALLEGRO_KEY_MAX && pressed_[key]; }
    bool anyKeyPressed() const { return anyPressed_; }
    bool mouseClicked() const { return mouseClicked_; }
    bool mouseMoved() const { return mouseMoved_; }
    Vec2 mouse() const { return mouse_; }

private:
    std::array<bool, ALLEGRO_KEY_MAX> down_{};
    std::array<bool, ALLEGRO_KEY_MAX> pressed_{};
    bool anyPressed_ = false;
    bool mouseClicked_ = false;
    bool mouseMoved_ = false;
    Vec2 mouse_;
    float scale_ = 1.0f, ox_ = 0.0f, oy_ = 0.0f;
    Vec2 toGame(int x, int y) const { return {(x - ox_) / scale_, (y - oy_) / scale_}; }
};
