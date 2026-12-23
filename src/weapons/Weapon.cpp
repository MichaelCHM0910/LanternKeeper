#include "weapons/Weapon.h"

#include "core/Camera.h"
#include "core/Game.h"
#include "entities/Projectile.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>

using draw::col;

std::unique_ptr<Weapon> Weapon::create(WeaponType type) {
    switch (type) {
    case WeaponType::Fireball:  return std::make_unique<FireballWeapon>();
    case WeaponType::Orbit:     return std::make_unique<OrbitWeapon>();
    case WeaponType::Talisman:  return std::make_unique<TalismanWeapon>();
    case WeaponType::FlameRing: return std::make_unique<FlameRingWeapon>();
    }
    return nullptr;
}

// ---------------- 燈火彈 ----------------
void FireballWeapon::update(Level& level, Player& owner, float dt) {
    // 第 6 格 = 進化後的鳳凰火（打中會爆炸，範圍傷害在 Bolt::update）
    static const float kCd[6] = {1.0f, 0.9f, 0.9f, 0.8f, 0.8f, 0.8f};
    static const float kDmg[6] = {12, 16, 16, 20, 20, 26};
    static const int kCount[6] = {1, 1, 2, 2, 3, 3};
    static const int kPierce[6] = {0, 0, 0, 0, 1, 1};
    int i = evolved_ ? 5 : level_ - 1;
    cd_.setDuration(kCd[i]);
    cd_.update(dt);
    if (!cd_.ready()) return;

    std::vector<Enemy*> targets = level.nearestEnemies(owner.pos, 430.0f, kCount[i]);
    if (targets.empty()) return;   // 沒有目標就先不發射，冷卻保持就緒
    // Boss 戰：每兩輪有一輪把第一發改成射向 Boss，避免火球全被旁邊的小怪擋掉
    Enemy* boss = level.bossTarget();
    if (boss && volley_ % 2 == 0 && distSq(boss->pos, owner.pos) < 520.0f * 520.0f) targets[0] = boss;
    ++volley_;
    cd_.trigger();
    for (int k = 0; k < kCount[i]; ++k) {
        Enemy* t = targets[k % targets.size()];
        Vec2 dir = (t->pos - owner.pos).normalized();
        if (k >= static_cast<int>(targets.size())) dir = rotate(dir, 0.25f * k);   // 目標不夠時稍微散開
        level.spawnProjectile(std::make_unique<Bolt>(evolved_ ? Bolt::Look::Phoenix : Bolt::Look::Fireball, owner.pos + Vec2{0, -6},
                                                     dir * 430.0f, kDmg[i] * owner.damageMul, kPierce[i], evolved_ ? 11.0f : 7.0f));
    }
    level.game().audio().playSfx("shoot", 0.4f);
}

// ---------------- 旋轉燈籠 ----------------
namespace {
const int kOrbitCount[5] = {2, 3, 3, 4, 5};
const float kOrbitRadius[5] = {70, 70, 70, 75, 95};
const int kOuterCount = 6;            // 進化後的外圈
const float kOuterRadius = 145.0f;
}  // namespace

int OrbitWeapon::count() const { return kOrbitCount[level_ - 1] + (evolved_ ? kOuterCount : 0); }

Vec2 OrbitWeapon::lanternPos(const Player& owner, int i) const {
    int n = kOrbitCount[level_ - 1];
    if (i >= n)   // 外圈：反方向轉，轉得比較慢
        return owner.pos + fromAngle(-angle_ * 0.7f + 2 * PI * (i - n) / kOuterCount) * kOuterRadius;
    return owner.pos + fromAngle(angle_ + 2 * PI * i / n) * kOrbitRadius[level_ - 1];
}

void OrbitWeapon::update(Level& level, Player& owner, float dt) {
    static const float kDmg[6] = {8, 8, 12, 12, 14, 18};
    static const float kSpin[6] = {2.6f, 2.6f, 3.4f, 3.4f, 3.6f, 4.0f};
    int i = evolved_ ? 5 : level_ - 1;
    angle_ += kSpin[i] * dt;

    // 更新每隻敵人的受擊冷卻，到期的刪掉（避免 map 越長越大）
    for (auto it = hitCooldown_.begin(); it != hitCooldown_.end();) {
        it->second -= dt;
        if (it->second <= 0) it = hitCooldown_.erase(it);
        else ++it;
    }
    for (int k = 0; k < count(); ++k) {
        Vec2 p = lanternPos(owner, k);
        if (evolved_) level.fx().emitGlow(p, {}, k < kOrbitCount[level_ - 1] ? col(255, 120, 40) : col(255, 70, 120), 0.22f, 2.6f);   // 拖尾
        for (auto& e : level.enemies()) {
            if (!e->active() || hitCooldown_.count(e->id)) continue;
            float rr = 9.0f + e->radius;
            if (distSq(p, e->pos) > rr * rr) continue;
            level.strike(*e, kDmg[i] * owner.damageMul, e->pos - owner.pos, 120.0f, col(255, 170, 80));
            hitCooldown_[e->id] = 0.5f;
        }
    }
}

