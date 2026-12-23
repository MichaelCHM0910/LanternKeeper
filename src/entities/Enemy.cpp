#include "entities/Enemy.h"

#include "core/Camera.h"
#include "core/Sprites.h"
#include "core/Game.h"
#include "entities/Minions.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

using draw::col;
using draw::fade;

namespace {
constexpr float kSpawnTime = 0.45f;   // 從地面冒出來的時間
}

Enemy::Enemy(EnemyKind k, Vec2 p, std::unique_ptr<MoveStrategy> move) : kind(k), move_(std::move(move)) {
    pos = p;
}

std::unique_ptr<Enemy> Enemy::create(EnemyKind kind, Vec2 pos) {
    std::unique_ptr<Enemy> e;
    switch (kind) {
    case EnemyKind::Wisp:
        e = std::make_unique<Enemy>(kind, pos, std::make_unique<ChaseFlow>());
        e->hp = 14; e->speed = 62; e->contactDamage = 8; e->radius = 11;
        break;
    case EnemyKind::Bat:
        e = std::make_unique<Enemy>(kind, pos, std::make_unique<SineFly>(pos.x * 0.37f));
        e->hp = 6; e->speed = 118; e->contactDamage = 6; e->radius = 9; e->flying = true;
        break;
    case EnemyKind::Thief:
        e = std::make_unique<Enemy>(kind, pos, std::make_unique<FleeFlow>());
        e->hp = 30; e->speed = 96; e->contactDamage = 0; e->radius = 11; e->lifeLimit = e->lifeMax = 20;
        break;
    case EnemyKind::Elite:
        e = std::make_unique<Enemy>(kind, pos, std::make_unique<ChaseFlow>());
        e->hp = 170; e->speed = 54; e->contactDamage = 16; e->radius = 19;
        break;
    case EnemyKind::Archer:   // 有自己的行為 → 子類別
        e = std::make_unique<Archer>(pos);
        break;
    case EnemyKind::Bug:
        e = std::make_unique<MineBug>(pos);
        break;
    case EnemyKind::Boss:
        return nullptr;   // Boss 由 Boss::create 建立
    }
    e->maxHp = e->hp;
    e->spawnTime_ = kSpawnTime;
    e->lungeCd_ = 1.0f + (std::rand() % 100) / 100.0f * 2.0f;   // 錯開：不要整群同時撲過來
    return e;
}

void Enemy::update(Level& level, float dt) {
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;
    if (dyingTime_ >= 0) {   // 死亡動畫
        dyingTime_ += dt;
        if (dyingTime_ >= deathDuration_) alive = false;
        return;
    }
    if (lifeLimit > 0) {
        lifeLimit -= dt;
        if (lifeLimit <= 0) {   // 小偷逃走了
            level.fx().burst(pos, col(200, 200, 210), 14, 90, 0.5f, 3);
            vanish();
            return;
        }
    }
    if (spawnTime_ > 0) {   // 冒出來的動畫還沒結束：先不動
        spawnTime_ -= dt;
        return;
    }
    Vec2 v = move_ ? move_->velocity(*this, level, dt) : Vec2{};
    if (kind == EnemyKind::Wisp || kind == EnemyKind::Elite) v = lungeVelocity(level, dt, v);
    if (v.lengthSq() > 1) face_ = face_ + (v.normalized() - face_) * std::min(1.0f, dt * 8);
    // 鬼火往上飄的火星：動起來比較有「活著」的感覺
    if (kind == EnemyKind::Wisp || kind == EnemyKind::Elite) {
        emberT_ -= dt;
        if (emberT_ <= 0) {
            emberT_ = lunge_ == Lunge::Dash ? 0.03f : 0.18f;
            bool elite = kind == EnemyKind::Elite;
            Vec2 off{(std::rand() % 100 - 50) / 50.0f * radius * 0.5f, -radius * 0.8f};
            level.fx().emit(pos + off, Vec2{-v.x * 0.15f, -40.0f - std::rand() % 30},
                            elite ? col(255, 110, 70, 200) : col(150, 120, 255, 200), 0.45f, elite ? 3.0f : 2.0f);
        }
    }
    v += knock_;
    knock_ *= std::max(0.0f, 1.0f - 10.0f * dt);
    moveBy(level, v * dt);
}

