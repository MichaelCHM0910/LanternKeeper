#pragma once
// 敵人的移動規則（Strategy pattern）：
// 「怎麼移動」抽成可替換的物件，敵人用 unique_ptr 持有一個（組合，而不是為每種走法各寫一個子類別）。
#include "core/Vec2.h"

class Enemy;
class Level;

class MoveStrategy {
public:
    virtual ~MoveStrategy() = default;
    // 回傳這一幀想要的速度（像素／秒）
    virtual Vec2 velocity(const Enemy& self, Level& level, float dt) = 0;
};

// 沿 BFS 流場追玩家（鬼火、精英怪）
class ChaseFlow : public MoveStrategy {
public:
    Vec2 velocity(const Enemy& self, Level& level, float dt) override;
};

// 直接飛向玩家，左右用正弦波蛇行（蝙蝠，會飛所以無視障礙）
class SineFly : public MoveStrategy {
public:
    explicit SineFly(float phase) : t_(phase) {}
    Vec2 velocity(const Enemy& self, Level& level, float dt) override;

private:
    float t_;
};

// 反過來用流場逃離玩家：往步數更大的格子走（金幣小偷）
class FleeFlow : public MoveStrategy {
public:
    Vec2 velocity(const Enemy& self, Level& level, float dt) override;
};

// 太近就後退、太遠就靠近，保持中距離（第 2 關骷髏弓手會用）
class KeepDistance : public MoveStrategy {
public:
    KeepDistance(float nearDist, float farDist) : near_(nearDist), far_(farDist) {}
    Vec2 velocity(const Enemy& self, Level& level, float dt) override;

private:
    float near_, far_;
    ChaseFlow chase_;
};
