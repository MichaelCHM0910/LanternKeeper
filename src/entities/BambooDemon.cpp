#include "entities/BambooDemon.h"

#include "core/Camera.h"
#include "core/Game.h"
#include "core/Sprites.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

using draw::col;
using draw::fade;

namespace {
constexpr float kSpinMaxTime = 1.8f;
constexpr float kStunTime = 2.0f;
constexpr float kRainDelay = 1.1f;     // 預警圈出現到竹子落地
constexpr float kRainRadius = 46.0f;
constexpr float kRainDamage = 16.0f;
float rnd(float a, float b) { return a + (b - a) * static_cast<float>(std::rand() % 1000) / 1000.0f; }
}  // namespace

BambooDemon::BambooDemon(Vec2 p) : Boss(p) {
    hp = maxHp = 1100;
    speed = 85;
    radius = 34;
    contactDamage = 16;
    flying = false;   // 會被竹叢擋住 → 旋轉衝撞撞到竹叢就會暈
    deathDuration_ = 2.4f;
}

namespace {
float spinSpeed(int phase) { return phase == 1 ? 470.0f : 540.0f; }    // 旋轉衝撞的速度
float spinWindup(int phase) { return phase == 1 ? 0.95f : 0.75f; }     // 蓄力（預警）時間
}  // namespace

void BambooDemon::enter(Level& level, State s) {
    state_ = s;
    t_ = 0.0f;
    Player& p = level.player();
    switch (s) {
    case State::Walk:
        if (cycle_ == 0 && phase_ == 1) level.game().audio().playSfx("boss_roar");
        break;
    case State::RainWindup: {
        // 一次排好所有落竹：主角腳下一個 + 主角附近幾個（第二階段再加一圈落在自己周圍）
        level.addHazard(p.pos, kRainDelay, kRainRadius, kRainDamage, HazardLook::Bamboo);
        int around = phase_ == 1 ? 4 : 5;
        for (int i = 0; i < around; ++i) {
            Vec2 q = p.pos + fromAngle(rnd(0, 2 * PI)) * rnd(70, 160);
            if (!level.map().solidAt(q)) level.addHazard(q, kRainDelay + 0.12f * (i + 1), kRainRadius, kRainDamage, HazardLook::Bamboo);
        }
        if (phase_ == 2) {
            for (int i = 0; i < 6; ++i) {
                Vec2 q = pos + fromAngle(i * PI / 3 + rnd(0, 0.5f)) * 140.0f;
                if (!level.map().solidAt(q)) level.addHazard(q, kRainDelay + 0.3f, kRainRadius, kRainDamage, HazardLook::Bamboo);
            }
        }
        level.fx().shake(0.2f);
        break;
    }
    case State::Spin:
        level.game().audio().playSfx("dash");
        break;
    case State::Stunned:
        level.fx().shake(0.7f);
        level.fx().burst(pos, col(140, 210, 100), 40, 260, 0.7f, 5);
        level.fx().ring(pos, 20, 200, 0.5f, col(220, 255, 180), 8);
        level.hitStop(0.06f);
        if (!stunHintShown_) {
            stunHintShown_ = true;
            level.showBanner("竹林大妖撞暈了！", "暈眩 2 秒：這段時間受到的傷害是 2 倍，快攻擊！");
        }
        break;
    case State::PhaseChange:
        level.fx().shake(1.0f);
        level.fx().ring(pos, 20, 420, 0.9f, col(230, 200, 80), 14);
        level.fx().burst(pos, col(220, 180, 70), 60, 320, 1.0f, 5);
        level.flashScreen(col(220, 255, 160), 0.4f);
        level.showBanner("竹林大妖狂亂了！", "第二階段：落竹變多，旋轉時會追著你轉");
        level.game().audio().playSfx("boss_roar");
        break;
    default:
        break;
    }
}

