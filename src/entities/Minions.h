#pragma once
// 有自己攻擊行為的小怪（繼承 Enemy，覆寫 update／drawWith／drawGlow）
//   Archer  骷髏弓手（第 2 關起）：用 KeepDistance 保持中距離，每 2 秒舉弓預警 → 射箭
//   MineBug 礦燈蟲（第 3 關）：沿流場追過來，靠近後停下閃紅光 1 秒 → 自爆（範圍傷害）
#include "entities/Enemy.h"

class Archer : public Enemy {
public:
    explicit Archer(Vec2 pos);
    void update(Level& level, float dt) override;
    void drawWith(const Camera& cam, float alphaMul) const override;
    void drawGlow(const Camera& cam) const override;

    static constexpr float kAimTime = 0.75f;    // 舉弓預警多久
    static constexpr float kRange = 430.0f;     // 多近才會射

private:
    float shootCd_ = 2.0f;
    float aimT_ = -1.0f;   // < 0：沒有在瞄準；>= 0：舉弓中經過的秒數
    Vec2 aimDir_{1.0f, 0.0f};
};

class MineBug : public Enemy {
public:
    explicit MineBug(Vec2 pos);
    void update(Level& level, float dt) override;
    void drawWith(const Camera& cam, float alphaMul) const override;
    void drawGlow(const Camera& cam) const override;

    static constexpr float kFuseTime = 1.0f;    // 停下來閃紅光多久後爆炸
    static constexpr float kTrigger = 58.0f;    // 離主角多近開始倒數
    static constexpr float kBlast = 78.0f;      // 爆炸半徑

private:
    void explode(Level& level);
    float fuse_ = -1.0f;   // < 0：還在追；>= 0：倒數中
};
