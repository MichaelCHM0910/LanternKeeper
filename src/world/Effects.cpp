#include "world/Effects.h"

#include "core/Camera.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>
#include <string>

namespace {
// 移除壽命到了的特效（erase-remove，每一種特效共用）
template <typename T>
void eraseExpired(std::vector<T>& v) {
    v.erase(std::remove_if(v.begin(), v.end(), [](const T& x) { return x.life <= 0; }), v.end());
}

// 加法混色時，alpha 沒有意義；k = 亮度
ALLEGRO_COLOR lit(ALLEGRO_COLOR c, float k) { return al_map_rgba_f(c.r * k, c.g * k, c.b * k, 0); }
}  // namespace

// ============================================================
//  產生特效
// ============================================================
void Effects::burst(Vec2 p, ALLEGRO_COLOR c, int n, float speed, float life, float size) {
    if (parts_.size() > kMaxParticles) return;   // 上限，避免爆量
    for (int i = 0; i < n; ++i) {
        float ang = rnd(0, 2 * PI);
        float sp = rnd(0.3f, 1.0f) * speed;
        float l = rnd(0.6f, 1.0f) * life;
        parts_.push_back({p, fromAngle(ang) * sp, l, l, size * rnd(0.6f, 1.2f), 3.0f, c});
    }
}

void Effects::emit(Vec2 p, Vec2 v, ALLEGRO_COLOR c, float life, float size) {
    if (parts_.size() > kMaxParticles) return;
    parts_.push_back({p, v, life, life, size, 3.0f, c});
}

// 會發光的爆散：和 burst 一樣，但是畫在黑幕上面
void Effects::glowBurst(Vec2 p, ALLEGRO_COLOR c, int n, float speed, float life, float size) {
    for (int i = 0; i < n; ++i) {
        float l = rnd(0.5f, 1.0f) * life;
        emitGlow(p, fromAngle(rnd(0, 2 * PI)) * (rnd(0.25f, 1.0f) * speed), c, l, size * rnd(0.6f, 1.3f));
    }
}

void Effects::emitGlow(Vec2 p, Vec2 v, ALLEGRO_COLOR c, float life, float size, float drag) {
    if (glows_.size() > kMaxParticles) return;
    glows_.push_back({p, v, life, life, size, drag, c});
}

// 打擊火花：以 dir 為中心、左右各約 40 度的扇形；dir 是零向量就往四面八方
void Effects::sparks(Vec2 p, Vec2 dir, ALLEGRO_COLOR c, int n, float speed) {
    if (sparks_.size() > 500) return;
    Vec2 d = dir.normalized();
    for (int i = 0; i < n; ++i) {
        Vec2 v = d.lengthSq() > 0 ? rotate(d, rnd(-0.7f, 0.7f)) : fromAngle(rnd(0, 2 * PI));
        float l = rnd(0.12f, 0.3f);
        sparks_.push_back({p, v * (speed * rnd(0.4f, 1.0f)), l, l, rnd(1.2f, 2.4f), 4.0f, c});
    }
}

void Effects::number(Vec2 p, int value, ALLEGRO_COLOR c) {
    if (nums_.size() > 80) nums_.erase(nums_.begin());
    float life = crit_ ? 0.95f : 0.7f;
    nums_.push_back({p + Vec2{rnd(-6, 6), crit_ ? -10.0f : 0.0f}, value, life, life, crit_,
                     crit_ ? draw::col(255, 205, 60) : c});
}

void Effects::ring(Vec2 p, float r0, float r1, float life, ALLEGRO_COLOR c, float thick) {
    rings_.push_back({p, r0, r1, life, life, thick, c});
}

void Effects::glowRing(Vec2 p, float r0, float r1, float life, ALLEGRO_COLOR c, float thick) {
    if (glowRings_.size() > 60) return;
    glowRings_.push_back({p, r0, r1, life, life, thick, c});
}

void Effects::lightning(Vec2 a, Vec2 b, ALLEGRO_COLOR c, float life) {
    if (bolts_.size() > 40) return;
    bolts_.push_back({a, b, life, life, c});
}

void Effects::pillar(Vec2 p, ALLEGRO_COLOR c, float width, float life) { pillars_.push_back({p, width, life, life, c}); }

