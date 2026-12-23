#include "entities/LavaGolem.h"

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

namespace {
constexpr float kWaveSpeed = 300.0f;
constexpr float kWaveMax = 470.0f;
constexpr float kWaveBand = 18.0f;     // 波的「厚度」（一半）
constexpr float kWaveDamage = 18.0f;
constexpr int kFireCount = 12;         // 一圈幾顆火球
constexpr float kFireSpeed = 175.0f;
constexpr float kFireDamage = 12.0f;
float rnd(float a, float b) { return a + (b - a) * static_cast<float>(std::rand() % 1000) / 1000.0f; }
}  // namespace

LavaGolem::LavaGolem(Vec2 p) : Boss(p) {
    hp = maxHp = 1500;
    speed = 52;
    radius = 38;
    contactDamage = 18;
    flying = false;
    deathDuration_ = 2.6f;
}

void LavaGolem::enter(Level& level, State s) {
    state_ = s;
    t_ = 0.0f;
    switch (s) {
    case State::Walk:
        if (cycle_ == 0 && phase_ == 1) level.game().audio().playSfx("boss_roar");
        break;
    case State::Slam:
        // 砸地：放出震地波（第三階段連續兩圈）
        waves_.push_back({pos, 0.0f, 0.0f, false});
        if (phase_ == 3) waves_.push_back({pos, 0.0f, 0.45f, false});
        level.fx().shake(0.8f);
        level.fx().burst(pos + Vec2{0, 20}, col(255, 140, 50), 40, 260, 0.6f, 5);
        level.fx().burst(pos + Vec2{0, 20}, col(120, 100, 90), 20, 200, 0.6f, 4);
        level.hitStop(0.05f);
        level.game().audio().playSfx("rock");
        break;
    case State::Fire:
        volleysLeft_ = phase_ == 3 ? 3 : 2;
        break;
    case State::PhaseChange:
        level.fx().shake(1.0f);
        level.fx().ring(pos, 20, 460, 0.9f, col(255, 120, 40), 16);
        level.fx().burst(pos, col(255, 150, 60), 70, 340, 1.0f, 5);
        level.flashScreen(col(255, 120, 40), 0.5f);
        if (phase_ == 2) level.showBanner("熔岩巨像的核心燒得更旺了！", "第二階段：環狀火球，從火球的縫隙鑽過去");
        else level.showBanner("熔岩巨像狂暴了！", "最後階段：速度變快，震地波和火球輪流出現");
        level.game().audio().playSfx("boss_roar");
        break;
    default:
        break;
    }
}

void LavaGolem::fireRing(Level& level, float offset) {
    for (int i = 0; i < kFireCount; ++i) {
        Vec2 d = fromAngle(offset + i * 2 * PI / kFireCount);
        level.spawnProjectile(std::make_unique<EnemyShot>(EnemyShot::Look::Fireball, pos + d * 30.0f + Vec2{0, -30},
                                                          d * kFireSpeed, kFireDamage));
    }
    level.fx().ring(pos + Vec2{0, -30}, 10, 70, 0.3f, col(255, 200, 90), 6);
    level.fx().shake(0.25f);
    level.game().audio().playSfx("flame");
}

