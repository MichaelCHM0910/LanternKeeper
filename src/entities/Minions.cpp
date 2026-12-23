#include "entities/Minions.h"

#include "core/Camera.h"
#include "core/Game.h"
#include "core/Sprites.h"
#include "entities/Projectile.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

using draw::col;
using draw::fade;

// ============================================================
//  骷髏弓手
// ============================================================
Archer::Archer(Vec2 p) : Enemy(EnemyKind::Archer, p, std::make_unique<KeepDistance>(170.0f, 300.0f)) {
    hp = 22;
    speed = 72;
    contactDamage = 6;
    radius = 11;
    shootCd_ = 1.0f + (std::rand() % 100) / 100.0f * 1.5f;
}

void Archer::update(Level& level, float dt) {
    // 死亡動畫、冒出來的動畫、一般移動都交給 Enemy::update；這裡只多了「舉弓 → 射箭」
    if (dyingTime_ >= 0 || spawning() || aimT_ < 0) {
        Enemy::update(level, dt);
        if (dyingTime_ >= 0 || spawning()) return;
        Vec2 to = level.player().pos - pos;
        face_ = to.normalized();
        shootCd_ -= dt;
        if (shootCd_ <= 0 && to.length() < kRange && !level.player().dead()) {
            aimT_ = 0;
            aimDir_ = to.normalized();
        }
        return;
    }
    // 舉弓中：站著不動（只會被擊退），前段一直瞄準主角，最後 0.25 秒鎖定方向 → 玩家有時間橫向閃開
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;
    aimT_ += dt;
    if (aimT_ < kAimTime - 0.25f) aimDir_ = (level.player().pos - pos).normalized();
    face_ = aimDir_;
    moveBy(level, knock_ * dt);
    knock_ *= std::max(0.0f, 1.0f - 10.0f * dt);
    if (aimT_ >= kAimTime) {
        level.spawnProjectile(std::make_unique<EnemyShot>(EnemyShot::Look::Arrow, pos + aimDir_ * 14.0f, aimDir_ * 340.0f, 9.0f));
        level.game().audio().playSfx("arrow", 0.6f);
        aimT_ = -1.0f;
        shootCd_ = 2.0f + (std::rand() % 100) / 100.0f * 0.6f;
    }
}

