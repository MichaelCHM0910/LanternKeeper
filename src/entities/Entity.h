#pragma once
// 所有遊戲物件（主角、敵人、子彈、掉落物、燈籠）的共同基底
#include "core/Vec2.h"

class Level;
struct Camera;

class Entity {
public:
    virtual ~Entity() = default;
    virtual void update(Level& level, float dt) = 0;
    virtual void draw(const Camera& cam) const = 0;

    Vec2 pos;
    float radius = 10.0f;
    bool alive = true;   // false = 標記刪除，等這一幀結束時由 Level 統一移除
};
