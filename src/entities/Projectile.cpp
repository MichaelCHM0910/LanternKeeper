#include "entities/Projectile.h"

#include "core/Camera.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>

using draw::col;
using draw::fade;

bool Projectile::alreadyHit(int id) const {
    return std::find(hitIds_.begin(), hitIds_.end(), id) != hitIds_.end();
}

// ---------------- Bolt ----------------
Bolt::Bolt(Look look, Vec2 p, Vec2 vel, float dmg, int pierce, float r)
    : look_(look), vel_(vel), dmg_(dmg), pierce_(pierce) {
    pos = p;
    radius = r;
}

void Bolt::update(Level& level, float dt) {
    t_ += dt;
    life_ -= dt;
    if (life_ <= 0) {
        alive = false;
        return;
    }
    pos += vel_ * dt;
    if (level.map().solidAt(pos)) {   // 撞到墓碑或樹
        alive = false;
        level.fx().burst(pos, col(255, 170, 70), 6, 70, 0.3f, 2.5f);
        return;
    }
    // 拖尾：每一幀在經過的地方留下一顆發光粒子，慢慢變小消失
    switch (look_) {
    case Look::Fireball: level.fx().emitGlow(pos, vel_ * -0.05f, col(255, 120, 30), 0.28f, 3.2f); break;
    case Look::Talisman: level.fx().emitGlow(pos, {}, col(190, 150, 40), 0.18f, 2.0f); break;
    case Look::Phoenix:
        level.fx().emitGlow(pos, vel_ * -0.08f, col(255, 90, 20), 0.45f, 6.0f);
        level.fx().glowBurst(pos, col(255, 190, 60), 1, 60, 0.5f, 2.5f);
        break;
    case Look::Thunder:
        if (t_ < 0.08f) break;   // 剛射出時五張疊在一起，先不拖尾
        level.fx().emitGlow(pos, {}, col(90, 150, 255), 0.25f, 3.2f);
        if (static_cast<int>(t_ * 60) % 5 == 0) level.fx().sparks(pos, {}, col(150, 200, 255), 2, 160);
        break;
    }

    // 注意：這裡走訪 enemies，takeHit 只會「標記」死亡、把掉落物放進待加入清單，不會改動 enemies 容器
    for (auto& e : level.enemies()) {
        if (!e->active() || alreadyHit(e->id)) continue;
        float rr = radius + e->radius;
        if (distSq(pos, e->pos) > rr * rr) continue;
        level.strike(*e, dmg_, vel_, isFire() ? 90.0f : 50.0f, isFire() ? col(255, 170, 70) : col(255, 230, 140));
        markHit(e->id);
        if (look_ == Look::Phoenix) level.explode(e->pos, 85.0f, dmg_ * 0.6f, e->id);   // 主目標已經扣過血，爆炸只燒旁邊的
        if (look_ == Look::Thunder && chains_ > 0) {
            --chains_;
            level.chainLightning(*e, dmg_ * 0.5f, 3);
        }
        if (--pierce_ < 0) {
            alive = false;
            level.fx().glowBurst(pos, isFire() ? col(255, 160, 60) : col(230, 200, 110), 8, 130, 0.3f, 2.5f);
            break;
        }
    }
}

float Bolt::glowSize() const {
    switch (look_) {
    case Look::Fireball: return 34.0f;
    case Look::Talisman: return 24.0f;
    case Look::Phoenix:  return 70.0f;
    case Look::Thunder:  return std::min(38.0f, t_ * 200);   // 飛散開之後才亮起來
    }
    return 0.0f;
}

ALLEGRO_COLOR Bolt::glowColor() const {
    switch (look_) {
    case Look::Talisman: return col(150, 120, 40);
    case Look::Thunder:  return col(70, 130, 255);
    default:             return col(230, 100, 25);
    }
}

