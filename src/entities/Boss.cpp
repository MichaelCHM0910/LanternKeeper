#include "entities/Boss.h"

#include "entities/BambooDemon.h"
#include "entities/Gravekeeper.h"
#include "entities/LavaGolem.h"
#include "core/Game.h"
#include "ui/Draw.h"
#include "world/Level.h"

// 工廠函式：只有這裡需要知道「哪一關是哪一隻 Boss」
std::unique_ptr<Boss> Boss::create(int stage, Vec2 pos) {
    switch (stage) {
    case 2: return std::make_unique<BambooDemon>(pos);
    case 3: return std::make_unique<LavaGolem>(pos);
    default: return std::make_unique<Gravekeeper>(pos);
    }
}

Vec2 Boss::chaseDir(const Level& level) const {
    Vec2 to = level.player().pos - pos;
    if (to.lengthSq() < 180.0f * 180.0f) return to.normalized();
    int tx = TileMap::toTile(pos.x), ty = TileMap::toTile(pos.y);
    // 先用「牆加粗一格」的流場：路線在通道中間，大體型不會卡在轉角
    for (const FlowField* f : {&level.bigFlow(), &level.flow()}) {
        auto [nx, ny] = f->nextStep(tx, ty);
        if (nx != tx || ny != ty) return (TileMap::tileCenter(nx, ny) - pos).normalized();
    }
    return to.normalized();
}

// 主角跑太遠（在畫面外超過 3 秒）→ 從主角附近的地面重新冒出來，Boss 戰不會被甩掉
void Boss::catchUp(Level& level, float dt) {
    if (dist(pos, level.player().pos) < 900.0f) {
        farTime_ = 0;
        return;
    }
    farTime_ += dt;
    if (farTime_ < 3.0f) return;
    farTime_ = 0;
    level.fx().ring(pos, 10, 120, 0.4f, draw::col(200, 160, 255), 8);
    pos = level.randomSpawnPoint(radius);
    level.fx().ring(pos, 20, 260, 0.7f, draw::col(255, 120, 80), 12);
    level.fx().shake(0.4f);
    level.game().audio().playSfx("boss_roar", 0.6f);
}
