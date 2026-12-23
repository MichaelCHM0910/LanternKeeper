#include "entities/Player.h"

#include "core/Camera.h"
#include "core/Sprites.h"
#include "core/Game.h"
#include "core/Input.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>

using draw::col;
using draw::fade;

Player::Player() { radius = 11; }

void Player::handleInput(const Input& in) {
    Vec2 d;
    if (in.down(ALLEGRO_KEY_W) || in.down(ALLEGRO_KEY_UP)) d.y -= 1;
    if (in.down(ALLEGRO_KEY_S) || in.down(ALLEGRO_KEY_DOWN)) d.y += 1;
    if (in.down(ALLEGRO_KEY_A) || in.down(ALLEGRO_KEY_LEFT)) d.x -= 1;
    if (in.down(ALLEGRO_KEY_D) || in.down(ALLEGRO_KEY_RIGHT)) d.x += 1;
    moveDir = d.normalized();
    wantDash_ = in.pressed(ALLEGRO_KEY_SPACE);
}

Weapon* Player::weapon(WeaponType t) const {
    for (const auto& w : weapons)
        if (w->type() == t) return w.get();
    return nullptr;
}

int Player::maxWeaponLevel() const {
    int m = 0;
    for (const auto& w : weapons) m = std::max(m, w->level());
    return m;
}

void Player::update(Level& level, float dt) {
    anim_ += dt;
    dashCd.update(dt);
    if (hurtTime_ > 0) hurtTime_ -= dt;
    if (reviveTime_ > 0) reviveTime_ -= dt;
    if (dead()) {
        deathTime += dt;
        return;
    }

    if (wantDash_ && dashCd.ready() && !dashing()) {
        dashCd.trigger();
        dashTime_ = 0.18f;
        dashDir_ = moveDir.lengthSq() > 0 ? moveDir : facing;
        level.fx().burst(pos, col(255, 220, 150), 10, 120, 0.3f, 3);
        level.game().audio().playSfx("dash");
    }
    if (moveDir.lengthSq() > 0) facing = moveDir;

    Vec2 vel = dashing() ? dashDir_ * 560.0f : moveDir * speed;
    pos = level.map().moveCircle(pos, radius, vel * dt);

    if (dashing()) {
        dashTime_ -= dt;
        trail_.push_back(pos);
        if (trail_.size() > 8) trail_.pop_front();
    } else if (!trail_.empty()) {
        trail_.pop_front();
    }

    for (auto& w : weapons) w->update(level, *this, dt);
}

void Player::walk(const TileMap& map, float dt) {
    anim_ += dt;
    if (moveDir.lengthSq() > 0) facing = moveDir;
    pos = map.moveCircle(pos, radius, moveDir * speed * dt);
}

void Player::takeDamage(Level& level, float dmg) {
    if (invulnerable()) return;
    hp = std::max(0.0f, hp - dmg);
    hurtTime_ = 0.7f;
    level.fx().shake(0.3f);
    level.fx().number(pos - Vec2{0, 24}, static_cast<int>(dmg), col(255, 90, 90));
    level.game().audio().playSfx("hurt");
    if (dead() && revives > 0) {   // 不滅燈油：燈火重燃，回復一半 HP + 2 秒無敵
        --revives;
        hp = maxHp * 0.5f;
        reviveTime_ = 2.0f;
        level.onPlayerRevived();
        return;
    }
    if (dead()) {
        deathTime = 0;
        level.fx().burst(pos, col(255, 200, 120), 40, 200, 1.0f, 4);
        level.fx().shake(0.6f);
    }
}

namespace {
// 手上燈籠的顏色隨最高武器等級改變：橙 → 藍 → 紫
ALLEGRO_COLOR lanternColor(int maxLv) {
    if (maxLv >= 5) return col(200, 120, 255);
    if (maxLv >= 3) return col(110, 190, 255);
    return col(255, 180, 70);
}
}  // namespace