void LavaGolem::update(Level& level, float dt) {
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;

    // 震地波就算 Boss 在換階段也會繼續擴散
    Player& p = level.player();
    float waveSpeed = phase_ == 3 ? kWaveSpeed * 1.25f : kWaveSpeed;
    for (auto& w : waves_) {
        if (w.delay > 0) {
            w.delay -= dt;
            continue;
        }
        w.r += waveSpeed * dt;
        float d = dist(w.center, p.pos);
        if (!w.hit && std::fabs(d - w.r) < kWaveBand + p.radius && !p.invulnerable() && dyingTime_ < 0) {
            w.hit = true;
            level.damagePlayer(kWaveDamage);
        }
    }
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [](const Shockwave& w) { return w.r > kWaveMax; }), waves_.end());

    if (dyingTime_ >= 0) {   // 死亡：裂開、冒出岩漿，最後碎掉
        dyingTime_ += dt;
        if (static_cast<int>(dyingTime_ * 30) % 2 == 0) {
            level.fx().burst(pos + Vec2{rnd(-30, 30), rnd(-60, 10)}, col(255, 140, 50), 3, 220, 0.8f, 4);
            level.fx().shake(0.1f);
        }
        if (dyingTime_ >= deathDuration_) {
            level.fx().burst(pos, col(110, 90, 80), 50, 320, 1.0f, 6);
            alive = false;
        }
        return;
    }
    t_ += dt;
    contactDamage = state_ == State::Rise ? 0.0f : 18.0f;

    emberTimer_ -= dt;   // 身上往上飄的火星
    if (emberTimer_ <= 0) {
        emberTimer_ = phase_ == 3 ? 0.02f : 0.05f;
        level.fx().emit(pos + Vec2{rnd(-34, 34), rnd(-70, 10)}, {rnd(-20, 20), rnd(-120, -60)},
                        std::rand() % 2 ? col(255, 120, 40) : col(255, 200, 90), 0.8f, phase_ == 3 ? 4.0f : 3.0f);
    }

    switch (state_) {
    case State::Rise:
        level.fx().shake(0.06f);
        if (static_cast<int>(t_ * 60) % 2 == 0)
            level.fx().emit(pos + fromAngle(rnd(0, 2 * PI)) * rnd(20, 80) + Vec2{0, 20}, {0, rnd(-260, -160)}, col(255, 150, 50), 0.7f, 5);
        if (t_ >= kRiseTime) {
            level.fx().ring(pos, 20, 380, 0.8f, col(255, 160, 60), 14);
            level.fx().shake(0.9f);
            enter(level, State::Walk);
        }
        break;

    case State::Walk: {
        float d = dist(pos, p.pos);
        float spd = speed * (phase_ == 3 ? 1.6f : (phase_ == 2 ? 1.2f : 1.0f)) * (d > 450.0f ? 1.9f : 1.0f);   // 太遠就加快追上
        moveBy(level, chaseDir(level) * spd * dt);
        catchUp(level, dt);
        if (static_cast<int>(anim_ * 2) != static_cast<int>((anim_ - dt) * 2)) level.fx().shake(0.08f);   // 每一步地面都在震
        float walkTime = phase_ == 1 ? 2.0f : (phase_ == 2 ? 1.6f : 0.9f);
        if (t_ >= walkTime && d < 520.0f) {   // 夠近才出招
            // 第一階段只會砸地；之後砸地和火球輪流
            bool fire = phase_ >= 2 && cycle_ % 2 == 1;
            enter(level, fire ? State::FireWindup : State::SlamWindup);
            ++cycle_;
        }
        break;
    }

    case State::SlamWindup:
        if (t_ >= 1.0f * windupScale()) enter(level, State::Slam);
        break;

    case State::Slam:
        if (t_ >= 0.25f) {
            recoverTime_ = phase_ == 3 ? 0.5f : 0.9f;
            enter(level, State::Recover);
        }
        break;

    case State::FireWindup:
        if (static_cast<int>(t_ * 60) % 2 == 0) {   // 核心聚熱：火星往胸口吸
            float a = rnd(0, 2 * PI);
            level.fx().emit(pos + Vec2{0, -30} + fromAngle(a) * 60.0f, fromAngle(a) * -140.0f, col(255, 220, 120), 0.4f, 3);
        }
        if (t_ >= 0.9f * windupScale()) enter(level, State::Fire);
        break;

    case State::Fire:
        // 每 0.4 秒一圈，每圈轉半格 → 縫隙會換位置，要邊走邊找空隙
        if (volleysLeft_ > 0 && t_ >= 0.4f * ((phase_ == 3 ? 3 : 2) - volleysLeft_)) {
            fireRing(level, (volleysLeft_ % 2) * PI / kFireCount);   // 和預警線的方向一致
            --volleysLeft_;
        }
        if (volleysLeft_ == 0 && t_ >= 0.9f) {
            recoverTime_ = phase_ == 3 ? 0.5f : 0.9f;
            enter(level, State::Recover);
        }
        break;

    case State::Recover:
        if (t_ >= recoverTime_) enter(level, State::Walk);
        break;

    case State::PhaseChange:
        if (static_cast<int>(t_ / 0.4f) != static_cast<int>((t_ - dt) / 0.4f)) {
            level.fx().ring(pos, 30, 320, 0.7f, col(255, 110, 40), 8);
            level.fx().shake(0.35f);
        }
        if (t_ >= 1.8f) enter(level, State::Walk);
        break;
    }
}

void LavaGolem::takeHit(Level& level, float dmg, Vec2, float) {
    if (!active() || invulnerable()) return;
    float shown = std::min(dmg, hp);
    hp -= dmg;
    hitFlash_ = 0.08f;
    level.fx().number(pos - Vec2{0, 80}, static_cast<int>(std::round(shown)), col(255, 200, 120));
    level.game().audio().playSfx("hit", 0.5f);
    if (hp <= 0) {
        hp = 0;
        startDying(level, true);
    } else if (phase_ == 1 && hp <= maxHp * 0.6f) {
        phase_ = 2;
        enter(level, State::PhaseChange);
    } else if (phase_ == 2 && hp <= maxHp * 0.25f) {
        phase_ = 3;
        enter(level, State::PhaseChange);
    }
}

