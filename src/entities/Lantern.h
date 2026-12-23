#pragma once
// 石燈籠：主角在範圍內「累計」停留 3 秒就點亮（離開不會歸零）
#include "entities/Entity.h"

class Lantern : public Entity {
public:
    static constexpr float kLightTime = 3.0f;
    static constexpr float kRange = 72.0f;

    explicit Lantern(Vec2 p);
    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;

    bool lit() const { return lit_; }
    float progress() const { return progress_ / kLightTime; }
    bool playerNear() const { return near_; }   // 主角正站在光圈內
    void forceLight(Level& level);   // 除錯用

private:
    float progress_ = 0.0f;
    bool lit_ = false;
    bool near_ = false;
    float t_ = 0.0f;
};