void Bolt::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    if (look_ == Look::Fireball) {
        al_draw_filled_circle(s.x, s.y, radius + 4, col(255, 120, 30, 90));
        al_draw_filled_circle(s.x, s.y, radius, col(255, 150, 50));
        al_draw_filled_circle(s.x, s.y, radius * 0.5f, col(255, 240, 180));
    } else if (look_ == Look::Phoenix) {
        // 鳳凰：身體 + 上下拍動的兩片翅膀 + 尾羽，方向跟著飛行方向
        Vec2 f = vel_.normalized(), side{-f.y, f.x};
        float flap = 0.75f + 0.25f * std::sin(t_ * 26);
        for (float sgn : {-1.0f, 1.0f}) {
            Vec2 tip = s - f * 9 + side * (sgn * 27 * flap), in = s - f * 11 + side * (sgn * 3), out = s + f * 6 + side * (sgn * 4);
            al_draw_filled_triangle(tip.x, tip.y, in.x, in.y, out.x, out.y, col(255, 96, 28));
            Vec2 mid = s - f * 5 + side * (sgn * 16 * flap);
            al_draw_filled_triangle(mid.x, mid.y, in.x, in.y, out.x, out.y, col(255, 196, 70));
            Vec2 tail = s - f * 26 + side * (sgn * 7);
            al_draw_filled_triangle(tail.x, tail.y, s.x + side.x * 4, s.y + side.y * 4, s.x - side.x * 4, s.y - side.y * 4, col(255, 130, 40));
        }
        al_draw_filled_circle(s.x, s.y, 6.5f, col(255, 214, 110));
        Vec2 head = s + f * 9, beak = s + f * 16;
        al_draw_filled_circle(head.x, head.y, 4.5f, col(255, 240, 180));
        al_draw_filled_triangle(beak.x, beak.y, head.x + side.x * 3, head.y + side.y * 3, head.x - side.x * 3, head.y - side.y * 3, col(255, 150, 50));
    } else {
        // 符咒：旋轉的長方形紙條（五雷符是藍紙白字）
        Vec2 f = vel_.normalized(), side{-f.y, f.x};
        Vec2 a = s + f * 10 + side * 5, b = s + f * 10 - side * 5;
        Vec2 c = s - f * 10 - side * 5, d = s - f * 10 + side * 5;
        const bool thunder = look_ == Look::Thunder;
        ALLEGRO_COLOR paper = thunder ? col(110, 160, 255) : col(245, 225, 150);
        al_draw_filled_triangle(a.x, a.y, b.x, b.y, c.x, c.y, paper);
        al_draw_filled_triangle(a.x, a.y, c.x, c.y, d.x, d.y, paper);
        Vec2 m0 = s + f * 7, m1 = s - f * 7;
        al_draw_line(m0.x, m0.y, m1.x, m1.y, thunder ? col(255, 255, 255) : col(200, 40, 40), 2);
    }
}

// ---------------- FlameWave ----------------
FlameWave::FlameWave(Vec2 center, float maxRadius, float dmg, bool lotus, float delay)
    : maxR_(maxRadius), dmg_(dmg), lotus_(lotus), t_(-delay) {
    pos = center;
}

void FlameWave::update(Level& level, float dt) {
    t_ += dt;
    if (t_ < 0) return;   // 紅蓮業火的第二圈：還在等
    if (!started_) {      // 開始的瞬間：噴一圈火星
        started_ = true;
        level.fx().glowBurst(pos, lotus_ ? col(255, 60, 80) : col(255, 130, 40), lotus_ ? 36 : 18, maxR_ * 3.2f, 0.5f, 3.5f);
        if (lotus_) level.fx().glowRing(pos, 10, maxR_, 0.5f, col(255, 70, 90), 5);
    }
    ringR_ = maxR_ * std::min(1.0f, t_ / 0.45f);
    if (t_ >= 0.6f) {
        alive = false;
        return;
    }
    for (auto& e : level.enemies()) {
        if (!e->active() || alreadyHit(e->id)) continue;
        float d = dist(pos, e->pos);
        if (d > ringR_ + e->radius) continue;   // 火還沒擴散到這隻
        level.strike(*e, dmg_, e->pos - pos, 260.0f, lotus_ ? col(255, 90, 110) : col(255, 150, 60));
        markHit(e->id);
    }
}