void BambooDemon::update(Level& level, float dt) {
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;
    if (dyingTime_ >= 0) {   // 死亡：葉子散落、慢慢倒下
        dyingTime_ += dt;
        if (static_cast<int>(dyingTime_ * 30) % 2 == 0)
            level.fx().emit(pos + Vec2{rnd(-40, 40), rnd(-80, 10)}, {rnd(-60, 60), rnd(-120, -40)}, col(150, 220, 110), 1.0f, 4);
        if (dyingTime_ >= deathDuration_) alive = false;
        return;
    }
    t_ += dt;
    Player& p = level.player();
    Vec2 toPlayer = (p.pos - pos).normalized();
    contactDamage = state_ == State::Spin ? 22.0f : (state_ == State::Rise || state_ == State::Stunned ? 0.0f : 16.0f);

    // 身邊一直飄落的竹葉（第二階段是枯黃色）
    leafTimer_ -= dt;
    if (leafTimer_ <= 0) {
        leafTimer_ = state_ == State::Spin ? 0.02f : 0.08f;
        ALLEGRO_COLOR c = phase_ == 1 ? col(130, 200, 100) : col(220, 180, 70);
        level.fx().emit(pos + Vec2{rnd(-40, 40), rnd(-90, -20)}, {rnd(-40, 40), rnd(20, 60)}, c, 0.9f, 3);
    }

    switch (state_) {
    case State::Rise:
        level.fx().shake(0.04f);
        if (static_cast<int>(t_ * 60) % 3 == 0)
            level.fx().emit(pos + fromAngle(rnd(0, 2 * PI)) * 60.0f, {0, -200}, col(150, 230, 110), 0.7f, 4);
        if (t_ >= kRiseTime) {
            level.fx().ring(pos, 20, 360, 0.8f, col(170, 240, 130), 12);
            level.fx().shake(0.8f);
            enter(level, State::Walk);
        }
        break;

    case State::Walk: {
        // 離主角很遠時走快一點追上來；夠近了才出招（不然會隔著竹叢一直撞牆、或在很遠的地方落竹）
        float d = dist(pos, p.pos);
        float spd = speed * (phase_ == 2 ? 1.3f : 1.0f) * (d > 450.0f ? 1.8f : 1.0f);
        moveBy(level, chaseDir(level) * spd * dt);
        catchUp(level, dt);
        aim_ = toPlayer;
        if (t_ >= (phase_ == 1 ? 1.8f : 1.2f) && d < 480.0f) {
            bool spin = cycle_ % 2 == 1 && d < 380.0f;   // 旋轉衝撞只在比較近的時候用
            enter(level, spin ? State::SpinWindup : State::RainWindup);
            ++cycle_;
        }
        break;
    }

    case State::RainWindup:
        if (t_ >= 0.7f) {
            recoverTime_ = 0.6f;
            enter(level, State::Recover);
        }
        break;

    case State::SpinWindup:
        if (t_ < spinWindup(phase_) * 0.65f) aim_ = toPlayer;   // 前段瞄準，之後鎖定
        spinAngle_ += dt * 6 * (t_ / spinWindup(phase_));
        if (t_ >= spinWindup(phase_)) enter(level, State::Spin);
        break;

    case State::Spin: {
        spinAngle_ += dt * 22;
        if (phase_ == 2) {   // 第二階段：慢慢轉向主角（每秒最多 0.8 弧度）
            float diff = std::remainder(angleOf(toPlayer) - angleOf(aim_), 2 * PI);
            aim_ = fromAngle(angleOf(aim_) + std::clamp(diff, -0.8f * dt, 0.8f * dt));
        }
        Vec2 before = pos;
        float step = spinSpeed(phase_) * dt;
        moveBy(level, aim_ * step);
        if (dist(before, pos) < step * 0.5f) {   // 幾乎沒前進 = 撞到竹叢
            level.game().audio().playSfx("rock");
            level.game().audio().playSfx("stun");
            enter(level, State::Stunned);
            break;
        }
        if (t_ >= kSpinMaxTime) {
            recoverTime_ = 0.9f;
            enter(level, State::Recover);
        }
        break;
    }

    case State::Stunned:
        if (t_ >= kStunTime) enter(level, State::Walk);
        break;

    case State::Recover:
        if (t_ >= recoverTime_) enter(level, State::Walk);
        break;

    case State::PhaseChange:
        if (static_cast<int>(t_ / 0.4f) != static_cast<int>((t_ - dt) / 0.4f)) {
            level.fx().ring(pos, 30, 300, 0.7f, col(230, 200, 80), 8);
            level.fx().shake(0.3f);
        }
        if (t_ >= 1.6f) enter(level, State::Walk);
        break;
    }
}

