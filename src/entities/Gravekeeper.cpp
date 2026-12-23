#include "entities/Gravekeeper.h"

#include "core/Camera.h"
#include "core/Game.h"
#include "core/Sprites.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>
#include <cstdlib>
#include <vector>

using draw::col;
using draw::fade;

namespace {
constexpr float kSweepRange = 190.0f;
constexpr float kSweepHalfAngle = 0.95f;   // 約 55 度
constexpr float kSweepTime = 0.25f;
constexpr float kDashSpeed = 700.0f;
constexpr float kDashTime = 0.38f;
constexpr float kScarTime = 0.9f;
}  // namespace

// 第 1 關是教學關，數值刻意偏簡單（12-09 試玩：血量 1600 → 1000 → 750，傷害、預警時間也放寬）
constexpr int kSummonCount = 3;
constexpr float kSweepDamage = 18.0f;
constexpr float kContactDamage = 14.0f;
constexpr float kDashDamage = 22.0f;

Gravekeeper::Gravekeeper(Vec2 p) : Boss(p) {
    hp = maxHp = 750;
    speed = 78;
    radius = 30;
    contactDamage = kContactDamage;
    flying = true;   // 幽靈：可以穿過墓碑（只會被地圖邊界擋住）
    deathDuration_ = 2.4f;
}

void Gravekeeper::enter(Level& level, State s) {
    state_ = s;
    t_ = 0.0f;
    Player& p = level.player();
    switch (s) {
    case State::Walk:
        if (cycle_ == 0 && phase_ == 1) level.game().audio().playSfx("boss_roar");
        break;
    case State::Sweep: {
        // 進入橫掃的瞬間判定一次：玩家在扇形範圍內就受傷
        Vec2 d = p.pos - pos;
        if (d.length() < kSweepRange + p.radius) {
            float c = dot(d.normalized(), aim_);
            if (c > std::cos(kSweepHalfAngle) && !p.invulnerable()) {
                level.damagePlayer(kSweepDamage);
                level.hitStop(0.08f);   // 打中的瞬間停格一下，打擊感更重
            }
        }
        level.fx().shake(0.45f);
        level.game().audio().playSfx("slash");
        scarTime_ = kScarTime;
        scarPos_ = pos;
        scarAim_ = aim_;
        // 刀尖沿著弧線噴出火花
        for (int i = 0; i <= 12; ++i) {
            float a = angleOf(aim_) - kSweepHalfAngle + kSweepHalfAngle * 2 * i / 12.0f;
            Vec2 tip = pos + fromAngle(a) * (kSweepRange - 10);
            level.fx().emit(tip, fromAngle(a) * 140.0f, col(210, 190, 255), 0.5f, 4);
        }
        break;
    }
    case State::PhaseChange:
        level.fx().shake(1.0f);
        level.fx().ring(pos, 20, 420, 0.9f, col(255, 70, 50), 14);
        level.fx().burst(pos, col(255, 90, 60), 60, 320, 1.0f, 5);
        level.flashScreen(col(255, 60, 40), 0.5f);
        level.showBanner("守墓人發怒了！", "第二階段：小心地上的衝刺預警線");
        level.game().audio().playSfx("boss_roar");
        break;
    case State::Dash:
        level.game().audio().playSfx("dash");
        break;
    default:
        break;
    }
}

void Gravekeeper::emitAura(Level& level, float dt) {
    // 身上一直往上飄的火星：第一階段紫色、第二階段紅色
    auraTimer_ -= dt;
    if (auraTimer_ > 0) return;
    auraTimer_ = phase_ == 1 ? 0.05f : 0.03f;
    float a = static_cast<float>(std::rand() % 628) / 100.0f;
    Vec2 p = pos + fromAngle(a) * (radius * 0.9f) + Vec2{0, 10};
    Vec2 v{std::cos(a) * 20.0f, -60.0f - static_cast<float>(std::rand() % 50)};
    ALLEGRO_COLOR c = phase_ == 1 ? col(170, 120, 255) : (std::rand() % 2 ? col(255, 90, 40) : col(255, 190, 80));
    level.fx().emit(p, v, c, 0.9f, phase_ == 1 ? 3.0f : 4.0f);
}