// 一般：兩圈火線。紅蓮：外圍再加 12 片往外開的花瓣
void FlameWave::draw(const Camera& cam) const {
    if (ringR_ <= 0) return;
    Vec2 s = cam.toScreen(pos);
    float k = 1.0f - std::max(0.0f, (t_ - 0.3f) / 0.3f);
    if (lotus_) {
        for (int i = 0; i < 12; ++i) {
            Vec2 d = fromAngle(i * PI / 6 + t_ * 1.2f), side{-d.y, d.x};
            Vec2 tip = s + d * (ringR_ + 14), root = s + d * (ringR_ * 0.62f), mid = s + d * (ringR_ * 0.84f);
            float half = ringR_ * 0.15f;
            Vec2 l = mid + side * half, r = mid - side * half;
            al_draw_filled_triangle(tip.x, tip.y, l.x, l.y, r.x, r.y, fade(col(255, 80, 90), 0.55f * k));
            al_draw_filled_triangle(root.x, root.y, l.x, l.y, r.x, r.y, fade(col(200, 30, 60), 0.45f * k));
        }
    }
    al_draw_circle(s.x, s.y, ringR_, fade(lotus_ ? col(255, 50, 70) : col(255, 110, 30), 0.8f * k), 12);
    al_draw_circle(s.x, s.y, ringR_, fade(col(255, 230, 150), k), 3);
}

// ---------------- 敵人的飛行道具 ----------------
EnemyShot::EnemyShot(Look look, Vec2 p, Vec2 vel, float dmg) : look_(look), vel_(vel), dmg_(dmg) {
    pos = p;
    radius = look == Look::Fireball ? 9.0f : 5.0f;
}

void EnemyShot::update(Level& level, float dt) {
    t_ += dt;
    pos += vel_ * dt;
    if (t_ > life_) {
        alive = false;
        return;
    }
    if (level.map().solidAt(pos)) {   // 撞牆就消失
        level.fx().burst(pos, look_ == Look::Fireball ? col(255, 140, 50) : col(200, 190, 170), 6, 80, 0.3f, 2);
        alive = false;
        return;
    }
    if (look_ == Look::Fireball && static_cast<int>(t_ * 60) % 3 == 0)   // 火球的拖尾
        level.fx().emit(pos, vel_ * -0.2f, col(255, 120, 40, 200), 0.35f, 4);
    Player& p = level.player();
    if (p.dead() || p.invulnerable()) return;   // 衝刺中無敵：直接穿過去
    float rr = radius + p.radius - 2;
    if (distSq(pos, p.pos) < rr * rr) {
        level.damagePlayer(dmg_);
        level.fx().burst(pos, look_ == Look::Fireball ? col(255, 160, 60) : col(230, 220, 200), 8, 100, 0.3f, 3);
        alive = false;
    }
}

void EnemyShot::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    Vec2 d = vel_.normalized(), side{-d.y, d.x};
    if (look_ == Look::Arrow) {   // 箭：箭桿 + 三角箭頭 + 羽毛
        Vec2 tail = s - d * 22;
        al_draw_line(tail.x, tail.y, s.x, s.y, col(150, 110, 70), 2.5f);
        Vec2 tip = s + d * 7;
        al_draw_filled_triangle(tip.x, tip.y, s.x + side.x * 4, s.y + side.y * 4, s.x - side.x * 4, s.y - side.y * 4, col(220, 220, 230));
        al_draw_line(tail.x, tail.y, tail.x - d.x * 4 + side.x * 5, tail.y - d.y * 4 + side.y * 5, col(230, 80, 70), 2);
        al_draw_line(tail.x, tail.y, tail.x - d.x * 4 - side.x * 5, tail.y - d.y * 4 - side.y * 5, col(230, 80, 70), 2);
        return;
    }
    float pulse = 0.5f + 0.5f * std::sin(t_ * 20);
    al_draw_filled_circle(s.x, s.y, 14 + pulse * 3, col(255, 90, 30, 70));
    al_draw_filled_circle(s.x, s.y, 9, col(255, 120, 40));
    al_draw_filled_circle(s.x - d.x * 2, s.y - d.y * 2, 5, col(255, 230, 140));
}
