#pragma once
// 第 1 關 Boss「守墓人」：用有限狀態機（FSM）管理招式。
//  登場（Rise）：地面裂開、從墓地升起，這段時間播登場演出、不會受傷
//  第一階段（HP > 50%）：走近 → 鐮刀橫掃（扇形預警）→ 走近 → 召喚鬼火 → …
//  第二階段（HP ≤ 50%）：換階段演出 → 連續 3 次直線衝刺（地面預警線）→ 橫掃 → …
#include "entities/Boss.h"

#include <deque>

class Gravekeeper : public Boss {
public:
    explicit Gravekeeper(Vec2 pos);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    void drawGlow(const Camera& cam) const override;
    void drawTelegraph(const Camera& cam) const override;
    void takeHit(Level& level, float dmg, Vec2 knockDir, float knock) override;

    bool invulnerable() const override { return state_ == State::Rise || state_ == State::PhaseChange; }
    bool introPlaying() const override { return state_ == State::Rise; }
    float introProgress() const override { return state_ == State::Rise ? t_ / kRiseTime : 1.0f; }
    const char* name() const override { return "守墓人"; }
    const char* angryName() const override { return "守墓人．發怒"; }
    const char* title() const override { return "第一夜的主人"; }
    const char* description() const override { return "在墓園徘徊了百年的亡靈，鐮刀能一次掃倒一整排墓碑"; }
    std::vector<float> phaseMarks() const override { return {0.5f}; }

    static constexpr float kRiseTime = 2.8f;

private:
    enum class State { Rise, Walk, SweepWindup, Sweep, Recover, SummonWindup, PhaseChange, DashWindup, Dash };
    void enter(Level& level, State s);
    void emitAura(Level& level, float dt);
    void drawBody(Vec2 s, float alpha, bool flash, bool silhouette) const;

    State state_ = State::Rise;
    float t_ = 0.0f;           // 進入目前狀態後經過的秒數
    int cycle_ = 0;            // 決定下一招
    int dashesLeft_ = 0;
    float recoverTime_ = 0.7f;
    Vec2 aim_{1.0f, 0.0f};     // 橫掃／衝刺的方向（預警期間鎖定）
    float auraTimer_ = 0.0f;

    // 純視覺用的狀態
    std::deque<Vec2> afterimages_;   // 衝刺殘影
    float scarTime_ = 0.0f;          // 橫掃後留在地上的刀痕
    Vec2 scarPos_, scarAim_;
};
