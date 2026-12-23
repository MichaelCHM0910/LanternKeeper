#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace draw {

void text(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int align, const std::string& s) {
    al_draw_text(f, al_map_rgba_f(0, 0, 0, 0.6f * c.a), x + 2, y + 2, align, s.c_str());   // 陰影
    al_draw_text(f, c, x, y, align, s.c_str());
}

void plainText(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int align, const std::string& s) {
    al_draw_text(f, c, x, y, align, s.c_str());
}

void bar(float x, float y, float w, float h, float ratio, ALLEGRO_COLOR fill) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    al_draw_filled_rectangle(x, y, x + w, y + h, col(20, 18, 24, 220));
    if (ratio > 0) al_draw_filled_rectangle(x, y, x + w * ratio, y + h, fill);
    al_draw_rectangle(x, y, x + w, y + h, col(230, 220, 200, 160), 1.5f);
}

void panel(float x1, float y1, float x2, float y2, int alpha) {
    al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 8, 8, col(12, 12, 20, alpha));
    al_draw_rounded_rectangle(x1, y1, x2, y2, 8, 8, col(200, 170, 110, 140), 2);
}

std::string formatTime(float seconds) {
    int s = std::max(0, static_cast<int>(std::ceil(seconds)));
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d:%02d", s / 60, s % 60);
    return buf;
}

std::vector<std::string> splitLines(ALLEGRO_FONT* f, float maxW, const std::string& s) {
    ALLEGRO_USTR* all = al_ustr_new(s.c_str());
    ALLEGRO_USTR* line = al_ustr_new("");
    std::vector<std::string> lines;
    int pos = 0;
    int32_t ch;
    while ((ch = al_ustr_get_next(all, &pos)) >= 0) {   // 一個字一個字加，超過寬度就換行
        al_ustr_append_chr(line, ch);
        if (al_get_ustr_width(f, line) > maxW && al_ustr_length(line) > 1) {
            al_ustr_remove_chr(line, al_ustr_offset(line, -1));
            lines.push_back(al_cstr(line));
            al_ustr_assign_cstr(line, "");
            al_ustr_append_chr(line, ch);
        }
    }
    if (al_ustr_length(line) > 0) lines.push_back(al_cstr(line));
    al_ustr_free(line);
    al_ustr_free(all);
    return lines;
}

int wrapText(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, float maxW, float lineH, const std::string& s, int align) {
    std::vector<std::string> lines = splitLines(f, maxW, s);
    for (size_t i = 0; i < lines.size(); ++i) text(f, c, x, y + i * lineH, align, lines[i]);
    return static_cast<int>(lines.size());
}

}  // namespace draw