void Archer::drawWith(const Camera& cam, float alphaMul) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = alphaMul;
    if (dyingTime_ >= 0) alpha *= 1.0f - dyingTime_ / deathDuration_;
    if (spawning()) {   // 從地面爬出來
        float k = spawnTime_ / 0.45f;
        s.y += 14 * k;
        alpha *= 1.0f - k;
    }
    bool flash = hitFlash_ > 0;
    // 舉弓預警：一條往主角方向、越來越亮的紅線（最後鎖定時變粗）
    if (aimT_ >= 0 && alphaMul >= 1.0f) {
        float k = std::min(1.0f, aimT_ / kAimTime);
        bool locked = aimT_ >= kAimTime - 0.25f;
        Vec2 e = s + aimDir_ * 380.0f;
        al_draw_line(s.x, s.y - 6, e.x, e.y - 6, col(255, 50, 40, static_cast<int>(60 + 140 * k)), locked ? 3.0f : 1.5f);
    }
    ALLEGRO_COLOR bone = fade(flash ? col(255, 255, 255) : col(222, 216, 196), alpha);
    ALLEGRO_COLOR dark = fade(col(40, 36, 34), alpha);
    float walk = std::sin(anim_ * 10) * 3;
    al_draw_filled_ellipse(s.x, s.y + 12, 10, 3.5f, col(0, 0, 0, static_cast<int>(80 * alpha)));
    if (sprite::draw("archer", 1, 0, anim_, 6.0f, s.x, s.y + 14, 48, {alpha, aimDir_.x < 0, flash, 1.0f})) return;
    // 腳、骨盆、脊椎、肋骨
    al_draw_line(s.x - 2, s.y + 1, s.x - 4 + walk, s.y + 12, bone, 2.5f);
    al_draw_line(s.x + 2, s.y + 1, s.x + 4 - walk, s.y + 12, bone, 2.5f);
    al_draw_filled_rectangle(s.x - 5, s.y - 1, s.x + 5, s.y + 2, bone);
    al_draw_line(s.x, s.y, s.x, s.y - 16, bone, 2);
    for (int i = 0; i < 3; ++i) al_draw_line(s.x - 6 + i, s.y - 13 + i * 4, s.x + 6 - i, s.y - 13 + i * 4, bone, 2);
    // 頭骨（眼睛在 drawGlow 畫，黑暗中發紅光）
    al_draw_filled_circle(s.x, s.y - 23, 7.5f, bone);
    al_draw_filled_rectangle(s.x - 4, s.y - 18, s.x + 4, s.y - 14, bone);
    al_draw_filled_circle(s.x - 3, s.y - 23, 2.4f, dark);
    al_draw_filled_circle(s.x + 3, s.y - 23, 2.4f, dark);
    // 弓：拿在面向的那一側；舉弓時弦往後拉、搭著一支箭
    Vec2 d = face_.lengthSq() > 0.01f ? face_.normalized() : Vec2{1, 0};
    Vec2 side{-d.y, d.x};
    Vec2 c = s + Vec2{0, -12} + d * 9;
    float pull = aimT_ >= 0 ? std::min(1.0f, aimT_ / kAimTime) * 7 : 0.0f;
    Vec2 top = c + side * 12 - d * 3, bot = c - side * 12 - d * 3, mid = c + d * 5;
    ALLEGRO_COLOR wood = fade(col(130, 90, 55), alpha);
    al_draw_line(top.x, top.y, mid.x, mid.y, wood, 2.5f);
    al_draw_line(mid.x, mid.y, bot.x, bot.y, wood, 2.5f);
    Vec2 nock = c - d * (3 + pull);
    al_draw_line(top.x, top.y, nock.x, nock.y, fade(col(220, 220, 220), alpha), 1);
    al_draw_line(bot.x, bot.y, nock.x, nock.y, fade(col(220, 220, 220), alpha), 1);
    al_draw_line(s.x + d.x * 3, s.y - 12 + d.y * 3, c.x, c.y, bone, 2);   // 手臂
    if (aimT_ >= 0) {
        Vec2 tip = nock + d * 22;
        al_draw_line(nock.x, nock.y, tip.x, tip.y, fade(col(170, 130, 90), alpha), 2);
    }
}

void Archer::drawGlow(const Camera& cam) const {
    if (!active() || spawning()) return;
    Vec2 s = cam.toScreen(pos);
    ALLEGRO_COLOR eye = aimT_ >= 0 ? col(255, 60, 40) : col(255, 120, 90);
    float ey = sprite::has("archer") ? s.y - 21 : s.y - 23;
    al_draw_filled_circle(s.x - 3, ey, 1.6f, eye);
    al_draw_filled_circle(s.x + 3, ey, 1.6f, eye);
}

// ============================================================
//  礦燈蟲
// ============================================================
MineBug::MineBug(Vec2 p) : Enemy(EnemyKind::Bug, p, std::make_unique<ChaseFlow>()) {
    hp = 16;
    speed = 96;
    contactDamage = 0;   // 不靠碰撞傷害，靠自爆
    radius = 10;
}

void MineBug::update(Level& level, float dt) {
    if (dyingTime_ >= 0 || spawning() || fuse_ < 0) {
        Enemy::update(level, dt);
        if (dyingTime_ >= 0 || spawning()) return;
        if (!level.player().dead() && dist(pos, level.player().pos) < kTrigger) fuse_ = 0;   // 開始倒數
        return;
    }
    // 倒數中：停下來閃紅光，時間到就爆炸。倒數時被打死 → 一般的死亡（會掉魂珠、不會爆炸）
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;
    fuse_ += dt;
    moveBy(level, knock_ * dt);
    knock_ *= std::max(0.0f, 1.0f - 10.0f * dt);
    if (fuse_ >= kFuseTime) explode(level);
}

