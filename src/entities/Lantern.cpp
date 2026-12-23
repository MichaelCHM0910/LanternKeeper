#include "entities/Lantern.h"

#include "core/Camera.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>

using draw::col;

Lantern::Lantern(Vec2 p) {
    pos = p;
    radius = 14;
}

void Lantern::update(Level& level, float dt) {
    t_ += dt;
    if (lit_) return;
    const Player& p = level.player();
    near_ = !p.dead() && dist(pos, p.pos) < kRange + p.radius;
    if (!near_) return;
    progress_ += dt;
    if (static_cast<int>(t_ * 30) % 4 == 0) level.fx().burst(pos + Vec2{0, -16}, col(255, 190, 90), 1, 40, 0.5f, 2.5f);
    if (progress_ >= kLightTime) forceLight(level);
}

void Lantern::forceLight(Level& level) {
    if (lit_) return;
    lit_ = true;
    progress_ = kLightTime;
    level.onLanternLit(*this);
}

void Lantern::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float x = s.x, y = s.y;
    // 點燈範圍（靠近時顯示）
    if (!lit_ && near_) al_draw_circle(x, y, kRange, col(255, 200, 100, 60), 2);

    al_draw_filled_ellipse(x, y + 15, 17, 5, col(0, 0, 0, 100));
    al_draw_filled_rectangle(x - 13, y + 7, x + 13, y + 15, col(92, 92, 102));    // 底座
    al_draw_filled_rectangle(x - 5, y - 8, x + 5, y + 7, col(110, 110, 120));     // 柱子
    al_draw_filled_rectangle(x - 12, y - 25, x + 12, y - 8, col(118, 118, 128));  // 火袋
    float flicker = 0.85f + 0.15f * std::sin(t_ * 13) * std::sin(t_ * 7);
    ALLEGRO_COLOR window;
    if (lit_) {
        window = col(255, static_cast<int>(180 * flicker), 80);
    } else {
        int g = static_cast<int>(progress() * 160);
        window = col(30 + g, 28 + g * 3 / 4, 34);
    }
    al_draw_filled_rectangle(x - 6, y - 21, x + 6, y - 11, window);
    al_draw_filled_triangle(x - 18, y - 25, x + 18, y - 25, x, y - 38, col(78, 78, 88));  // 屋頂
    al_draw_filled_circle(x, y - 39, 3, col(78, 78, 88));

    if (!lit_ && progress_ > 0) {   // 點燈進度圈
        al_draw_arc(x, y - 16, 26, -PI / 2, 2 * PI * progress(), col(255, 200, 90, near_ ? 255 : 120), 4);
    }
}