// ============================================================
//  更新
// ============================================================
void Effects::update(float dt) {
    for (auto* list : {&parts_, &glows_, &sparks_}) {
        for (auto& q : *list) {
            q.p += q.v * dt;
            q.v *= std::max(0.0f, 1.0f - q.drag * dt);
            q.life -= dt;
        }
        eraseExpired(*list);
    }
    for (auto& n : nums_) {
        n.p.y -= (n.crit ? 28 : 40) * dt;
        n.life -= dt;
    }
    for (auto& r : rings_) r.life -= dt;
    for (auto& r : glowRings_) r.life -= dt;
    for (auto& b : bolts_) b.life -= dt;
    for (auto& p : pillars_) p.life -= dt;
    eraseExpired(nums_);
    eraseExpired(rings_);
    eraseExpired(glowRings_);
    eraseExpired(bolts_);
    eraseExpired(pillars_);

    trauma_ = std::max(0.0f, trauma_ - 1.6f * dt);
    float mag = trauma_ * trauma_ * 14.0f;
    shakeOff_ = {rnd(-1, 1) * mag, rnd(-1, 1) * mag};
}

// ============================================================
//  繪製
// ============================================================
void Effects::beginAdditive() { al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE); }
void Effects::endAdditive() { al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA); }

// 第一次用到時，先畫好一張 64x64 的「柔和光點」：中心最亮，往外平滑變暗。
// 之後每個發光粒子都是同一張圖放大、染色，幾百顆也很快。
void Effects::ensureGlowSprite() {
    if (glowSprite_) return;
    constexpr int kSize = 64;
    glowSprite_.reset(al_create_bitmap(kSize, kSize));
    if (!glowSprite_) return;
    ALLEGRO_BITMAP* old = al_get_target_bitmap();
    al_set_target_bitmap(glowSprite_.get());
    al_lock_bitmap(glowSprite_.get(), ALLEGRO_PIXEL_FORMAT_ANY, ALLEGRO_LOCK_WRITEONLY);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            float dx = (x + 0.5f) / kSize * 2 - 1, dy = (y + 0.5f) / kSize * 2 - 1;
            float k = std::max(0.0f, 1.0f - std::sqrt(dx * dx + dy * dy));
            k *= k;   // 平方：中心集中、邊緣柔和
            al_put_pixel(x, y, al_map_rgba_f(k, k, k, k));
        }
    }
    al_unlock_bitmap(glowSprite_.get());
    al_set_target_bitmap(old);
}

void Effects::halo(Vec2 s, float radius, ALLEGRO_COLOR c) const {
    if (!glowSprite_) return;
    al_draw_tinted_scaled_bitmap(glowSprite_.get(), al_map_rgba_f(c.r, c.g, c.b, 0), 0, 0, 64, 64, s.x - radius, s.y - radius,
                                 radius * 2, radius * 2, 0);
}

void Effects::drawParticles(const Camera& cam) const {
    for (const auto& r : rings_) {
        float t = 1.0f - r.life / r.maxLife;
        Vec2 s = cam.toScreen(r.p);
        al_draw_circle(s.x, s.y, r.r0 + (r.r1 - r.r0) * t, draw::fade(r.c, 1.0f - t), r.thick * (1.0f - t * 0.5f));
    }
    for (const auto& q : parts_) {
        float k = q.life / q.maxLife;
        Vec2 s = cam.toScreen(q.p);
        al_draw_filled_circle(s.x, s.y, q.size * (0.4f + 0.6f * k), draw::fade(q.c, k));
    }
}

