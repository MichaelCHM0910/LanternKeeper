#include "entities/Pickup.h"

#include "core/Camera.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>

using draw::col;

Pickup::Pickup(PickupKind k, Vec2 p, Vec2 popVelocity, int v) : kind(k), value(v), pop_(popVelocity) {
    pos = p;
    radius = (k == PickupKind::Chest) ? 12.0f : 6.0f;
}

void Pickup::update(Level& level, float dt) {
    t_ += dt;
    const Player& p = level.player();
    if (p.dead()) return;

    float d = dist(pos, p.pos);
    if (!attracted_ && kind != PickupKind::Chest && d < p.pickupRadius) attracted_ = true;
    if (attracted_) {
        speed_ = std::min(speed_ + 900.0f * dt, 750.0f);
        pos += (p.pos - pos).normalized() * speed_ * dt;
    } else {
        pos = level.map().moveCircle(pos, radius, pop_ * dt);
        pop_ *= std::max(0.0f, 1.0f - 6.0f * dt);
    }
    if (dist(pos, p.pos) < p.radius + radius) {
        level.collect(*this);
        alive = false;
    }
}

void Pickup::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float bob = std::sin(t_ * 4 + pos.x) * 2;
    switch (kind) {
    case PickupKind::Soul: {
        // 魂珠：會旋轉的小菱形寶石（敵人是圓形、有臉，形狀完全不同）
        float w = 4.5f * std::fabs(std::cos(t_ * 3 + pos.x));   // 寬度變化 → 看起來在轉
        float y = s.y + bob;
        ALLEGRO_COLOR gem = value > 1 ? col(120, 255, 170) : col(110, 220, 255);
        al_draw_filled_triangle(s.x - w - 1, y, s.x + w + 1, y, s.x, y - 8, col(20, 40, 70));
        al_draw_filled_triangle(s.x - w - 1, y, s.x + w + 1, y, s.x, y + 8, col(20, 40, 70));
        al_draw_filled_triangle(s.x - w, y, s.x + w, y, s.x, y - 7, gem);
        al_draw_filled_triangle(s.x - w, y, s.x + w, y, s.x, y + 7, draw::fade(gem, 0.75f));
        if (std::fmod(t_ + pos.y * 0.01f, 1.6f) < 0.15f) {   // 偶爾閃一下
            al_draw_line(s.x - 6, y - 3, s.x + 6, y - 3, col(255, 255, 255, 200), 1);
            al_draw_line(s.x, y - 9, s.x, y + 3, col(255, 255, 255, 200), 1);
        }
        break;
    }
    case PickupKind::Coin:
        al_draw_filled_circle(s.x, s.y + bob, 6, col(230, 180, 50));
        al_draw_filled_circle(s.x, s.y + bob, 3.5f, col(255, 225, 110));
        break;
    case PickupKind::MeatBun:
        al_draw_filled_ellipse(s.x, s.y + 6, 8, 3, col(0, 0, 0, 80));
        al_draw_filled_ellipse(s.x, s.y + bob, 9, 7, col(245, 238, 220));
        al_draw_line(s.x - 3, s.y + bob - 4, s.x + 3, s.y + bob - 4, col(200, 190, 170), 1.5f);
        break;
    case PickupKind::Magnet:
        al_draw_arc(s.x, s.y + bob, 7, 0, PI, col(220, 50, 50), 4);
        al_draw_filled_rectangle(s.x - 9, s.y + bob - 4, s.x - 5, s.y + bob + 1, col(230, 230, 230));
        al_draw_filled_rectangle(s.x + 5, s.y + bob - 4, s.x + 9, s.y + bob + 1, col(230, 230, 230));
        break;
    case PickupKind::Chest:
        al_draw_filled_ellipse(s.x, s.y + 10, 14, 4, col(0, 0, 0, 90));
        al_draw_filled_rectangle(s.x - 13, s.y - 9, s.x + 13, s.y + 9, col(130, 80, 40));
        al_draw_filled_rectangle(s.x - 13, s.y - 2, s.x + 13, s.y + 1, col(230, 190, 70));
        al_draw_filled_rectangle(s.x - 3, s.y - 4, s.x + 3, s.y + 4, col(255, 230, 120));
        break;
    }
}