// ============================================================
//  繪製
// ============================================================
void LavaGolem::drawTelegraph(const Camera& cam) const {
    // 震地波：一圈發光的裂地圓環
    for (const auto& w : waves_) {
        if (w.delay > 0) continue;
        Vec2 c = cam.toScreen(w.center);
        float a = 1.0f - w.r / kWaveMax;
        al_draw_circle(c.x, c.y, w.r, col(255, 90, 30, static_cast<int>(120 * a)), kWaveBand * 2);
        al_draw_circle(c.x, c.y, w.r, col(255, 220, 130, static_cast<int>(230 * a)), 4);
        for (int i = 0; i < 16; ++i) {   // 往外噴的碎石
            Vec2 q = c + fromAngle(i * PI / 8 + w.r * 0.01f) * w.r;
            al_draw_filled_circle(q.x, q.y - 6, 4, col(120, 96, 84, static_cast<int>(255 * a)));
        }
    }
    if (!active()) return;
    Vec2 s = cam.toScreen(pos);
    if (state_ == State::Rise) {   // 地面變成岩漿池，巨像從裡面爬出來
        float k = std::min(1.0f, t_ / 1.4f);
        float pulse = 0.5f + 0.5f * std::sin(t_ * 8);
        al_draw_filled_ellipse(s.x, s.y + 24, 100 * k, 40 * k, col(255, 90, 20, 170));
        al_draw_filled_ellipse(s.x, s.y + 24, 70 * k, 26 * k, col(255, 200, 80, static_cast<int>(120 + 80 * pulse)));
        al_draw_ellipse(s.x, s.y + 24, 100 * k, 40 * k, col(60, 30, 20, 220), 4);
    } else if (state_ == State::SlamWindup) {
        // 砸地預警：腳下的圓慢慢填滿，外面再畫一圈虛線提示「會往外擴散」
        float k = std::min(1.0f, t_ / (1.0f * windupScale()));
        al_draw_filled_circle(s.x, s.y + 10, 110 * k, col(255, 70, 30, 70));
        al_draw_circle(s.x, s.y + 10, 110, col(255, 130, 80, 220), 3);
        for (int i = 0; i < 24; i += 2)
            al_draw_arc(s.x, s.y + 10, 170 + k * 20, i * PI / 12, PI / 12, col(255, 160, 100, 160), 2);
    } else if (state_ == State::FireWindup) {   // 火球預警：胸口射出一圈細線，標出火球會飛的方向
        float k = std::min(1.0f, t_ / (0.9f * windupScale()));
        for (int i = 0; i < kFireCount; ++i) {
            Vec2 d = fromAngle(i * 2 * PI / kFireCount + ((phase_ == 3 ? 3 : 2) % 2) * PI / kFireCount);
            Vec2 a = s + Vec2{0, -30} + d * 40, b = s + Vec2{0, -30} + d * (40 + 160 * k);
            al_draw_line(a.x, a.y, b.x, b.y, col(255, 170, 80, static_cast<int>(60 + 120 * k)), 2);
        }
    }
}