Vec2 Enemy::lungeVelocity(Level& level, float dt, Vec2 normal) {
    const bool elite = kind == EnemyKind::Elite;
    const float range = elite ? 210.0f : 140.0f;     // 多近開始蓄力
    const float windup = elite ? 0.65f : 0.45f;      // 蓄力多久（玩家看到發抖就該閃）
    const float dashTime = elite ? 0.40f : 0.30f;
    const float dashMul = elite ? 4.5f : 4.0f;       // 衝刺是平常速度的幾倍
    Vec2 toP = level.player().pos - pos;
    if (lungeCd_ > 0) lungeCd_ -= dt;
    switch (lunge_) {
    case Lunge::None:
        if (lungeCd_ <= 0 && !level.player().dead() && toP.lengthSq() < range * range) {
            lunge_ = Lunge::Windup;
            lungeT_ = 0;
        }
        return normal;
    case Lunge::Windup:
        lungeT_ += dt;
        lungeDir_ = toP.normalized();   // 蓄力時一直盯著主角，衝出去的瞬間方向就固定
        if (lungeT_ >= windup) {
            lunge_ = Lunge::Dash;
            lungeT_ = 0;
        }
        return lungeDir_ * -18.0f;      // 往後縮一點（預備動作）
    case Lunge::Dash:
        lungeT_ += dt;
        if (lungeT_ >= dashTime) {
            lunge_ = Lunge::None;
            lungeCd_ = 2.5f + (id % 7) * 0.4f;
        }
        return lungeDir_ * (speed * dashMul);
    }
    return normal;
}

void Enemy::moveBy(Level& level, Vec2 d) {
    if (flying) {
        const float m = TileMap::kTile * 1.5f;
        pos += d;
        pos.x = std::clamp(pos.x, m, level.map().pixelW() - m);
        pos.y = std::clamp(pos.y, m, level.map().pixelH() - m);
    } else {
        pos = level.map().moveCircle(pos, radius, d);
    }
}

void Enemy::takeHit(Level& level, float dmg, Vec2 knockDir, float knock) {
    if (!active()) return;
    float shown = std::min(dmg, hp);
    hp -= dmg;
    hitFlash_ = 0.1f;
    knock_ += knockDir.normalized() * knock;
    level.fx().number(pos - Vec2{0, radius}, static_cast<int>(std::round(shown)), col(255, 240, 200));
    level.game().audio().playSfx("hit", 0.5f);
    if (hp <= 0) startDying(level, true);
}

void Enemy::startDying(Level& level, bool dropLoot) {
    if (dyingTime_ >= 0) return;
    dyingTime_ = 0;
    if (dropLoot) level.onEnemyKilled(*this);
}

void Enemy::vanish() {
    if (dyingTime_ < 0) dyingTime_ = 0;
}