// 發光特效：整段用加法混色。圖片類（粒子）用 hold 一次送出，比較快
void Effects::drawGlow(const Camera& cam) {
    ensureGlowSprite();
    beginAdditive();

    // 光柱：上端透明、下端最亮（四個頂點給不同顏色，中間由顯示卡自動漸層）
    for (const auto& p : pillars_) {
        float k = p.life / p.maxLife;
        Vec2 s = cam.toScreen(p.p);
        for (float layer : {1.0f, 0.45f}) {   // 外層寬而淡、內層細而亮
            float w = p.width * layer * (0.35f + 0.65f * k);
            float top = s.y - 420;
            ALLEGRO_COLOR bottom = lit(p.c, 0.55f * k), clear = al_map_rgba_f(0, 0, 0, 0);
            ALLEGRO_VERTEX v[4] = {{s.x - w, top, 0, 0, 0, clear}, {s.x + w, top, 0, 0, 0, clear},
                                   {s.x + w * 0.8f, s.y, 0, 0, 0, bottom}, {s.x - w * 0.8f, s.y, 0, 0, 0, bottom}};
            al_draw_prim(v, nullptr, nullptr, 0, 4, ALLEGRO_PRIM_TRIANGLE_FAN);
        }
        halo(s, p.width * 2.2f, lit(p.c, k));
    }
    // 光環：粗的暗線 + 細的亮線，疊起來像霓虹燈
    for (const auto& r : glowRings_) {
        float t = 1.0f - r.life / r.maxLife;
        float e = 1.0f - (1.0f - t) * (1.0f - t);   // 先快後慢
        Vec2 s = cam.toScreen(r.p);
        float rad = r.r0 + (r.r1 - r.r0) * e;
        al_draw_circle(s.x, s.y, rad, lit(r.c, 0.30f * (1 - t)), r.thick * 3.2f);
        al_draw_circle(s.x, s.y, rad, lit(r.c, 0.85f * (1 - t)), r.thick * (1.0f - t * 0.6f));
    }
    // 發光粒子
    al_hold_bitmap_drawing(true);
    for (const auto& q : glows_) {
        if (!cam.visible(q.p, 40)) continue;
        float k = q.life / q.maxLife;
        Vec2 s = cam.toScreen(q.p);
        halo(s, q.size * 3.0f * (0.5f + 0.5f * k), lit(q.c, k));
        halo(s, q.size * 1.1f, lit(al_map_rgb_f(1, 1, 1), 0.6f * k));   // 白色的核心
    }
    al_hold_bitmap_drawing(false);
    // 火花：沿著速度方向拉成一條線，越快越長
    for (const auto& q : sparks_) {
        float k = q.life / q.maxLife;
        Vec2 s = cam.toScreen(q.p), tail = s - q.v * 0.035f;
        al_draw_line(tail.x, tail.y, s.x, s.y, lit(q.c, k), q.size);
    }
    // 閃電：把線段切成幾段，中間的點往旁邊隨機偏移；每一幀重新亂數 → 會抖動
    for (const auto& b : bolts_) {
        float k = b.life / b.maxLife;
        Vec2 a = cam.toScreen(b.a), e = cam.toScreen(b.b);
        Vec2 d = e - a, side = Vec2{-d.y, d.x}.normalized();
        const int seg = std::clamp(static_cast<int>(d.length() / 18), 3, 14);
        Vec2 prev = a;
        for (int i = 1; i <= seg; ++i) {
            Vec2 q = a + d * (static_cast<float>(i) / seg);
            if (i < seg) q += side * rnd(-9, 9);
            al_draw_line(prev.x, prev.y, q.x, q.y, lit(b.c, 0.35f * k), 8);
            al_draw_line(prev.x, prev.y, q.x, q.y, lit(al_map_rgb_f(1, 1, 1), 0.9f * k), 2);
            prev = q;
        }
        halo(e, 26, lit(b.c, k));
    }
    endAdditive();
}

// 畫往上飄的傷害數字。爆擊：剛出現的瞬間用最大的字，再縮回大字 → 有「彈出來」的感覺
void Effects::drawNumbers(const Camera& cam, ALLEGRO_FONT* font, ALLEGRO_FONT* critFont, ALLEGRO_FONT* critPopFont) const {
    for (const auto& n : nums_) {
        Vec2 s = cam.toScreen(n.p);
        float k = std::min(1.0f, n.life / 0.3f);
        if (n.crit) {
            bool pop = n.maxLife - n.life < 0.09f;
            draw::text(pop ? critPopFont : critFont, draw::fade(n.c, k), s.x, s.y - (pop ? 26 : 20), ALLEGRO_ALIGN_CENTRE,
                       std::to_string(n.value) + "!");
        } else {
            draw::text(font, draw::fade(n.c, k), s.x, s.y - 10, ALLEGRO_ALIGN_CENTRE, std::to_string(n.value));
        }
    }
}