void BambooDemon::takeHit(Level& level, float dmg, Vec2, float) {
    if (!active() || invulnerable()) return;
    if (state_ == State::Stunned) dmg *= 2.0f;   // 弱點時間
    float shown = std::min(dmg, hp);
    hp -= dmg;
    hitFlash_ = 0.08f;
    level.fx().number(pos - Vec2{0, 70}, static_cast<int>(std::round(shown)),
                      state_ == State::Stunned ? col(255, 240, 90) : col(255, 200, 120));
    level.game().audio().playSfx("hit", 0.5f);
    if (hp <= 0) {
        hp = 0;
        startDying(level, true);
    } else if (phase_ == 1 && hp <= maxHp * 0.5f) {
        phase_ = 2;
        enter(level, State::PhaseChange);
    }
}

// ============================================================
//  繪製
// ============================================================
void BambooDemon::drawTelegraph(const Camera& cam) const {
    if (!active()) return;
    Vec2 s = cam.toScreen(pos);
    if (state_ == State::Rise) {   // 地面裂開、竹筍一根根竄出來
        float k = std::min(1.0f, t_ / 1.5f);
        al_draw_filled_circle(s.x, s.y + 20, 95 * k, col(30, 60, 30, 110));
        al_draw_circle(s.x, s.y + 20, 95 * k, col(150, 230, 110, 200), 3);
        for (int i = 0; i < 10; ++i) {
            Vec2 b = s + Vec2{0, 20} + fromAngle(i * 0.628f + 0.2f) * (60 + (i % 3) * 14.0f) * k;
            float h = 50 * std::min(1.0f, std::max(0.0f, t_ - 0.15f * i) / 0.5f);
            al_draw_filled_triangle(b.x - 6, b.y, b.x + 6, b.y, b.x, b.y - h, col(90, 160, 70));
        }
    } else if (state_ == State::SpinWindup) {
        // 衝撞路線：一條寬帶 + 流動的箭頭（和守墓人的衝刺預警一樣的語言）
        float k = std::min(1.0f, t_ / spinWindup(phase_));
        float len = spinSpeed(phase_) * kSpinMaxTime * 0.6f;
        Vec2 e = s + aim_ * len, side{-aim_.y, aim_.x};
        al_draw_line(s.x, s.y, e.x, e.y, col(255, 60, 30, static_cast<int>(40 + 80 * k)), radius * 2);
        al_draw_line(s.x + side.x * radius, s.y + side.y * radius, e.x + side.x * radius, e.y + side.y * radius, col(255, 140, 90, 200), 2);
        al_draw_line(s.x - side.x * radius, s.y - side.y * radius, e.x - side.x * radius, e.y - side.y * radius, col(255, 140, 90, 200), 2);
        for (int i = 0; i < 6; ++i) {
            float d = std::fmod(t_ * 450 + i * len / 6, len);
            Vec2 c = s + aim_ * d;
            Vec2 tip = c + aim_ * 12, l = c - aim_ * 4 + side * 14, r = c - aim_ * 4 - side * 14;
            al_draw_line(l.x, l.y, tip.x, tip.y, col(255, 230, 200, 220), 3);
            al_draw_line(r.x, r.y, tip.x, tip.y, col(255, 230, 200, 220), 3);
        }
    } else if (state_ == State::Stunned) {   // 暈眩：腳下黃色的「弱點」圈
        float pulse = 0.5f + 0.5f * std::sin(anim_ * 10);
        al_draw_circle(s.x, s.y + 20, 60 + pulse * 6, col(255, 230, 80, 200), 4);
    }
}