// ---------------- 繪製（目前用幾何圖形，之後換成 Piskel 畫的圖） ----------------
namespace {

// 鬼火：冷色的火焰身體 + 憤怒的眼睛 + 尖牙嘴巴，看起來是「怪物」，和掉落的魂珠（小菱形寶石）區分開
void drawWisp(Vec2 s, float r, float t, float alpha, bool flash, bool elite, Vec2 face, bool angry) {
    ALLEGRO_COLOR outline = elite ? col(70, 10, 20) : col(24, 14, 56);
    ALLEGRO_COLOR body = elite ? col(200, 40, 60) : col(96, 72, 210);
    ALLEGRO_COLOR inner = elite ? col(255, 120, 90) : col(150, 130, 255);
    ALLEGRO_COLOR tip = elite ? col(255, 200, 120) : col(190, 175, 255);
    if (angry && !flash) body = elite ? col(235, 50, 60) : col(150, 70, 200);   // 蓄力時身體變紅紫
    if (flash) body = inner = tip = col(255, 255, 255);
    float bob = std::sin(t * 4) * 2;
    s.y += bob;

    al_draw_filled_ellipse(s.x, s.y + r * 1.25f - bob, r * 0.85f, r * 0.28f, col(0, 0, 0, static_cast<int>(80 * alpha)));
    // 火焰的三條火舌（會晃動），先畫外框色再畫本體色 → 有輪廓線
    for (int pass = 0; pass < 2; ++pass) {
        float g = pass == 0 ? 2.0f : 0.0f;   // 外框比本體大一點
        ALLEGRO_COLOR c = fade(pass == 0 ? outline : body, alpha);
        for (int i = -1; i <= 1; ++i) {
            float sway = std::sin(t * 9 + i * 1.7f) * r * 0.25f;
            float h = r * (i == 0 ? 2.1f : 1.5f) + std::sin(t * 7 + i) * r * 0.15f;
            al_draw_filled_triangle(s.x + i * r * 0.55f - r * 0.5f - g, s.y - r * 0.2f, s.x + i * r * 0.55f + r * 0.5f + g,
                                    s.y - r * 0.2f, s.x + i * r * 0.45f + sway, s.y - h - g, c);
        }
        al_draw_filled_circle(s.x, s.y, r + g, c);
    }
    al_draw_filled_triangle(s.x - r * 0.3f, s.y - r * 0.4f, s.x + r * 0.3f, s.y - r * 0.4f,
                            s.x + std::sin(t * 9) * r * 0.2f, s.y - r * 1.5f, fade(tip, alpha));
    al_draw_filled_circle(s.x, s.y + r * 0.15f, r * 0.62f, fade(inner, alpha));
    // 斜斜的眼睛（眉頭往內壓 → 生氣），眼睛本體在 drawGlow 畫，黑暗中也看得到
    // 臉往面向的方向偏一點 → 看得出牠在「盯著」主角
    s.x += face.x * r * 0.18f;
    s.y += face.y * r * 0.10f;
    ALLEGRO_COLOR dark = fade(outline, alpha);
    al_draw_filled_triangle(s.x - r * 0.75f, s.y - r * 0.45f, s.x - r * 0.1f, s.y - r * 0.15f, s.x - r * 0.75f, s.y - r * 0.05f, dark);
    al_draw_filled_triangle(s.x + r * 0.75f, s.y - r * 0.45f, s.x + r * 0.1f, s.y - r * 0.15f, s.x + r * 0.75f, s.y - r * 0.05f, dark);
    // 嘴巴與尖牙
    float my = s.y + r * 0.45f;
    float open = angry ? r * 0.18f : 0.0f;   // 蓄力時張大嘴
    al_draw_filled_rectangle(s.x - r * 0.45f, my - r * 0.12f, s.x + r * 0.45f, my + r * 0.22f + open, dark);
    ALLEGRO_COLOR fang = fade(col(245, 240, 255), alpha);
    al_draw_filled_triangle(s.x - r * 0.35f, my - r * 0.12f, s.x - r * 0.15f, my - r * 0.12f, s.x - r * 0.25f, my + r * 0.12f, fang);
    al_draw_filled_triangle(s.x + r * 0.35f, my - r * 0.12f, s.x + r * 0.15f, my - r * 0.12f, s.x + r * 0.25f, my + r * 0.12f, fang);
    if (elite) {   // 精英怪：兩支角
        ALLEGRO_COLOR horn = fade(col(250, 230, 200), alpha);
        al_draw_filled_triangle(s.x - r * 0.8f, s.y - r * 0.6f, s.x - r * 0.45f, s.y - r * 0.85f, s.x - r * 1.15f, s.y - r * 1.5f, horn);
        al_draw_filled_triangle(s.x + r * 0.8f, s.y - r * 0.6f, s.x + r * 0.45f, s.y - r * 0.85f, s.x + r * 1.15f, s.y - r * 1.5f, horn);
    }
}

void drawBat(Vec2 s, float r, float t, float alpha, bool flash) {
    ALLEGRO_COLOR body = flash ? col(255, 255, 255) : col(86, 60, 110);
    ALLEGRO_COLOR wing = flash ? col(255, 255, 255) : col(60, 40, 80);
    float w = std::sin(t * 18) * 7;
    al_draw_filled_ellipse(s.x, s.y + 20, r * 0.8f, r * 0.3f, col(0, 0, 0, static_cast<int>(50 * alpha)));
    al_draw_filled_triangle(s.x - 3, s.y, s.x - r * 2.4f, s.y - 6 + w, s.x - r * 1.2f, s.y + 6, fade(wing, alpha));
    al_draw_filled_triangle(s.x + 3, s.y, s.x + r * 2.4f, s.y - 6 + w, s.x + r * 1.2f, s.y + 6, fade(wing, alpha));
    al_draw_filled_circle(s.x, s.y, r * 0.85f, fade(body, alpha));
    al_draw_filled_triangle(s.x - 6, s.y - 4, s.x - 3, s.y - 4, s.x - 5, s.y - 11, fade(body, alpha));
    al_draw_filled_triangle(s.x + 6, s.y - 4, s.x + 3, s.y - 4, s.x + 5, s.y - 11, fade(body, alpha));
}

void drawThief(Vec2 s, float r, float t, float alpha, bool flash) {
    ALLEGRO_COLOR cloak = flash ? col(255, 255, 255) : col(110, 78, 52);
    float bob = std::fabs(std::sin(t * 14)) * 3;
    al_draw_filled_ellipse(s.x, s.y + r, r * 0.9f, r * 0.35f, col(0, 0, 0, static_cast<int>(80 * alpha)));
    al_draw_filled_circle(s.x + 7, s.y - 4 - bob, 8, fade(col(220, 180, 60), alpha));   // 金幣袋
    al_draw_filled_rounded_rectangle(s.x - 8, s.y - 6 - bob, s.x + 8, s.y + r - 2, 4, 4, fade(cloak, alpha));
    al_draw_filled_circle(s.x, s.y - 10 - bob, 8, fade(col(70, 50, 36), alpha));        // 兜帽
    al_draw_filled_circle(s.x - 3, s.y - 10 - bob, 1.6f, fade(col(255, 255, 255), alpha));
    al_draw_filled_circle(s.x + 3, s.y - 10 - bob, 1.6f, fade(col(255, 255, 255), alpha));
}

}  // namespace