void Player::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = 1.0f;
    if (dead()) {
        alpha = std::max(0.0f, 1.0f - deathTime / 1.2f);
        s.y += deathTime * 8;
    } else if (hurtTime_ > 0 && std::fmod(hurtTime_, 0.12f) < 0.06f) {
        return;   // 受傷無敵時閃爍
    }

    if (reviveTime_ > 0) {   // 復活的金色光圈
        float k = std::min(1.0f, reviveTime_);
        al_draw_circle(s.x, s.y - 2, 22 + std::sin(anim_ * 10) * 3, col(255, 220, 120, static_cast<int>(200 * k)), 3);
        al_draw_filled_circle(s.x, s.y - 2, 26, col(255, 210, 120, static_cast<int>(50 * k)));
    }

    // 衝刺殘影
    for (size_t i = 0; i < trail_.size(); ++i) {
        Vec2 t = cam.toScreen(trail_[i]);
        float k = static_cast<float>(i + 1) / trail_.size();
        al_draw_filled_rounded_rectangle(t.x - 8, t.y - 8, t.x + 8, t.y + 10, 4, 4, col(255, 210, 150, static_cast<int>(70 * k)));
    }

    bool moving = moveDir.lengthSq() > 0 && !dead();
    float bob = moving ? std::sin(anim_ * 14) * 1.5f : std::sin(anim_ * 3) * 0.5f;
    float step = moving ? std::sin(anim_ * 14) : 0.0f;
    bool flash = hurtTime_ > 0.55f;

    ALLEGRO_COLOR cloak = flash ? col(255, 255, 255) : col(52, 70, 120);
    ALLEGRO_COLOR skin = flash ? col(255, 255, 255) : col(240, 205, 170);
    ALLEGRO_COLOR hat = flash ? col(255, 255, 255) : col(170, 140, 80);
    ALLEGRO_COLOR leg = col(40, 40, 52);

    // 四方向：以 x、y 哪個分量比較大決定面向
    bool sideways = std::fabs(facing.x) > std::fabs(facing.y);
    int dirX = facing.x >= 0 ? 1 : -1;
    bool facingUp = !sideways && facing.y < 0;

    al_draw_filled_ellipse(s.x, s.y + 13, 11, 4, col(0, 0, 0, static_cast<int>(90 * alpha)));
    // 有 player.png 就畫圖：4 列 = 下、左、右、上；停下來時固定第一格
    int row = facingUp ? 3 : (sideways ? (dirX < 0 ? 1 : 2) : 0);
    bool sprite = sprite::draw("player", 4, row, moving ? anim_ : 0.0f, 8.0f, s.x, s.y + 15, 48,
                               {alpha, false, flash, 1.0f});
    if (!sprite) {
    // 腳
    al_draw_filled_rectangle(s.x - 6, s.y + 6 + step * 2, s.x - 2, s.y + 13, fade(leg, alpha));
    al_draw_filled_rectangle(s.x + 2, s.y + 6 - step * 2, s.x + 6, s.y + 13, fade(leg, alpha));
    // 斗篷
    al_draw_filled_rounded_rectangle(s.x - 9, s.y - 6 + bob, s.x + 9, s.y + 9 + bob, 4, 4, fade(cloak, alpha));
    // 頭
    al_draw_filled_circle(s.x, s.y - 12 + bob, 7.5f, fade(skin, alpha));
    if (!facingUp) {
        ALLEGRO_COLOR eye = fade(col(30, 30, 40), alpha);
        if (sideways) {
            al_draw_filled_circle(s.x + dirX * 3.5f, s.y - 12 + bob, 1.4f, eye);
        } else {
            al_draw_filled_circle(s.x - 3, s.y - 12 + bob, 1.4f, eye);
            al_draw_filled_circle(s.x + 3, s.y - 12 + bob, 1.4f, eye);
        }
    }
    // 斗笠
    al_draw_filled_triangle(s.x - 13, s.y - 15 + bob, s.x + 13, s.y - 15 + bob, s.x, s.y - 25 + bob, fade(hat, alpha));
    }

    // 手上的燈籠（面向左邊就拿在左手）
    float hx = s.x + (sideways ? dirX * 12.0f : 11.0f);
    float hy = s.y + 2 + bob;
    ALLEGRO_COLOR lc = lanternColor(maxWeaponLevel());
    al_draw_line(hx, hy - 9, hx, hy - 5, fade(col(60, 50, 40), alpha), 1.5f);
    al_draw_filled_circle(hx, hy, 9, fade(lc, 0.25f * alpha));
    al_draw_filled_rounded_rectangle(hx - 4, hy - 5, hx + 4, hy + 5, 2, 2, fade(lc, alpha));
    al_draw_filled_rectangle(hx - 2, hy - 2, hx + 2, hy + 2, fade(col(255, 250, 220), alpha));
}
