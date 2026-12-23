#include "ui/MenuList.h"

#include "core/Audio.h"
#include "core/Input.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>

using draw::col;

bool MenuList::hit(int i, float mx, float my) const {
    float y = y_ + i * spacing_;
    return mx > x_ - 170 && mx < x_ + 170 && my > y - 6 && my < y + spacing_ - 14;
}

int MenuList::update(const Input& in, Audio* audio) {
    int n = static_cast<int>(items_.size());
    int before = index_;
    int pick = -1;
    if (in.pressed(ALLEGRO_KEY_UP) || in.pressed(ALLEGRO_KEY_W)) index_ = (index_ + n - 1) % n;
    if (in.pressed(ALLEGRO_KEY_DOWN) || in.pressed(ALLEGRO_KEY_S)) index_ = (index_ + 1) % n;
    Vec2 m = in.mouse();
    for (int i = 0; i < n; ++i) {
        if (!hit(i, m.x, m.y)) continue;
        if (in.mouseMoved()) index_ = i;
        if (in.mouseClicked()) pick = i;
    }
    if (pick < 0 && (in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE) || in.pressed(ALLEGRO_KEY_E))) pick = index_;
    if (audio) {
        if (pick >= 0) audio->playSfx("select");
        else if (index_ != before) audio->playSfx("button");
    }
    return pick;
}

void MenuList::draw(ALLEGRO_FONT* font) const {
    double t = al_get_time();
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        float y = y_ + i * spacing_;
        bool sel = i == index_;
        if (sel) {
            float w = al_get_text_width(font, items_[i].c_str()) / 2.0f + 34;
            al_draw_filled_rounded_rectangle(x_ - w, y - 6, x_ + w, y + spacing_ - 14, 8, 8, col(255, 180, 80, 40));
            float glow = 0.6f + 0.4f * static_cast<float>(std::sin(t * 5));
            al_draw_filled_circle(x_ - w + 14, y + (spacing_ - 20) / 2, 5, col(255, 190, 90, static_cast<int>(255 * glow)));
        }
        draw::text(font, sel ? col(255, 225, 150) : col(200, 200, 210), x_, y, ALLEGRO_ALIGN_CENTRE, items_[i]);
    }
}
