#pragma once
// 共用的繪圖小工具
#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>

#include <string>
#include <vector>

namespace draw {

// Allegro 預設使用「預乘 alpha」混色，半透明顏色要先把 rgb 乘上 a。
inline ALLEGRO_COLOR col(int r, int g, int b, int a = 255) {
    float af = a / 255.0f;
    return al_map_rgba_f(r / 255.0f * af, g / 255.0f * af, b / 255.0f * af, af);
}
// 整體再乘上透明度 k（0~1）
inline ALLEGRO_COLOR fade(ALLEGRO_COLOR c, float k) {
    return al_map_rgba_f(c.r * k, c.g * k, c.b * k, c.a * k);
}

void text(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int align, const std::string& s);
// 沒有陰影的字：畫在淺色底（紙、木板）上用，陰影在淺底上會像殘影
void plainText(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, int align, const std::string& s);
void bar(float x, float y, float w, float h, float ratio, ALLEGRO_COLOR fill);
void panel(float x1, float y1, float x2, float y2, int alpha = 170);
std::string formatTime(float seconds);   // 例如 07:59
// 依寬度把字串切成多行（中文沒有空白，不能用 al_draw_multiline_text）
std::vector<std::string> splitLines(ALLEGRO_FONT* f, float maxW, const std::string& s);
// 自動換行後畫出來，回傳畫了幾行；align 預設置中（x 是中心），傳 0 就是靠左（x 是左邊）
int wrapText(ALLEGRO_FONT* f, ALLEGRO_COLOR c, float x, float y, float maxW, float lineH, const std::string& s,
             int align = ALLEGRO_ALIGN_CENTRE);

}  // namespace draw
