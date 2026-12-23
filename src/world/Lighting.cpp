#include "world/Lighting.h"

#include <allegro5/allegro_primitives.h>

bool Lighting::init(int w, int h) {
    dark_.reset(al_create_bitmap(w, h));
    return dark_ != nullptr;
}

void Lighting::add(Vec2 screenPos, float radius, float strength, bool warm) {
    if (lights_.size() >= 80) return;
    lights_.push_back({screenPos, radius, strength, warm});
}

void Lighting::render() {
    if (!dark_) return;
    ALLEGRO_BITMAP* screen = al_get_target_bitmap();

    // 1. 黑幕
    al_set_target_bitmap(dark_.get());
    al_clear_to_color(al_map_rgba_f(0, 0, 0, darkness_));

    // 2. 光源：dest = dest - src（只扣 alpha）
    al_set_blender(ALLEGRO_DEST_MINUS_SRC, ALLEGRO_ONE, ALLEGRO_ONE);
    const int kRings = 32;
    for (const Light& L : lights_) {
        float per = darkness_ * L.s / kRings;
        for (int i = 0; i < kRings; ++i) {
            float r = L.r * (1.0f - static_cast<float>(i) / kRings);
            al_draw_filled_circle(L.p.x, L.p.y, r, al_map_rgba_f(0, 0, 0, per));
        }
    }

    // 3. 蓋到畫面上
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);
    al_set_target_bitmap(screen);
    al_draw_bitmap(dark_.get(), 0, 0, 0);

    // 4. 暖色光暈（加法混色，越疊越亮）
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
    for (const Light& L : lights_) {
        if (!L.warm) continue;
        for (int i = 1; i <= 3; ++i) {
            float k = 0.025f * L.s;
            al_draw_filled_circle(L.p.x, L.p.y, L.r * 0.25f * i, al_map_rgba_f(k, k * 0.55f, k * 0.1f, 0));
        }
    }
    al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_INVERSE_ALPHA);   // 還原預設混色
}