void MineBug::explode(Level& level) {
    Player& p = level.player();
    if (dist(pos, p.pos) < kBlast + p.radius && !p.invulnerable()) level.damagePlayer(18);
    for (auto& e : level.enemies())   // 也會炸到旁邊的怪物
        if (e.get() != this && e->active() && e->kind != EnemyKind::Boss && dist(pos, e->pos) < kBlast + e->radius)
            e->takeHit(level, 25.0f, e->pos - pos, 220.0f);
    level.fx().burst(pos, col(255, 170, 60), 26, 220, 0.5f, 4);
    level.fx().burst(pos, col(255, 240, 160), 10, 120, 0.3f, 5);
    level.fx().ring(pos, 10, kBlast + 10, 0.35f, col(255, 140, 60), 6);
    level.game().audio().playSfx("explode", 0.7f);
    level.fx().shake(0.3f);
    vanish();   // 自爆不掉落東西
}

void MineBug::drawWith(const Camera& cam, float alphaMul) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = alphaMul;
    if (dyingTime_ >= 0) alpha *= 1.0f - dyingTime_ / deathDuration_;
    if (spawning()) alpha *= 1.0f - spawnTime_ / 0.45f;
    bool flash = hitFlash_ > 0;
    bool blink = fuse_ >= 0 && std::fmod(fuse_, fuse_ > 0.6f ? 0.1f : 0.2f) < 0.06f;
    if (fuse_ >= 0 && alphaMul >= 1.0f) {   // 地上的爆炸範圍（從中心往外填滿）
        float k = std::min(1.0f, fuse_ / kFuseTime);
        al_draw_filled_circle(s.x, s.y, kBlast, col(255, 60, 30, 40));
        al_draw_filled_circle(s.x, s.y, kBlast * k, col(255, 80, 30, 70));
        al_draw_circle(s.x, s.y, kBlast, col(255, 130, 80, 200), 2);
    }
    if (fuse_ >= 0) s.x += std::sin(anim_ * 60) * 1.5f;   // 發抖
    al_draw_filled_ellipse(s.x, s.y + 8, 11, 4, col(0, 0, 0, static_cast<int>(80 * alpha)));
    // 有圖就畫圖；快爆炸時用「變亮」閃爍代替紅燈
    if (sprite::draw("minebug", 1, 0, anim_, 10.0f, s.x, s.y + 10, 32, {alpha, false, flash || blink, 1.0f})) return;
    // 六隻腳（走路時擺動）
    ALLEGRO_COLOR leg = fade(col(40, 30, 26), alpha);
    for (int i = -1; i <= 1; ++i) {
        float w = std::sin(anim_ * 16 + i * 2) * 3;
        al_draw_line(s.x - 5, s.y + i * 4, s.x - 13, s.y + i * 5 + w, leg, 2);
        al_draw_line(s.x + 5, s.y + i * 4, s.x + 13, s.y + i * 5 - w, leg, 2);
    }
    // 甲殼（中間一條縫）+ 頭
    ALLEGRO_COLOR shell = flash ? col(255, 255, 255) : (blink ? col(230, 60, 40) : col(84, 62, 46));
    al_draw_filled_ellipse(s.x, s.y, 9, 11, fade(shell, alpha));
    al_draw_line(s.x, s.y - 9, s.x, s.y + 10, fade(col(40, 30, 24), alpha), 1.5f);
    al_draw_filled_circle(s.x, s.y - 11, 5, fade(col(50, 38, 30), alpha));
    al_draw_line(s.x - 2, s.y - 14, s.x - 6, s.y - 20, leg, 1.5f);   // 觸角
    al_draw_line(s.x + 2, s.y - 14, s.x + 6, s.y - 20, leg, 1.5f);
}

void MineBug::drawGlow(const Camera& cam) const {
    if (!active() || spawning()) return;
    // 背上的「礦燈」：平常是黃綠色，倒數時變紅、閃得越來越快
    Vec2 s = cam.toScreen(pos);
    if (fuse_ >= 0) s.x += std::sin(anim_ * 60) * 1.5f;
    bool blink = fuse_ >= 0 && std::fmod(fuse_, fuse_ > 0.6f ? 0.1f : 0.2f) < 0.06f;
    ALLEGRO_COLOR lamp = fuse_ >= 0 ? (blink ? col(255, 255, 200) : col(255, 60, 40)) : col(210, 255, 110);
    float ly = sprite::has("minebug") ? s.y - 15 : s.y + 2;   // 像素圖的礦燈在頭上
    al_draw_filled_circle(s.x, ly, 8, fade(lamp, 0.25f));
    al_draw_filled_circle(s.x, ly, 4, lamp);
}
