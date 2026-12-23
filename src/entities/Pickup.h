#pragma once
// 掉落物：魂珠（經驗）、金幣、肉包（回血）、磁鐵、寶箱（立即升級）
#include "entities/Entity.h"

enum class PickupKind { Soul, Coin, MeatBun, Magnet, Chest };

class Pickup : public Entity {
public:
    Pickup(PickupKind kind, Vec2 pos, Vec2 popVelocity, int value);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    void attract() { attracted_ = true; }

    PickupKind kind;
    int value;

private:
    bool attracted_ = false;
    float speed_ = 0.0f;
    float t_ = 0.0f;
    Vec2 pop_;   // 剛掉出來時彈開的速度
};