void BambooDemon::drawBody(Vec2 s, float alpha, bool flash) const {
    const bool p2 = phase_ == 2;
    ALLEGRO_COLOR stalk = flash ? col(255, 255, 255) : (p2 ? col(150, 140, 60) : col(70, 130, 62));
    ALLEGRO_COLOR stalkLit = flash ? col(255, 255, 255) : (p2 ? col(200, 190, 90) : col(120, 180, 96));
    ALLEGRO_COLOR node = p2 ? col(90, 80, 30) : col(36, 70, 36);
    ALLEGRO_COLOR leaf = p2 ? col(220, 150, 60) : col(80, 150, 70);
    float bob = std::sin(anim_ * 2.2f) * 3;
    float y = s.y + bob;
    // 有 bamboo_demon.png 就畫圖（2 列：平常、旋轉衝撞）
    bool spinning = state_ == State::Spin || state_ == State::SpinWindup;
    if (sprite::draw("bamboo_demon", 2, spinning ? 1 : 0, anim_, spinning ? 14.0f : 6.0f, s.x, y + 34, 128,
                     {alpha, aim_.x < 0, flash, p2 ? 0.85f : 1.0f}))
        return;

    if (state_ == State::Spin || state_ == State::SpinWindup) {
        // 旋轉：竹子往外放射、繞著中心轉（蓄力時慢、衝撞時快）
        float a0 = spinAngle_;
        for (int i = 0; i < 8; ++i) {
            Vec2 d = fromAngle(a0 + i * PI / 4);
            Vec2 p0 = Vec2{s.x, y - 20} + d * 10, p1 = Vec2{s.x, y - 20} + d * 52;
            al_draw_line(p0.x, p0.y, p1.x, p1.y, fade(stalk, alpha), 9);
            al_draw_line(p0.x, p0.y, p1.x, p1.y, fade(stalkLit, alpha), 3);
            Vec2 tip = p1 + d * 6;
            al_draw_filled_triangle(tip.x, tip.y, p1.x + d.y * 9, p1.y - d.x * 9, p1.x - d.y * 9, p1.y + d.x * 9, fade(leaf, alpha));
        }
        if (state_ == State::Spin)
            for (int i = 0; i < 3; ++i)   // 旋風的弧線
                al_draw_arc(s.x, y - 20, 58 + i * 8, a0 * 1.3f + i, 2.2f, col(220, 255, 200, 110 - i * 30), 3);
    } else {
        // 身體：一束粗竹子（中間高、兩邊低），每根都有竹節
        for (int i = -3; i <= 3; ++i) {
            float x = s.x + i * 9.0f;
            float top = y - 70 + std::abs(i) * 9.0f + std::sin(anim_ * 3 + i) * 2;
            al_draw_filled_rounded_rectangle(x - 5, top, x + 5, y + 30, 3, 3, fade(stalk, alpha));
            al_draw_line(x - 3, top + 2, x - 3, y + 28, fade(stalkLit, alpha), 1.5f);
            for (float ny = top + 16; ny < y + 28; ny += 18) al_draw_line(x - 5, ny, x + 5, ny, fade(node, alpha), 2);
        }
        // 手臂：兩根斜斜的竹子（落竹時舉高）
        float raise = state_ == State::RainWindup ? -40.0f : 0.0f;
        for (int side = -1; side <= 1; side += 2) {
            Vec2 a{s.x + side * 26.0f, y - 30}, b{s.x + side * 58.0f, y + 6 + raise + std::sin(anim_ * 3 + side) * 4};
            al_draw_line(a.x, a.y, b.x, b.y, fade(stalk, alpha), 8);
            al_draw_filled_triangle(b.x, b.y - 10, b.x + side * 16, b.y - 2, b.x, b.y + 8, fade(leaf, alpha));
        }
    }
    // 頭：一圈放射狀的竹葉（鬃毛）+ 白色的妖怪面具
    float hy = y - 78;
    if (state_ == State::Spin || state_ == State::SpinWindup) hy = y - 22;
    for (int i = 0; i < 9; ++i) {
        Vec2 d = fromAngle(-PI + i * PI / 8 + std::sin(anim_ * 2 + i) * 0.08f);
        Vec2 tip{s.x + d.x * 40, hy + d.y * 34};
        al_draw_filled_triangle(s.x + d.y * 8, hy - d.x * 8, s.x - d.y * 8, hy + d.x * 8, tip.x, tip.y, fade(leaf, alpha));
    }
    ALLEGRO_COLOR mask = flash ? col(255, 255, 255) : col(236, 230, 214);
    al_draw_filled_ellipse(s.x, hy, 19, 22, fade(mask, alpha));
    al_draw_ellipse(s.x, hy, 19, 22, fade(col(60, 50, 40), alpha), 2);
    // 紅色的面紋 + 斜斜的眼縫（眼睛在 drawGlow）+ 獠牙嘴
    ALLEGRO_COLOR red = fade(col(200, 40, 40), alpha);
    al_draw_line(s.x - 12, hy - 14, s.x - 4, hy - 8, red, 3);
    al_draw_line(s.x + 12, hy - 14, s.x + 4, hy - 8, red, 3);
    al_draw_line(s.x, hy - 20, s.x, hy - 12, red, 3);
    ALLEGRO_COLOR slit = fade(col(20, 16, 14), alpha);
    al_draw_filled_triangle(s.x - 13, hy - 6, s.x - 3, hy - 2, s.x - 12, hy + 1, slit);
    al_draw_filled_triangle(s.x + 13, hy - 6, s.x + 3, hy - 2, s.x + 12, hy + 1, slit);
    al_draw_filled_rectangle(s.x - 8, hy + 8, s.x + 8, hy + 13, slit);
    al_draw_filled_triangle(s.x - 7, hy + 8, s.x - 3, hy + 8, s.x - 5, hy + 15, fade(mask, alpha));
    al_draw_filled_triangle(s.x + 7, hy + 8, s.x + 3, hy + 8, s.x + 5, hy + 15, fade(mask, alpha));
    if (p2) {   // 第二階段：面具裂開
        al_draw_line(s.x + 4, hy - 21, s.x + 9, hy - 4, fade(col(255, 120, 50), alpha), 2);
        al_draw_line(s.x + 9, hy - 4, s.x + 5, hy + 6, fade(col(255, 120, 50), alpha), 2);
    }
    if (state_ == State::Stunned) {   // 頭上轉圈的星星
        for (int i = 0; i < 3; ++i) {
            Vec2 c{s.x + std::cos(anim_ * 5 + i * 2.1f) * 26, hy - 30 + std::sin(anim_ * 5 + i * 2.1f) * 8};
            for (int k = 0; k < 5; ++k) {
                Vec2 a = c + fromAngle(-PI / 2 + k * 2 * PI / 5) * 7, b = c + fromAngle(-PI / 2 + (k + 2) * 2 * PI / 5) * 7;
                al_draw_line(a.x, a.y, b.x, b.y, col(255, 235, 90), 2);
            }
        }
    }
}