void LavaGolem::drawBody(Vec2 s, float alpha, bool flash) const {
    const bool hot = phase_ >= 2;
    const bool rage = phase_ == 3;
    ALLEGRO_COLOR rock = flash ? col(255, 255, 255) : (rage ? col(78, 46, 40) : col(58, 50, 48));
    ALLEGRO_COLOR rockLit = flash ? col(255, 255, 255) : (rage ? col(110, 66, 54) : col(86, 76, 70));
    float pulse = 0.5f + 0.5f * std::sin(anim_ * (rage ? 10.0f : 4.0f));
    ALLEGRO_COLOR lava = fade(col(255, 110 + static_cast<int>(60 * pulse), 30), alpha);
    float step = std::sin(anim_ * 4) * 2;
    float y = s.y;
    // 有 lava_golem.png 就畫圖（3 列：第一、二、三階段）
    if (sprite::draw("lava_golem", 3, phase_ - 1, anim_, 6.0f, s.x, y + 36, 144, {alpha, false, flash, 1.0f})) return;
    rock = fade(rock, alpha);
    rockLit = fade(rockLit, alpha);

    // 腳：兩塊石頭
    al_draw_filled_rounded_rectangle(s.x - 30, y + 4 + step, s.x - 10, y + 34, 5, 5, rock);
    al_draw_filled_rounded_rectangle(s.x + 10, y + 4 - step, s.x + 30, y + 34, 5, 5, rock);
    // 身體：寬大的岩石軀幹 + 肩膀
    al_draw_filled_rounded_rectangle(s.x - 40, y - 62, s.x + 40, y + 10, 14, 14, rock);
    al_draw_filled_rounded_rectangle(s.x - 34, y - 58, s.x + 8, y - 30, 10, 10, rockLit);
    al_draw_filled_circle(s.x - 40, y - 52, 16, rock);
    al_draw_filled_circle(s.x + 40, y - 52, 16, rock);
    // 發光的岩漿裂紋
    float w = hot ? 3.0f : 2.0f;
    al_draw_line(s.x - 28, y - 46, s.x - 12, y - 26, lava, w);
    al_draw_line(s.x - 12, y - 26, s.x - 20, y - 2, lava, w);
    al_draw_line(s.x + 24, y - 50, s.x + 14, y - 30, lava, w);
    al_draw_line(s.x + 14, y - 30, s.x + 28, y - 10, lava, w);
    if (hot) al_draw_line(s.x - 4, y - 8, s.x + 6, y + 8, lava, w);
    // 胸口的熔岩核心（火球蓄力時變大變亮）
    float core = state_ == State::FireWindup ? 13 + 5 * std::min(1.0f, t_ / 0.9f) : 10.0f;
    al_draw_filled_circle(s.x, y - 30, core + 5, fade(col(120, 40, 20), alpha));
    al_draw_filled_circle(s.x, y - 30, core, lava);
    al_draw_filled_circle(s.x - 2, y - 32, core * 0.45f, fade(col(255, 240, 180), alpha));
    // 頭：小小的石塊 + 眉骨（眼睛在 drawGlow）
    al_draw_filled_rounded_rectangle(s.x - 16, y - 86, s.x + 16, y - 60, 6, 6, rock);
    al_draw_line(s.x - 14, y - 78, s.x + 14, y - 78, fade(col(30, 24, 22), alpha), 4);
    // 拳頭：砸地前舉高、砸下去的瞬間貼地
    float raise = 0.0f;
    if (state_ == State::SlamWindup) raise = -60.0f * std::min(1.0f, t_ / (0.6f * windupScale()));
    if (state_ == State::Slam) raise = 26.0f;
    for (int side = -1; side <= 1; side += 2) {
        Vec2 fist{s.x + side * 52.0f, y - 6 + raise + (side == 1 ? step : -step)};
        al_draw_line(s.x + side * 40, y - 50, fist.x, fist.y, rock, 16);
        al_draw_filled_circle(fist.x, fist.y, 18, rock);
        al_draw_filled_circle(fist.x - 5, fist.y - 5, 8, rockLit);
        if (hot) al_draw_line(fist.x - 8, fist.y + 4, fist.x + 6, fist.y - 6, lava, 2);
    }
}

void LavaGolem::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = 1.0f, sink = 0.0f;
    if (state_ == State::Rise) {
        float k = std::min(1.0f, std::max(0.0f, (t_ - 0.8f) / (kRiseTime - 1.2f)));
        alpha = k;
        sink = (1.0f - k) * 70;
    }
    if (dyingTime_ >= 0) alpha = 1.0f - dyingTime_ / deathDuration_;
    bool shake = dyingTime_ >= 0 || state_ == State::PhaseChange;
    if (shake) s.x += std::sin(anim_ * 50) * 3;
    al_draw_filled_ellipse(s.x, s.y + 34, 50, 14, col(0, 0, 0, static_cast<int>(120 * alpha)));
    if (dyingTime_ < 0) {   // 腳下一圈熱氣
        float pulse = 0.5f + 0.5f * std::sin(anim_ * 5);
        int a = static_cast<int>((phase_ == 3 ? 90 : 55) * alpha);
        al_draw_filled_ellipse(s.x, s.y + 32, 62 + pulse * 8, 20 + pulse * 3, col(255, 90, 30, a));
    }
    drawBody({s.x, s.y + sink}, alpha, hitFlash_ > 0);
}

void LavaGolem::drawGlow(const Camera& cam) const {
    if (!alive) return;
    Vec2 s = cam.toScreen(pos);
    float a = 1.0f;
    if (dyingTime_ >= 0) a = 1.0f - dyingTime_ / deathDuration_;
    if (state_ == State::Rise) a = std::min(1.0f, std::max(0.0f, (t_ - 1.4f) / 1.0f));
    ALLEGRO_COLOR eye = phase_ == 3 ? col(255, 60, 40) : col(255, 200, 80);
    const bool pixel = sprite::has("lava_golem", 3);   // 像素圖的頭比較高、眼睛比較開
    float ey = pixel ? s.y - 79 : s.y - 72, ex = pixel ? 10.0f : 7.0f;
    al_draw_filled_circle(s.x - ex, ey, 6, fade(eye, 0.3f * a));
    al_draw_filled_circle(s.x + ex, ey, 6, fade(eye, 0.3f * a));
    al_draw_filled_circle(s.x - ex, ey, 2.6f, fade(eye, a));
    al_draw_filled_circle(s.x + ex, ey, 2.6f, fade(eye, a));
    // 胸口核心在黑暗中也看得到
    al_draw_filled_circle(s.x, pixel ? s.y - 40 : s.y - 30, 8, fade(col(255, 170, 60), 0.6f * a));
}