void OrbitWeapon::draw(const Camera& cam, const Player& owner) const {
    for (int k = 0; k < count(); ++k) {
        Vec2 s = cam.toScreen(lanternPos(owner, k));
        al_draw_filled_circle(s.x, s.y, 11, col(255, 170, 60, 60));
        al_draw_filled_rounded_rectangle(s.x - 5, s.y - 7, s.x + 5, s.y + 7, 3, 3, col(220, 60, 40));
        al_draw_filled_rectangle(s.x - 3, s.y - 4, s.x + 3, s.y + 4, col(255, 210, 120));
        al_draw_line(s.x - 5, s.y - 7, s.x + 5, s.y - 7, col(40, 30, 30), 2);
    }
}

// 黑夜中每一盞都有一團暖光
void OrbitWeapon::drawGlow(const Camera& cam, const Player& owner, const Effects& fx) const {
    for (int k = 0; k < count(); ++k)
        fx.halo(cam.toScreen(lanternPos(owner, k)), evolved_ ? 34.0f : 26.0f,
                k < kOrbitCount[level_ - 1] ? col(200, 100, 35) : col(200, 50, 90));
}

// ---------------- 符咒 ----------------
void TalismanWeapon::update(Level& level, Player& owner, float dt) {
    // 第 6 格 = 進化後的五雷符（打中會放出連鎖閃電，在 Bolt::update）
    static const float kDmg[6] = {15, 20, 20, 26, 26, 30};
    static const int kPierce[6] = {2, 3, 3, 4, 4, 5};
    static const int kCount[6] = {1, 1, 2, 2, 3, 5};
    int i = evolved_ ? 5 : level_ - 1;
    cd_.setDuration(evolved_ ? 1.2f : 1.3f);
    cd_.update(dt);
    if (!cd_.tryUse()) return;

    Vec2 base = owner.facing;
    if (evolved_) {   // 一般符咒朝面向射；五雷符會自動瞄準最近的敵人，閃電才接得起來
        auto near = level.nearestEnemies(owner.pos, 430.0f, 1);
        if (!near.empty()) base = (near[0]->pos - owner.pos).normalized();
    }
    for (int k = 0; k < kCount[i]; ++k) {
        float off = (k - (kCount[i] - 1) / 2.0f) * 0.22f;
        Vec2 dir = rotate(base, off);
        level.spawnProjectile(std::make_unique<Bolt>(evolved_ ? Bolt::Look::Thunder : Bolt::Look::Talisman, owner.pos, dir * 520.0f,
                                                     kDmg[i] * owner.damageMul, kPierce[i], 8.0f));
    }
}

// ---------------- 火焰環 ----------------
void FlameRingWeapon::update(Level& level, Player& owner, float dt) {
    static const float kCd[5] = {4.0f, 4.0f, 3.4f, 3.4f, 2.4f};
    static const float kRange[5] = {110, 140, 140, 170, 170};
    static const float kDmg[5] = {15, 15, 22, 22, 26};
    int i = level_ - 1;
    cd_.setDuration(kCd[i]);
    cd_.update(dt);
    if (!cd_.tryUse()) return;
    if (evolved_) {   // 紅蓮業火：兩圈，第二圈晚 0.3 秒；順便回一點血
        level.spawnProjectile(std::make_unique<FlameWave>(owner.pos, 235.0f, 32 * owner.damageMul, true));
        level.spawnProjectile(std::make_unique<FlameWave>(owner.pos, 235.0f, 20 * owner.damageMul, true, 0.3f));
        owner.hp = std::min(owner.maxHp, owner.hp + 3);
    } else {
        level.spawnProjectile(std::make_unique<FlameWave>(owner.pos, kRange[i], kDmg[i] * owner.damageMul));
    }
    level.game().audio().playSfx("flame", 0.5f);
}
