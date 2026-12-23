#include "entities/MoveStrategy.h"

#include "entities/Enemy.h"
#include "world/Level.h"

#include <cmath>

Vec2 ChaseFlow::velocity(const Enemy& self, Level& level, float) {
    Vec2 toPlayer = level.player().pos - self.pos;
    if (toPlayer.lengthSq() < 48.0f * 48.0f) return toPlayer.normalized() * self.speed;   // 很近就直接衝

    int tx = TileMap::toTile(self.pos.x), ty = TileMap::toTile(self.pos.y);
    auto [nx, ny] = level.flow().nextStep(tx, ty);
    if (nx == tx && ny == ty) return toPlayer.normalized() * self.speed;   // 流場沒有更好的格子
    return (TileMap::tileCenter(nx, ny) - self.pos).normalized() * self.speed;
}

Vec2 SineFly::velocity(const Enemy& self, Level& level, float dt) {
    t_ += dt;
    Vec2 to = (level.player().pos - self.pos).normalized();
    Vec2 side{-to.y, to.x};   // 垂直方向
    return (to + side * (std::sin(t_ * 5.0f) * 0.9f)).normalized() * self.speed;
}

Vec2 FleeFlow::velocity(const Enemy& self, Level& level, float) {
    Vec2 away = (self.pos - level.player().pos).normalized();
    int tx = TileMap::toTile(self.pos.x), ty = TileMap::toTile(self.pos.y);
    auto [nx, ny] = level.flow().fleeStep(tx, ty);
    if (nx == tx && ny == ty) return away * (self.speed * 0.5f);   // 逃到死角了
    return (TileMap::tileCenter(nx, ny) - self.pos).normalized() * self.speed;
}

Vec2 KeepDistance::velocity(const Enemy& self, Level& level, float dt) {
    Vec2 to = level.player().pos - self.pos;
    float d = to.length();
    if (d > far_) return chase_.velocity(self, level, dt);
    if (d < near_) return to.normalized() * -self.speed;
    return {0.0f, 0.0f};
}