void Enemy::drawWith(const Camera& cam, float alphaMul) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = alphaMul, scale = 1.0f;
    if (dyingTime_ >= 0) {
        float t = dyingTime_ / deathDuration_;
        alpha *= 1.0f - t;
        scale = 1.0f + t * 0.6f;
    }
    if (spawnTime_ > 0) {   // 從地面冒出來：地上先出現紫色裂縫，身體由下往上浮出
        float k = spawnTime_ / kSpawnTime;   // 1 → 0
        al_draw_filled_ellipse(s.x, s.y + radius, radius * 1.4f, radius * 0.5f, col(40, 10, 60, static_cast<int>(200 * alphaMul)));
        al_draw_ellipse(s.x, s.y + radius, radius * 1.4f, radius * 0.5f, col(170, 110, 255, static_cast<int>(220 * k * alphaMul)), 2);
        s.y += radius * 1.2f * k;
        alpha *= 1.0f - k;
        scale *= 1.0f - 0.4f * k;
    }
    const bool windup = lunge_ == Lunge::Windup;
    if (windup) {   // 蓄力：左右發抖
        s.x += std::sin(anim_ * 70) * 2.5f;
    }
    bool flash = hitFlash_ > 0;
    // 有圖就畫圖（wisp.png、elite.png、bat.png、thief.png，1 列動畫，面向左邊時翻轉）
    const char* spriteName = kind == EnemyKind::Wisp ? "wisp" : kind == EnemyKind::Elite ? "elite"
                           : kind == EnemyKind::Bat ? "bat" : kind == EnemyKind::Thief ? "thief" : nullptr;
    // 像素圖放大 2 倍：鬼火、蝙蝠、小偷每格 16px → 32；精英怪 24px → 48
    float spriteH = (kind == EnemyKind::Elite ? 48.0f : 32.0f) * scale;
    if (spriteName && sprite::draw(spriteName, 1, 0, anim_, 8.0f, s.x, s.y + radius * scale + 3,
                                   spriteH, {alpha, face_.x < 0, flash, 1.0f}))
        return;
    switch (kind) {
    case EnemyKind::Wisp:
    case EnemyKind::Elite: {
        const bool elite = kind == EnemyKind::Elite;
        if (lunge_ == Lunge::Dash) {   // 衝刺：身後兩個殘影
            for (int i = 2; i >= 1; --i) {
                Vec2 g = s - lungeDir_ * (radius * 1.1f * i);
                drawWisp(g, radius * scale, anim_, alpha * (0.35f - 0.12f * i), false, elite, face_, true);
            }
        }
        drawWisp(s, radius * scale, anim_, alpha, flash, elite, face_, windup || lunge_ == Lunge::Dash);
        break;
    }
    case EnemyKind::Bat:   drawBat(s, radius * scale, anim_, alpha, flash); break;
    case EnemyKind::Thief: drawThief(s, radius * scale, anim_, alpha, flash); break;
    case EnemyKind::Archer:   // 子類別自己畫
    case EnemyKind::Bug:
    case EnemyKind::Boss:  break;
    }
}

