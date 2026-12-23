#include "core/SceneManager.h"

#include "core/Game.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

void SceneManager::request(std::unique_ptr<Scene> next) {
    if (!current_) {   // 第一個場景：直接放上去，淡入
        current_ = std::move(next);
        current_->onEnter();
        fade_ = Fade::In;
        fadeT_ = kFadeTime;
        return;
    }
    if (fade_ == Fade::Out) return;   // 已經在切換中，忽略重複的要求
    pending_ = std::move(next);
    fade_ = Fade::Out;
    fadeT_ = 0.0f;
}

void SceneManager::update(float dt) {
    if (fade_ == Fade::Out) {
        fadeT_ += dt;
        if (fadeT_ >= kFadeTime) {
            current_ = std::move(pending_);   // 舊場景在這裡被釋放（不在它自己的 update 裡）
            current_->onEnter();
            fade_ = Fade::In;
            fadeT_ = kFadeTime;
        }
        return;
    }
    if (fade_ == Fade::In) {
        fadeT_ -= dt;
        if (fadeT_ <= 0.0f) {
            fadeT_ = 0.0f;
            fade_ = Fade::None;
        }
    }
    if (current_) current_->update(dt);
}

void SceneManager::draw() {
    if (current_) current_->draw();
    if (fade_ != Fade::None) {
        float a = fadeT_ / kFadeTime;
        al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, draw::col(0, 0, 0, static_cast<int>(255 * a)));
    }
}