void Gravekeeper::update(Level& level, float dt) {
    anim_ += dt;
    if (hitFlash_ > 0) hitFlash_ -= dt;
    if (scarTime_ > 0) scarTime_ -= dt;
    if (state_ != State::Dash && !afterimages_.empty()) afterimages_.pop_front();

    if (dyingTime_ >= 0) {   // 死亡演出：一邊冒光一邊消散
        dyingTime_ += dt;
        if (static_cast<int>(dyingTime_ * 30) % 2 == 0) {
            level.fx().burst(pos + Vec2{0, -20}, col(200, 180, 255), 3, 200, 0.9f, 4);
            level.fx().emit(pos + Vec2{static_cast<float>(std::rand() % 60 - 30), 20}, {0, -160}, col(255, 240, 200), 1.0f, 5);
        }
        if (dyingTime_ >= deathDuration_) alive = false;
        return;
    }

    t_ += dt;
    emitAura(level, dt);
    Vec2 toPlayer = (level.player().pos - pos).normalized();
    contactDamage = (state_ == State::Dash) ? kDashDamage : (state_ == State::Rise ? 0.0f : kContactDamage);

    switch (state_) {
    case State::Rise:
        // 登場：地面裂開、冒出紫色靈光，最後一下震波
        level.fx().shake(0.05f);
        if (static_cast<int>(t_ * 60) % 3 == 0) {
            float a = static_cast<float>(std::rand() % 628) / 100.0f;
            level.fx().emit(pos + fromAngle(a) * 50.0f + Vec2{0, 20}, {0, -220}, col(180, 140, 255), 0.8f, 4);
        }
        if (t_ >= kRiseTime) {
            level.fx().ring(pos, 20, 360, 0.8f, col(190, 150, 255), 12);
            level.fx().shake(0.8f);
            enter(level, State::Walk);
        }
        break;

    case State::Walk:
        // 太遠時走快一點；沿 BFS 流場繞過墓碑
        moveBy(level, chaseDir(level) * speed * (phase_ == 2 ? 1.35f : 1.0f) * (dist(pos, level.player().pos) > 450.0f ? 1.7f : 1.0f) * dt);
        catchUp(level, dt);
        if (std::fabs(toPlayer.x) > 0.1f) aim_ = toPlayer;   // 走路時鐮刀跟著轉向
        if (t_ >= (phase_ == 1 ? 2.0f : 1.2f)) {
            if (phase_ == 1) {
                enter(level, cycle_ % 2 == 0 ? State::SweepWindup : State::SummonWindup);
            } else if (cycle_ % 2 == 0) {
                dashesLeft_ = 3;
                enter(level, State::DashWindup);
            } else {
                enter(level, State::SweepWindup);
            }
            ++cycle_;
        }
        break;

    case State::SweepWindup:
        if (t_ < 0.3f) aim_ = toPlayer;   // 前 0.3 秒會轉向玩家，之後鎖定 → 玩家看到預警可以閃
        if (static_cast<int>(t_ * 60) % 2 == 0) {   // 刀刃聚氣：火花往刀身吸
            Vec2 blade = pos + Vec2{aim_.x >= 0 ? 40.0f : -40.0f, -70};
            float a = static_cast<float>(std::rand() % 628) / 100.0f;
            level.fx().emit(blade + fromAngle(a) * 40.0f, fromAngle(a) * -110.0f, col(220, 200, 255), 0.35f, 3);
        }
        if (t_ >= (phase_ == 1 ? 1.0f : 0.8f)) enter(level, State::Sweep);
        break;

    case State::Sweep:
        if (t_ >= kSweepTime) {
            recoverTime_ = 0.7f;
            enter(level, State::Recover);
        }
        break;

    case State::Recover:
        if (t_ >= recoverTime_) enter(level, State::Walk);
        break;

    case State::SummonWindup:
        if (t_ >= 1.0f) {
            for (int i = 0; i < kSummonCount; ++i) {   // 召喚鬼火（延遲加入，不會在走訪 enemies 時改動容器）
                if (!level.canSpawnEnemy()) break;   // 小怪數量到上限就不再召喚
                Vec2 p = pos + fromAngle(i * 2 * PI / kSummonCount) * 90.0f;
                if (level.map().circleHitsSolid(p, 11)) continue;
                level.spawnEnemy(Enemy::create(EnemyKind::Wisp, p));
                level.fx().ring(p, 4, 60, 0.5f, col(170, 130, 255), 4);
                for (int k = 0; k < 8; ++k) level.fx().emit(p, {0, -260.0f - k * 20}, col(190, 160, 255), 0.5f, 4);
            }
            level.fx().shake(0.3f);
            recoverTime_ = 0.6f;
            enter(level, State::Recover);
        }
        break;

    case State::PhaseChange:
        // 浮在空中一邊吼一邊放出紅色震波
        if (static_cast<int>(t_ / 0.4f) != static_cast<int>((t_ - dt) / 0.4f)) {
            level.fx().ring(pos, 30, 300, 0.7f, col(255, 80, 50), 8);
            level.fx().shake(0.35f);
        }
        if (t_ >= 1.8f) enter(level, State::Walk);
        break;

    case State::DashWindup:
        if (t_ < 0.4f) aim_ = toPlayer;
        if (t_ >= 0.75f) enter(level, State::Dash);
        break;

    case State::Dash:
        moveBy(level, aim_ * kDashSpeed * dt);
        afterimages_.push_back(pos);
        if (afterimages_.size() > 10) afterimages_.pop_front();
        level.fx().emit(pos + Vec2{static_cast<float>(std::rand() % 30 - 15), 20}, aim_ * -80.0f + Vec2{0, -40},
                        std::rand() % 2 ? col(255, 80, 40) : col(255, 170, 60), 0.5f, 5);
        if (t_ >= kDashTime) {
            level.fx().ring(pos, 10, 140, 0.4f, col(255, 120, 70), 8);
            level.fx().shake(0.3f);
            if (--dashesLeft_ > 0) {
                enter(level, State::DashWindup);
            } else {
                recoverTime_ = 1.2f;   // 衝完喘口氣：玩家的反擊時間
                enter(level, State::Recover);
            }
        }
        break;
    }
}