void Enemy::drawGlow(const Camera& cam) const {
    if (!active() || spawning()) return;
    Vec2 s = cam.toScreen(pos);
    if (lunge_ == Lunge::Windup) s.x += std::sin(anim_ * 70) * 2.5f;
    switch (kind) {
    case EnemyKind::Wisp:
    case EnemyKind::Elite: {
        // 只有眼睛會在黑暗中發光（黃色），身體不發光 → 不會和魂珠的藍光搞混
        s.y += std::sin(anim_ * 4) * 2;
        s.x += face_.x * radius * 0.18f;
        s.y += face_.y * radius * 0.10f;
        float r = radius;
        const bool angry = lunge_ != Lunge::None;   // 要撲過來了：眼睛變紅、變大
        ALLEGRO_COLOR eye = angry ? col(255, 70, 50) : (kind == EnemyKind::Elite ? col(255, 240, 120) : col(255, 225, 90));
        if (angry) r *= 1.15f;
        al_draw_filled_ellipse(s.x - r * 0.38f, s.y - r * 0.12f, r * 0.2f, r * 0.13f, eye);
        al_draw_filled_ellipse(s.x + r * 0.38f, s.y - r * 0.12f, r * 0.2f, r * 0.13f, eye);
        al_draw_filled_circle(s.x - r * 0.33f, s.y - r * 0.1f, r * 0.07f, col(150, 20, 20));
        al_draw_filled_circle(s.x + r * 0.33f, s.y - r * 0.1f, r * 0.07f, col(150, 20, 20));
        break;
    }
    case EnemyKind::Bat: {
        float ey = sprite::has("bat") ? s.y - 5 : s.y - 1;
        al_draw_filled_circle(s.x - 3, ey, 1.8f, col(255, 60, 60));
        al_draw_filled_circle(s.x + 3, ey, 1.8f, col(255, 60, 60));
        break;
    }
    case EnemyKind::Thief: {
        // 頭上的「$」標記 + 剩餘時間倒數圈：讓玩家一眼知道「這隻要追、而且有時限」
        al_draw_filled_circle(s.x + 7, s.y - 4, 3, col(255, 220, 90, 220));
        float k = lifeMax > 0 ? lifeLimit / lifeMax : 0;
        float y = s.y - 34;
        bool hurry = k < 0.3f && std::fmod(anim_, 0.4f) < 0.2f;
        al_draw_filled_circle(s.x, y, 11, col(40, 30, 10, 200));
        al_draw_arc(s.x, y, 11, -PI / 2, 2 * PI * k, hurry ? col(255, 90, 60) : col(255, 210, 70), 3);
        al_draw_line(s.x, y - 7, s.x, y + 7, col(255, 225, 110), 1.5f);
        al_draw_arc(s.x, y - 2.5f, 3.5f, PI * 0.1f, -PI * 1.3f, col(255, 225, 110), 2);
        al_draw_arc(s.x, y + 2.5f, 3.5f, PI * 1.1f, -PI * 1.3f, col(255, 225, 110), 2);
        break;
    }
    case EnemyKind::Archer:
    case EnemyKind::Bug:
    case EnemyKind::Boss:
        break;
    }
}