void BambooDemon::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = 1.0f, sink = 0.0f;
    if (state_ == State::Rise) {
        float k = std::min(1.0f, std::max(0.0f, (t_ - 0.6f) / (kRiseTime - 1.0f)));
        alpha = k;
        sink = (1.0f - k) * 60;
    }
    if (dyingTime_ >= 0) {
        float k = dyingTime_ / deathDuration_;
        alpha = 1.0f - k;
        sink = k * 30;   // 慢慢垮下去
    }
    al_draw_filled_ellipse(s.x, s.y + 32, 46, 13, col(0, 0, 0, static_cast<int>(110 * alpha)));
    if (dyingTime_ < 0) {
        float pulse = 0.5f + 0.5f * std::sin(anim_ * 4);
        ALLEGRO_COLOR aura = phase_ == 1 ? col(120, 220, 90, static_cast<int>(45 * alpha)) : col(240, 190, 60, static_cast<int>(60 * alpha));
        al_draw_filled_ellipse(s.x, s.y + 30, 58 + pulse * 6, 18 + pulse * 2, aura);
    }
    drawBody({s.x, s.y + sink}, alpha, hitFlash_ > 0);
}

void BambooDemon::drawGlow(const Camera& cam) const {
    if (!alive || state_ == State::Stunned) return;   // 暈眩時眼睛不發光（昏過去了）
    Vec2 s = cam.toScreen(pos);
    float y = s.y + std::sin(anim_ * 2.2f) * 3;
    const bool spin = state_ == State::Spin || state_ == State::SpinWindup;
    const bool pixel = sprite::has("bamboo_demon", 2);   // 像素圖：面具在身體中間
    float hy = spin ? y - 22 : (pixel ? y - 26 : y - 78);
    float ex = pixel && !spin ? 12.0f : 8.0f;
    float a = 1.0f;
    if (dyingTime_ >= 0) a = 1.0f - dyingTime_ / deathDuration_;
    if (state_ == State::Rise) a = std::min(1.0f, std::max(0.0f, (t_ - 1.2f) / 1.0f));
    ALLEGRO_COLOR eye = phase_ == 1 ? col(255, 230, 80) : col(255, 90, 40);
    al_draw_filled_circle(s.x - ex, hy - 3, 6, fade(eye, 0.25f * a));
    al_draw_filled_circle(s.x + ex, hy - 3, 6, fade(eye, 0.25f * a));
    al_draw_filled_circle(s.x - ex, hy - 3, 2.5f, fade(eye, a));
    al_draw_filled_circle(s.x + ex, hy - 3, 2.5f, fade(eye, a));
}