void Gravekeeper::takeHit(Level& level, float dmg, Vec2, float) {
    if (!active() || invulnerable()) return;
    float shown = std::min(dmg, hp);
    hp -= dmg;
    hitFlash_ = 0.08f;
    level.fx().number(pos - Vec2{0, 60}, static_cast<int>(std::round(shown)), col(255, 200, 120));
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
void Gravekeeper::drawTelegraph(const Camera& cam) const {
    // 橫掃後留在地上的刀痕（就算 Boss 已經死了也讓它淡出）
    if (scarTime_ > 0) {
        Vec2 s = cam.toScreen(scarPos_);
        float k = scarTime_ / kScarTime;
        float a = angleOf(scarAim_);
        al_draw_arc(s.x, s.y, kSweepRange - 14, a - kSweepHalfAngle, kSweepHalfAngle * 2, col(120, 90, 200, static_cast<int>(150 * k)), 6);
        al_draw_arc(s.x, s.y, kSweepRange - 14, a - kSweepHalfAngle * 0.9f, kSweepHalfAngle * 1.8f, col(255, 240, 255, static_cast<int>(200 * k)), 2);
    }
    if (!active()) return;
    Vec2 s = cam.toScreen(pos);
    float a = angleOf(aim_);

    if (state_ == State::Rise) {   // 地面裂開的魔法陣
        float k = std::min(1.0f, t_ / 1.2f);
        float rot = t_ * 1.5f;
        al_draw_filled_circle(s.x, s.y + 20, 90 * k, col(60, 20, 90, 90));
        al_draw_circle(s.x, s.y + 20, 90 * k, col(190, 140, 255, 200), 3);
        al_draw_circle(s.x, s.y + 20, 70 * k, col(190, 140, 255, 120), 2);
        for (int i = 0; i < 5; ++i) {   // 五芒星
            Vec2 p0 = s + Vec2{0, 20} + fromAngle(rot + i * 4 * PI / 5) * (88 * k);
            Vec2 p1 = s + Vec2{0, 20} + fromAngle(rot + (i + 1) * 4 * PI / 5) * (88 * k);
            al_draw_line(p0.x, p0.y, p1.x, p1.y, col(210, 170, 255, 180), 2);
        }
        for (int i = 0; i < 8; ++i) {   // 裂痕
            Vec2 d = fromAngle(i * PI / 4 + 0.3f);
            Vec2 p0 = s + Vec2{0, 20} + d * 20, p1 = s + Vec2{0, 20} + d * (40 + 90 * k);
            al_draw_line(p0.x, p0.y, p1.x, p1.y, col(255, 200, 255, 160), 2);
        }
    } else if (state_ == State::SweepWindup) {
        // 扇形預警：底色 + 從中心往外「填滿」的那一層 → 填滿的瞬間就會砍下來
        float total = phase_ == 1 ? 1.0f : 0.8f;
        float k = std::min(1.0f, t_ / total);
        al_draw_filled_pieslice(s.x, s.y, kSweepRange, a - kSweepHalfAngle, kSweepHalfAngle * 2, col(255, 40, 40, 55));
        al_draw_filled_pieslice(s.x, s.y, kSweepRange * k, a - kSweepHalfAngle, kSweepHalfAngle * 2, col(255, 60, 40, 90));
        al_draw_arc(s.x, s.y, kSweepRange, a - kSweepHalfAngle, kSweepHalfAngle * 2, col(255, 110, 90, 230), 3);
        for (int side = -1; side <= 1; side += 2) {
            Vec2 e = s + fromAngle(a + side * kSweepHalfAngle) * kSweepRange;
            al_draw_line(s.x, s.y, e.x, e.y, col(255, 110, 90, 200), 2);
        }
    } else if (state_ == State::DashWindup) {
        // 衝刺預警帶 + 往前流動的箭頭
        float k = std::min(1.0f, t_ / 0.75f);
        float len = kDashSpeed * kDashTime;
        Vec2 e = s + aim_ * len, side{-aim_.y, aim_.x};
        al_draw_line(s.x, s.y, e.x, e.y, col(255, 40, 30, static_cast<int>(50 + 80 * k)), radius * 2);
        al_draw_line(s.x + side.x * radius, s.y + side.y * radius, e.x + side.x * radius, e.y + side.y * radius, col(255, 120, 90, 200), 2);
        al_draw_line(s.x - side.x * radius, s.y - side.y * radius, e.x - side.x * radius, e.y - side.y * radius, col(255, 120, 90, 200), 2);
        for (int i = 0; i < 5; ++i) {
            float d = std::fmod(t_ * 500 + i * len / 5, len);
            Vec2 c = s + aim_ * d;
            Vec2 tip = c + aim_ * 12, l = c - aim_ * 4 + side * 14, r = c - aim_ * 4 - side * 14;
            al_draw_line(l.x, l.y, tip.x, tip.y, col(255, 220, 200, 220), 3);
            al_draw_line(r.x, r.y, tip.x, tip.y, col(255, 220, 200, 220), 3);
        }
    } else if (state_ == State::SummonWindup) {
        // 旋轉的召喚陣
        for (int i = 0; i < kSummonCount; ++i) {
            Vec2 p = s + fromAngle(i * 2 * PI / kSummonCount) * 90.0f;
            float k = std::min(1.0f, t_ / 0.8f);
            float rot = t_ * 4 + i;
            al_draw_filled_circle(p.x, p.y, 22 * k, col(80, 40, 140, 90));
            al_draw_circle(p.x, p.y, 22 * k, col(190, 150, 255, 220), 2);
            for (int j = 0; j < 3; ++j) {
                Vec2 q0 = p + fromAngle(rot + j * 2 * PI / 3) * (20 * k);
                Vec2 q1 = p + fromAngle(rot + (j + 1) * 2 * PI / 3) * (20 * k);
                al_draw_line(q0.x, q0.y, q1.x, q1.y, col(210, 180, 255, 200), 2);
            }
        }
    }
}

void Gravekeeper::drawBody(Vec2 s, float alpha, bool flash, bool silhouette) const {
    // s：腳底中心的螢幕座標。silhouette = 只畫剪影（衝刺殘影用）
    float bob = std::sin(anim_ * 2.5f) * 4;
    float y = s.y + bob;
    float side = aim_.x >= 0 ? 1.0f : -1.0f;
    // 有 gravekeeper.png 就畫圖（2 列：第一階段、第二階段）
    if (sprite::draw("gravekeeper", 2, phase_ - 1, anim_, 6.0f, s.x, y + 46, 128,
                     {alpha, side < 0, flash || silhouette, silhouette ? 0.6f : 1.0f}))
        return;
    bool p2 = phase_ == 2;

    ALLEGRO_COLOR robe = p2 ? col(70, 30, 44) : col(52, 44, 82);
    ALLEGRO_COLOR robeDark = p2 ? col(40, 14, 24) : col(30, 24, 50);
    ALLEGRO_COLOR bone = col(225, 220, 200);
    if (flash) robe = robeDark = bone = col(255, 255, 255);
    if (silhouette) robe = robeDark = bone = p2 ? col(255, 80, 50) : col(150, 110, 255);
    robe = fade(robe, alpha);
    robeDark = fade(robeDark, alpha);
    bone = fade(bone, alpha);

    // 長袍：梯形身體（兩個三角形）+ 一排會飄動的鋸齒下擺
    al_draw_filled_triangle(s.x - 20, y - 44, s.x + 20, y - 44, s.x + 40, y + 30, robe);
    al_draw_filled_triangle(s.x - 20, y - 44, s.x + 40, y + 30, s.x - 40, y + 30, robe);
    const int kTeeth = 7;
    for (int i = 0; i < kTeeth; ++i) {
        float x0 = s.x - 40 + 80.0f * i / kTeeth, x1 = s.x - 40 + 80.0f * (i + 1) / kTeeth;
        float tipY = y + 44 + std::sin(anim_ * 6 + i) * 5;
        al_draw_filled_triangle(x0, y + 29, x1, y + 29, (x0 + x1) / 2 + std::sin(anim_ * 4 + i) * 3, tipY, robe);
    }
    if (!silhouette) {   // 袍子的皺褶
        al_draw_line(s.x - 10, y - 20, s.x - 18, y + 36, robeDark, 3);
        al_draw_line(s.x + 8, y - 18, s.x + 14, y + 38, robeDark, 3);
        al_draw_line(s.x, y - 6, s.x - 2, y + 40, robeDark, 2);
        if (p2) {   // 第二階段：袍子上裂出發光的紅色裂紋
            ALLEGRO_COLOR crack = fade(col(255, 90, 40), alpha * (0.6f + 0.4f * std::sin(anim_ * 8)));
            al_draw_line(s.x - 14, y - 4, s.x - 4, y + 14, crack, 2);
            al_draw_line(s.x - 4, y + 14, s.x - 10, y + 30, crack, 2);
            al_draw_line(s.x + 16, y - 10, s.x + 8, y + 10, crack, 2);
        }
    }
    // 兜帽（尖頂）
    al_draw_filled_triangle(s.x - 26, y - 40, s.x + 26, y - 40, s.x - side * 6, y - 84, robeDark);
    al_draw_filled_circle(s.x, y - 50, 24, robeDark);
    if (!silhouette) al_draw_filled_ellipse(s.x, y - 47, 15, 17, fade(col(6, 4, 10), alpha));   // 臉的黑洞

    // 骨頭手 + 鐮刀（拿在面向玩家的那一側）
    float raise = 0.0f;
    if (state_ == State::SweepWindup || state_ == State::SummonWindup) raise = -22.0f;
    if (state_ == State::PhaseChange) raise = -30.0f;
    Vec2 h0{s.x + side * 26, y + 40}, h1{s.x + side * 40, y - 96 + raise};
    al_draw_line(h0.x, h0.y, h1.x, h1.y, silhouette ? robe : fade(col(80, 60, 44), alpha), 6);
    if (!silhouette) {
        al_draw_filled_circle(s.x + side * 33, y - 6 + raise * 0.4f, 6, bone);
        al_draw_filled_circle(s.x + side * 36, y - 40 + raise * 0.7f, 6, bone);
    }
    // 刀刃：從刀柄頂端往身體另一側彎出去的月牙形。
    // 用兩條二次貝茲曲線（外緣彎得多、內緣彎得少），相鄰的點兩兩組成四邊形 → 拆成兩個三角形畫
    const int kSeg = 12;
    Vec2 tipP = h1 + Vec2{-side * 78, 22};
    Vec2 outerCtl = h1 + Vec2{-side * 40, -34}, innerCtl = h1 + Vec2{-side * 40, -10};
    auto bez = [](Vec2 a, Vec2 c, Vec2 b, float t) { return a * ((1 - t) * (1 - t)) + c * (2 * (1 - t) * t) + b * (t * t); };
    ALLEGRO_COLOR steel = silhouette ? robe : fade(col(205, 210, 228), alpha);
    Vec2 prevO = h1, prevI = h1 + Vec2{0, 8};
    for (int i = 1; i <= kSeg; ++i) {
        float t = static_cast<float>(i) / kSeg;
        Vec2 o = bez(h1, outerCtl, tipP, t), in = bez(h1 + Vec2{0, 8}, innerCtl, tipP, t);
        al_draw_filled_triangle(prevO.x, prevO.y, o.x, o.y, in.x, in.y, steel);
        al_draw_filled_triangle(prevO.x, prevO.y, in.x, in.y, prevI.x, prevI.y, steel);
        prevO = o;
        prevI = in;
    }
    if (!silhouette && (state_ == State::SweepWindup || p2)) {   // 聚氣／第二階段：刀刃外緣發光
        float pulse = 0.5f + 0.5f * std::sin(anim_ * 14);
        ALLEGRO_COLOR glow = p2 ? col(255, 110, 70, static_cast<int>(220 * pulse)) : col(210, 180, 255, static_cast<int>(230 * pulse));
        Vec2 prev = h1;
        for (int i = 1; i <= kSeg; ++i) {
            Vec2 o = bez(h1, outerCtl, tipP, static_cast<float>(i) / kSeg);
            al_draw_line(prev.x, prev.y, o.x, o.y, fade(glow, alpha), 3);
            prev = o;
        }
    }
}

void Gravekeeper::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float alpha = 1.0f, sink = 0.0f;
    if (state_ == State::Rise) {   // 從地面升起
        float k = std::min(1.0f, std::max(0.0f, (t_ - 0.6f) / (kRiseTime - 1.0f)));
        alpha = k;
        sink = (1.0f - k) * 50;
    }
    if (dyingTime_ >= 0) {
        float k = dyingTime_ / deathDuration_;
        alpha = 1.0f - k;
        sink = -k * 40;   // 往上飄散
    }
    bool flash = hitFlash_ > 0;
    Vec2 base{s.x, s.y + sink};

    // 衝刺殘影
    for (size_t i = 0; i < afterimages_.size(); ++i) {
        float k = static_cast<float>(i + 1) / afterimages_.size();
        drawBody(cam.toScreen(afterimages_[i]), 0.35f * k, false, true);
    }

    al_draw_filled_ellipse(s.x, s.y + 40, 42, 12, col(0, 0, 0, static_cast<int>(110 * alpha)));
    // 腳下的光環
    float pulse = 0.5f + 0.5f * std::sin(anim_ * 5);
    if (dyingTime_ < 0) {
        ALLEGRO_COLOR aura = phase_ == 1 ? col(140, 90, 255, static_cast<int>(50 * alpha)) : col(255, 60, 30, static_cast<int>(70 * alpha));
        al_draw_filled_ellipse(s.x, s.y + 38, 56 + pulse * 8, 18 + pulse * 3, aura);
        if (state_ == State::PhaseChange) {
            for (int i = 0; i < 6; ++i) {   // 換階段：一圈火柱
                Vec2 p = s + Vec2{0, 30} + Vec2{std::cos(anim_ * 3 + i) * 60, std::sin(anim_ * 3 + i) * 20};
                al_draw_filled_triangle(p.x - 8, p.y, p.x + 8, p.y, p.x, p.y - 40 - pulse * 20, col(255, 100, 40, 180));
            }
        }
    }
    drawBody(base, alpha, flash, false);

    // 橫掃：刀光從一側掃到另一側，後面拖著殘影
    if (state_ == State::Sweep) {
        float a = angleOf(aim_);
        float prog = std::min(1.0f, t_ / kSweepTime);
        float start = a - kSweepHalfAngle;
        float sweep = kSweepHalfAngle * 2 * prog;
        for (int i = 0; i < 4; ++i) {
            float r = kSweepRange - 10 - i * 14;
            al_draw_arc(s.x, s.y, r, start, sweep, col(170, 130, 255, 150 - i * 30), 16 - i * 3);
        }
        al_draw_arc(s.x, s.y, kSweepRange - 10, start, sweep, col(255, 255, 255, 240), 5);
        Vec2 tip = s + fromAngle(start + sweep) * (kSweepRange - 10);
        al_draw_filled_circle(tip.x, tip.y, 10, col(255, 255, 255, 200));
    }
}

void Gravekeeper::drawGlow(const Camera& cam) const {
    if (!alive) return;
    Vec2 s = cam.toScreen(pos);
    float y = s.y + std::sin(anim_ * 2.5f) * 4;
    ALLEGRO_COLOR eye = phase_ == 1 ? col(150, 220, 255) : col(255, 70, 50);
    float a = 1.0f;
    if (dyingTime_ >= 0) a = 1.0f - dyingTime_ / deathDuration_;
    if (state_ == State::Rise) a = std::min(1.0f, std::max(0.0f, (t_ - 1.2f) / 1.0f));
    float r = (state_ == State::PhaseChange || state_ == State::DashWindup) ? 4.5f : 3.2f;
    float ey = y + (sprite::has("gravekeeper", 2) ? -44.0f : -50.0f);   // 像素圖的眼睛比較低
    al_draw_filled_circle(s.x - 6, ey, r * 2.2f, fade(eye, 0.25f * a));
    al_draw_filled_circle(s.x + 6, ey, r * 2.2f, fade(eye, 0.25f * a));
    al_draw_filled_circle(s.x - 6, ey, r, fade(eye, a));
    al_draw_filled_circle(s.x + 6, ey, r, fade(eye, a));
}
