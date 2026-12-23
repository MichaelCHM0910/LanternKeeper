#pragma once
// 第 3 關 Boss「熔岩巨像」：三階段 FSM
//  第一階段（HP > 60%）：走近 → 舉起雙拳 → 砸地，放出往外擴散的震地波（圓環）。衝刺無敵可以穿過波
//  第二階段（25% ~ 60%）：震地波和「環狀火球彈幕」輪流（一圈火球往外飛，從縫隙鑽過去）
//  第三階段（HP < 25%）：狂暴，速度變快、預警變短，砸地一次放兩圈波，火球三連發
#include "entities/Boss.h"

#include <vector>

class LavaGolem : public Boss {
public:
    explicit LavaGolem(Vec2 pos);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    void drawGlow(const Camera& cam) const override;
    void drawTelegraph(const Camera& cam) const override;
    void takeHit(Level& level, float dmg, Vec2 knockDir, float knock) override;

    bool invulnerable() const override { return state_ == State::Rise || state_ == State::PhaseChange; }
    bool introPlaying() const override { return state_ == State::Rise; }
    float introProgress() const override { return state_ == State::Rise ? t_ / kRiseTime : 1.0f; }
    const char* name() const override { return "熔岩巨像"; }
    const char* angryName() const override { return phase_ == 3 ? "熔岩巨像．狂暴" : "熔岩巨像．灼熱"; }
    const char* title() const override { return "第三夜的主人"; }
    const char* description() const override { return "礦坑最深處被岩漿喚醒的石像，每一步都讓地面震動"; }
    std::vector<float> phaseMarks() const override { return {0.6f, 0.25f}; }

    static constexpr float kRiseTime = 3.0f;

private:
    enum class State { Rise, Walk, SlamWindup, Slam, FireWindup, Fire, Recover, PhaseChange };
    // 震地波：圓心固定、半徑每秒變大；每一圈只會打中主角一次
    struct Shockwave {
        Vec2 center;
        float r = 0.0f;
        float delay = 0.0f;   // > 0：還沒開始擴散（第三階段的第二圈）
        bool hit = false;
    };
    void enter(Level& level, State s);
    void fireRing(Level& level, float offset);
    float windupScale() const { return phase_ == 3 ? 0.7f : 1.0f; }
    void drawBody(Vec2 s, float alpha, bool flash) const;

    State state_ = State::Rise;
    float t_ = 0.0f;
    int cycle_ = 0;
    int volleysLeft_ = 0;
    float recoverTime_ = 0.9f;
    float emberTimer_ = 0.0f;
    std::vector<Shockwave> waves_;
};
