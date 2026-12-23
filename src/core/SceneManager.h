#pragma once
// 場景管理器：唯一擁有「目前場景」的物件，並負責淡出／淡入切換。
#include "core/Scene.h"

#include <memory>

class SceneManager {
public:
    // 不會立刻切換：等目前場景這一幀跑完，下一次 update 才換。
    // 這樣場景在自己的 update() 裡呼叫 request() 也不會把自己刪掉（避免 use-after-free）。
    void request(std::unique_ptr<Scene> next);
    void update(float dt);
    void draw();
    bool switching() const { return fade_ == Fade::Out; }

private:
    enum class Fade { None, Out, In };
    static constexpr float kFadeTime = 0.25f;

    std::unique_ptr<Scene> current_;
    std::unique_ptr<Scene> pending_;
    Fade fade_ = Fade::None;
    float fadeT_ = 0.0f;
};
