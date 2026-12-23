#pragma once
// 第 2 關 Boss「竹林大妖」：FSM
//  登場（Rise）：竹筍從地面竄出，大妖從竹叢裡站起來
//  落竹（Rain）：舉手 → 主角附近出現好幾個預警圈 → 竹子從天上落下（用 Level 的 Hazard）
//  旋轉衝撞（SpinWindup → Spin）：蹲低蓄力、地上出現衝撞路線 → 高速旋轉往前衝
//     撞到竹叢 → 暈眩（Stunned）2 秒：弱點時間，受到 2 倍傷害；沒撞到 → 停下來喘氣
//  第二階段（HP ≤ 50%）：落竹變多（也會落在自己周圍）、旋轉時會慢慢轉向主角
#include "entities/Boss.h"

class BambooDemon : public Boss {
public:
    explicit BambooDemon(Vec2 pos);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    void drawGlow(const Camera& cam) const override;
    void drawTelegraph(const Camera& cam) const override;
    void takeHit(Level& level, float dmg, Vec2 knockDir, float knock) override;

    bool invulnerable() const override { return state_ == State::Rise || state_ == State::PhaseChange; }
    bool introPlaying() const override { return state_ == State::Rise; }
    float introProgress() const override { return state_ == State::Rise ? t_ / kRiseTime : 1.0f; }
    const char* name() const override { return "竹林大妖"; }
    const char* angryName() const override { return "竹林大妖．狂亂"; }
    const char* title() const override { return "第二夜的主人"; }
    const char* description() const override { return "竹林裡長了千年的妖怪，會讓竹子從天而降；撞上竹叢就會暈頭轉向"; }
    std::vector<float> phaseMarks() const override { return {0.5f}; }
    const char* statusText() const override { return state_ == State::Stunned ? "暈眩中：受到 2 倍傷害！" : nullptr; }

    static constexpr float kRiseTime = 2.8f;

private:
    enum class State { Rise, Walk, RainWindup, SpinWindup, Spin, Stunned, Recover, PhaseChange };
    void enter(Level& level, State s);
    void drawBody(Vec2 s, float alpha, bool flash) const;

    State state_ = State::Rise;
    float t_ = 0.0f;
    int cycle_ = 0;
    float recoverTime_ = 0.8f;
    Vec2 aim_{1.0f, 0.0f};
    float spinAngle_ = 0.0f;   // 旋轉的角度（純視覺）
    float leafTimer_ = 0.0f;
    bool stunHintShown_ = false;
};
