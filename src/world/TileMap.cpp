#include "world/TileMap.h"

#include "core/Camera.h"
#include "core/Sprites.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

using draw::col;

bool TileMap::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    rows_.clear();
    lanterns_.clear();
    markers_.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == ';') continue;   // ; 開頭是註解
        rows_.push_back(line);
    }
    h_ = static_cast<int>(rows_.size());
    w_ = 0;
    for (const auto& r : rows_) w_ = std::max(w_, static_cast<int>(r.size()));
    for (auto& r : rows_) r.resize(w_, '#');   // 長度不足的行補牆

    playerStart_ = tileCenter(w_ / 2, h_ / 2);
    for (int y = 0; y < h_; ++y) {
        for (int x = 0; x < w_; ++x) {
            char& c = rows_[y][x];
            if (c == 'P') {
                playerStart_ = tileCenter(x, y);
                c = '.';
            } else if (c == 'L') {
                lanterns_.push_back(tileCenter(x, y));
                c = 'l';   // 燈籠本體擋路
            } else if (c == 'G' || c == 'B' || c == 'N') {
                markers_.push_back({c, tileCenter(x, y)});
                c = '.';
            }
        }
    }
    return w_ > 0 && h_ > 0;
}

bool TileMap::marker(char c, Vec2& out) const {
    for (const auto& m : markers_)
        if (m.first == c) {
            out = m.second;
            return true;
        }
    return false;
}

char TileMap::at(int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= w_ || ty >= h_) return '#';
    return rows_[ty][tx];
}

bool TileMap::solid(int tx, int ty) const {
    char c = at(tx, ty);
    return c == '#' || c == 'T' || c == 'l' || c == 'V' || c == 'H' || c == 'W' || c == 'f';
}

bool TileMap::circleHitsSolid(Vec2 p, float r) const {
    int x0 = toTile(p.x - r), x1 = toTile(p.x + r);
    int y0 = toTile(p.y - r), y1 = toTile(p.y + r);
    for (int ty = y0; ty <= y1; ++ty) {
        for (int tx = x0; tx <= x1; ++tx) {
            if (!solid(tx, ty)) continue;
            // 圓心到方格最近點的距離
            float cx = std::clamp(p.x, static_cast<float>(tx * kTile), static_cast<float>((tx + 1) * kTile));
            float cy = std::clamp(p.y, static_cast<float>(ty * kTile), static_cast<float>((ty + 1) * kTile));
            float dx = p.x - cx, dy = p.y - cy;
            if (dx * dx + dy * dy < r * r) return true;
        }
    }
    return false;
}

Vec2 TileMap::moveCircle(Vec2 pos, float r, Vec2 delta) const {
    // 位移太大時切成小步，避免一次跳過整格牆
    int steps = std::max(1, static_cast<int>(std::ceil(delta.length() / (kTile * 0.4f))));
    Vec2 step = delta / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        Vec2 nx{pos.x + step.x, pos.y};
        if (!circleHitsSolid(nx, r)) pos = nx;
        Vec2 ny{pos.x, pos.y + step.y};
        if (!circleHitsSolid(ny, r)) pos = ny;
    }
    return pos;
}

std::vector<bool> TileMap::solidGrid() const {
    std::vector<bool> g(static_cast<size_t>(w_) * h_);
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) g[static_cast<size_t>(y) * w_ + x] = solid(x, y);
    return g;
}

namespace {
unsigned hashTile(int x, int y) {
    unsigned h = static_cast<unsigned>(x) * 73856093u ^ static_cast<unsigned>(y) * 19349663u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    return h ^ (h >> 15);
}

// ---- 地圖圖塊的圖片替換 ----
// assets/images/tiles_<主題>.png：1 列，每格正方形，由左到右依序是下面 kTileOrder 的字元。
// 圖裡只畫了前幾格也可以：沒畫到的種類照舊用程式畫。
constexpr const char* kTileOrder = ".,#TWfHrV";   // 地面、路、樹／竹／岩壁、障礙物、池塘、柵欄、地基、落石區、岩漿

const char* tileSheetName(int theme) {
    switch (theme) {
    case 0: return "tiles_town";
    case 1: return "tiles_graveyard";
    case 2: return "tiles_bamboo";
    default: return "tiles_mine";
    }
}

// 畫第 idx 格；這張圖不存在或沒有這一格 → 回傳 false
bool drawTileSprite(int theme, char c, Vec2 s, float size) {
    SpriteBank* bank = SpriteBank::active();
    if (!bank) return false;
    const SpriteSheet* sh = bank->get(tileSheetName(theme), 1);
    const char* p = std::strchr(kTileOrder, c);
    if (!sh || !p || c == 0) return false;
    int idx = static_cast<int>(p - kTileOrder);
    if (idx >= sh->cols) return false;
    // sprite::draw 的格數 = floor(t * fps)：傳 t = idx、fps = 1 → 固定畫第 idx 格
    return sprite::draw(tileSheetName(theme), 1, 0, static_cast<float>(idx), 1.0f, s.x + size / 2, s.y + size, size);
}
}  // namespace

void TileMap::drawGround(const Camera& cam) const {
    int x0 = std::max(0, toTile(cam.pos.x) - 1), x1 = std::min(w_ - 1, toTile(cam.pos.x + cam.w) + 1);
    int y0 = std::max(0, toTile(cam.pos.y) - 1), y1 = std::min(h_ - 1, toTile(cam.pos.y + cam.h) + 2);
    // 先畫所有地面，再畫牆：竹子、岩壁會往上凸出一點，要蓋在上一排的地面上
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            drawGroundTile(cam.toScreen({static_cast<float>(tx * kTile), static_cast<float>(ty * kTile)}), tx, ty, rows_[ty][tx], hashTile(tx, ty));
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            if (rows_[ty][tx] == '#' || rows_[ty][tx] == 'f')
                drawWallTile(cam.toScreen({static_cast<float>(tx * kTile), static_cast<float>(ty * kTile)}), tx, ty, hashTile(tx, ty));
}

void TileMap::drawGroundTile(Vec2 s, int tx, int ty, char c, unsigned h) const {
    const float K = kTile;
    // 有圖塊圖片就用圖：路、池塘、地基、落石區、岩漿畫自己那一格，其他（樹、障礙物底下、出生點…）畫地面
    char g = (c == ',' || c == 'l' || c == 'W' || c == 'H' || c == 'r' || c == 'V') ? (c == 'l' ? ',' : c) : '.';
    if (drawTileSprite(theme_, g, s, K)) return;
    int v = static_cast<int>(h % 9);
    if (c == 'V') {   // 岩漿：橘紅色、表面有慢慢流動的亮紋和黑色硬殼
        double t = al_get_time();
        float w = 0.5f + 0.5f * static_cast<float>(std::sin(t * 2.0 + tx * 0.7 + ty * 0.5));
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(200 + static_cast<int>(40 * w), 70 + static_cast<int>(40 * w), 20));
        al_draw_filled_circle(s.x + h % 24 + 4, s.y + (h >> 5) % 24 + 4, 5, col(255, 210, 90));
        if (h % 3 == 0) al_draw_filled_ellipse(s.x + (h >> 3) % 20 + 6, s.y + (h >> 7) % 20 + 6, 7, 4, col(70, 25, 15));
        return;
    }
    if (theme_ == 0) {   // 小鎮：比較亮的草地、石板路、池塘
        if (c == ',' || c == 'l') {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(112 + v, 104 + v, 92 + v));
            // 石板：每格切成大小不一的兩塊
            float split = 10.0f + h % 12;
            al_draw_rectangle(s.x + 1, s.y + 1, s.x + K - 1, s.y + split, col(86, 80, 72), 1);
            al_draw_rectangle(s.x + 1, s.y + split + 1, s.x + K - 1, s.y + K - 1, col(86, 80, 72), 1);
        } else if (c == 'W') {
            double t = al_get_time();
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(52, 96, 130));
            float w = static_cast<float>(std::sin(t * 1.5 + tx + ty * 0.7));
            al_draw_line(s.x + 6 + w * 3, s.y + 10 + h % 10, s.x + 20 + w * 3, s.y + 10 + h % 10, col(130, 180, 210), 1.5f);
            // 岸邊：上下左右不是水的那一側畫一條草邊
            if (at(tx, ty - 1) != 'W') al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + 4, col(70, 110, 60));
            if (at(tx, ty + 1) != 'W') al_draw_filled_rectangle(s.x, s.y + K - 3, s.x + K, s.y + K, col(90, 80, 60));
        } else if (c == 'H') {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(90, 84, 76));
        } else {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(70 + v, 108 + v, 62 + v));
            if (h % 7 == 0) {   // 小花
                static const int kFlower[3][3] = {{240, 220, 120}, {230, 140, 160}, {200, 200, 250}};
                const int* fc = kFlower[(h >> 4) % 3];
                float fx = s.x + 6 + h % 20, fy = s.y + 6 + (h >> 6) % 20;
                al_draw_filled_circle(fx, fy, 2.5f, col(fc[0], fc[1], fc[2]));
                al_draw_filled_circle(fx, fy, 1.0f, col(250, 240, 200));
            } else if (h % 4 == 0) {
                float gx = s.x + 6 + h % 20, gy = s.y + 8 + (h >> 6) % 18;
                ALLEGRO_COLOR g = col(96, 140, 80);
                al_draw_line(gx, gy, gx - 3, gy - 6, g, 1.5f);
                al_draw_line(gx, gy, gx, gy - 8, g, 1.5f);
                al_draw_line(gx, gy, gx + 3, gy - 6, g, 1.5f);
            }
        }
        return;
    }
    if (theme_ == 3) {   // 廢礦坑：深色碎石地
        if (c == 'r') {   // 落石區：比較亮、有裂痕和小石子 → 玩家學得會「這裡危險」
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(92 + v, 70 + v, 56 + v));
            al_draw_line(s.x + h % 12, s.y + 4, s.x + 16, s.y + 18, col(40, 30, 26), 1.5f);
            al_draw_line(s.x + 16, s.y + 18, s.x + 10 + h % 18, s.y + K - 3, col(40, 30, 26), 1.5f);
            al_draw_filled_circle(s.x + (h >> 4) % 26 + 3, s.y + (h >> 9) % 26 + 3, 3, col(110, 96, 84));
        } else if (c == ',') {   // 礦車軌道旁的碎石路
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(64 + v, 56 + v, 48 + v));
            al_draw_filled_rectangle(s.x + 3, s.y + 13, s.x + K - 3, s.y + 19, col(70, 50, 34));   // 枕木
        } else {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(56 + v, 50 + v, 46 + v));
            if (h % 5 == 0) al_draw_filled_circle(s.x + h % 26 + 3, s.y + (h >> 8) % 26 + 3, 2, col(84, 76, 70));
        }
        return;
    }
    if (theme_ == 2) {   // 竹林：偏青綠的地面 + 落葉
        if (c == ',') {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(58 + v, 56 + v, 40 + v));
        } else {
            al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(30 + v, 54 + v, 44 + v));
        }
        if (h % 3 == 0) {   // 竹葉
            float lx = s.x + 4 + h % 22, ly = s.y + 4 + (h >> 6) % 22;
            al_draw_filled_triangle(lx, ly, lx + 9, ly + 2, lx + 1, ly + 4, col(70, 110, 60));
        }
        return;
    }
    // 墓園
    if (c == ',') {
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(62 + v, 54 + v, 44 + v));
        if (h % 5 == 0) al_draw_filled_circle(s.x + h % 28 + 2, s.y + (h >> 8) % 28 + 2, 2, col(90, 82, 70));
    } else {
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(34 + v, 52 + v, 40 + v));
        if (h % 4 == 0) {   // 草叢
            float gx = s.x + 6 + h % 20, gy = s.y + 8 + (h >> 6) % 18;
            ALLEGRO_COLOR g = col(60, 90, 62);
            al_draw_line(gx, gy, gx - 3, gy - 6, g, 1.5f);
            al_draw_line(gx, gy, gx, gy - 8, g, 1.5f);
            al_draw_line(gx, gy, gx + 3, gy - 6, g, 1.5f);
        }
    }
}

void TileMap::drawWallTile(Vec2 s, int tx, int ty, unsigned h) const {
    const float K = kTile;
    if (drawTileSprite(theme_, rows_[ty][tx], s, K)) return;
    float cx = s.x + K / 2.0f, cy = s.y + K / 2.0f;
    if (rows_[ty][tx] == 'f') {   // 木柵欄：左右或上下相連
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(70 + static_cast<int>(h % 6), 108, 62));
        ALLEGRO_COLOR wood = col(140, 100, 60), dark = col(90, 62, 40);
        bool horiz = at(tx - 1, ty) == 'f' || at(tx + 1, ty) == 'f';
        if (horiz) {
            al_draw_filled_rectangle(s.x, cy - 8, s.x + K, cy - 4, wood);
            al_draw_filled_rectangle(s.x, cy + 2, s.x + K, cy + 6, wood);
        } else {
            al_draw_filled_rectangle(cx - 2, s.y, cx + 2, s.y + K, wood);
        }
        al_draw_filled_rectangle(cx - 3, cy - 14, cx + 3, cy + 10, dark);   // 柱子
        return;
    }
    if (theme_ == 0) {   // 小鎮的樹：比較亮、圓圓的樹冠，偶爾有果子
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(54, 88, 50));
        al_draw_filled_rectangle(cx - 3, cy + 2, cx + 3, cy + 14, col(96, 66, 42));
        al_draw_filled_circle(cx, cy - 4, 17, col(46, 96, 52));
        al_draw_filled_circle(cx - 5 + h % 5, cy - 9, 11, col(70, 130, 66));
        if (h % 5 == 0) al_draw_filled_circle(cx + 6, cy - 2, 2.5f, col(230, 110, 80));
        return;
    }
    if (theme_ == 2) {   // 竹叢：三根粗細不同的竹子 + 頂端的葉子
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(18, 34, 26));
        for (int i = 0; i < 3; ++i) {
            float x = s.x + 5 + i * 10 + (h >> (i * 3)) % 4;
            float top = s.y - 18 - static_cast<float>((h >> (i * 4)) % 14);
            ALLEGRO_COLOR stalk = (h >> i) % 2 ? col(64, 120, 62) : col(80, 140, 70);
            al_draw_filled_rectangle(x - 3, top, x + 3, s.y + K, stalk);
            al_draw_line(x - 2, top, x - 2, s.y + K, col(120, 180, 100), 1);   // 亮邊
            for (float ny = top + 12; ny < s.y + K; ny += 14) al_draw_line(x - 3, ny, x + 3, ny, col(36, 70, 40), 2);   // 竹節
            al_draw_filled_triangle(x, top + 2, x + 13, top - 5, x + 3, top + 6, col(60, 120, 60));
            al_draw_filled_triangle(x, top + 4, x - 12, top - 2, x - 2, top + 8, col(50, 100, 52));
        }
        return;
    }
    if (theme_ == 3) {   // 岩壁：深色石塊；下面是地面時畫出比較亮的「正面」→ 有立體感
        al_draw_filled_rectangle(s.x, s.y, s.x + K, s.y + K, col(16, 13, 13));   // 岩壁頂面：比地面暗很多
        al_draw_filled_circle(s.x + h % 20 + 6, s.y + (h >> 5) % 20 + 6, 7, col(24, 20, 20));
        if (at(tx, ty + 1) != '#') {
            al_draw_filled_rectangle(s.x, s.y + K * 0.45f, s.x + K, s.y + K, col(38, 32, 30));
            al_draw_line(s.x + h % 16, s.y + K * 0.5f, s.x + h % 16 + 6, s.y + K - 2, col(36, 30, 28), 1.5f);
            al_draw_line(s.x, s.y + K * 0.45f, s.x + K, s.y + K * 0.45f, col(70, 60, 54), 2);
        }
        if (h % 11 == 0) {   // 牆裡的礦石（會反光）
            al_draw_filled_triangle(cx - 4, cy + 2, cx + 4, cy + 2, cx, cy - 8, col(120, 200, 230));
            al_draw_filled_triangle(cx + 2, cy + 4, cx + 9, cy + 4, cx + 6, cy - 3, col(90, 170, 210));
        }
        return;
    }
    // 墓園的樹：樹幹 + 兩層樹冠
    al_draw_filled_rectangle(cx - 3, cy + 2, cx + 3, cy + 14, col(50, 36, 28));
    al_draw_filled_circle(cx, cy - 2, 17, col(18, 34, 26));
    al_draw_filled_circle(cx - 4 + h % 5, cy - 6, 11, col(26, 46, 34));
}

void TileMap::visibleTombstones(const Camera& cam, std::vector<std::pair<int, int>>& out) const {
    int x0 = std::max(0, toTile(cam.pos.x) - 1), x1 = std::min(w_ - 1, toTile(cam.pos.x + cam.w) + 1);
    int y0 = std::max(0, toTile(cam.pos.y) - 1), y1 = std::min(h_ - 1, toTile(cam.pos.y + cam.h) + 2);
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            if (rows_[ty][tx] == 'T') out.emplace_back(tx, ty);
}

void TileMap::visibleTiles(const Camera& cam, char c, std::vector<std::pair<int, int>>& out) const {
    int x0 = std::max(0, toTile(cam.pos.x) - 1), x1 = std::min(w_ - 1, toTile(cam.pos.x + cam.w) + 1);
    int y0 = std::max(0, toTile(cam.pos.y) - 1), y1 = std::min(h_ - 1, toTile(cam.pos.y + cam.h) + 1);
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            if (rows_[ty][tx] == c) out.emplace_back(tx, ty);
}

void TileMap::drawTombstone(const Camera& cam, int tx, int ty) const {
    // 'T' 障礙物：墓園是墓碑、竹林是長青苔的大石頭、礦坑是礦車／木箱（都會依 y 座標排序）
    Vec2 s = cam.toScreen({static_cast<float>(tx * kTile), static_cast<float>(ty * kTile)});
    unsigned h = hashTile(tx, ty);
    float cx = s.x + kTile / 2.0f;
    float bottom = s.y + kTile - 3;
    int g = 96 + static_cast<int>(h % 24);
    al_draw_filled_ellipse(cx, bottom, 15, 5, col(0, 0, 0, 90));
    if (drawTileSprite(theme_, 'T', s, kTile)) return;
    if (theme_ == 0) {   // 小鎮：木桶、木箱、稻草堆
        int k = static_cast<int>(h % 3);
        if (k == 0) {
            al_draw_filled_rounded_rectangle(cx - 11, bottom - 26, cx + 11, bottom, 5, 5, col(140, 96, 56));
            al_draw_line(cx - 11, bottom - 19, cx + 11, bottom - 19, col(70, 60, 56), 2);
            al_draw_line(cx - 11, bottom - 7, cx + 11, bottom - 7, col(70, 60, 56), 2);
            al_draw_filled_ellipse(cx, bottom - 26, 11, 4, col(110, 74, 44));
        } else if (k == 1) {
            al_draw_filled_rectangle(cx - 12, bottom - 24, cx + 12, bottom, col(160, 120, 72));
            al_draw_rectangle(cx - 12, bottom - 24, cx + 12, bottom, col(90, 64, 40), 2);
            al_draw_line(cx - 12, bottom - 24, cx + 12, bottom, col(110, 80, 50), 2);
        } else {
            al_draw_filled_ellipse(cx, bottom - 10, 15, 12, col(210, 180, 90));
            al_draw_filled_ellipse(cx - 3, bottom - 15, 9, 5, col(235, 210, 120));
            al_draw_line(cx - 8, bottom - 6, cx + 9, bottom - 8, col(170, 140, 70), 1);
        }
        return;
    }
    if (theme_ == 2) {
        al_draw_filled_ellipse(cx, bottom - 10, 16, 13, col(g - 20, g - 14, g - 24));
        al_draw_filled_ellipse(cx - 4, bottom - 14, 9, 6, col(g + 10, g + 14, g));
        al_draw_filled_ellipse(cx + 3, bottom - 20, 10, 4, col(70, 120, 60));   // 青苔
        return;
    }
    if (theme_ == 3) {
        if (h % 2 == 0) {   // 礦車
            al_draw_filled_rectangle(cx - 14, bottom - 22, cx + 14, bottom - 6, col(96, 70, 50));
            al_draw_rectangle(cx - 14, bottom - 22, cx + 14, bottom - 6, col(50, 36, 28), 2);
            al_draw_filled_rectangle(cx - 11, bottom - 26, cx + 11, bottom - 20, col(60, 56, 64));   // 車裡的礦石
            al_draw_filled_circle(cx - 8, bottom - 4, 4, col(40, 40, 44));
            al_draw_filled_circle(cx + 8, bottom - 4, 4, col(40, 40, 44));
        } else {            // 木箱
            al_draw_filled_rectangle(cx - 12, bottom - 24, cx + 12, bottom, col(120, 88, 56));
            al_draw_rectangle(cx - 12, bottom - 24, cx + 12, bottom, col(60, 42, 28), 2);
            al_draw_line(cx - 12, bottom - 24, cx + 12, bottom, col(70, 50, 32), 2);
        }
        return;
    }
    if (h % 3 == 0) {   // 十字墓碑
        al_draw_filled_rectangle(cx - 4, bottom - 34, cx + 4, bottom, col(g, g, g + 8));
        al_draw_filled_rectangle(cx - 12, bottom - 27, cx + 12, bottom - 19, col(g, g, g + 8));
        al_draw_rectangle(cx - 4, bottom - 34, cx + 4, bottom, col(50, 50, 60), 1);
    } else {            // 圓頂墓碑
        al_draw_filled_rectangle(cx - 11, bottom - 22, cx + 11, bottom, col(g, g, g + 8));
        al_draw_filled_circle(cx, bottom - 22, 11, col(g, g, g + 8));
        al_draw_line(cx - 5, bottom - 20, cx + 5, bottom - 20, col(60, 60, 70), 2);
        al_draw_line(cx, bottom - 25, cx, bottom - 13, col(60, 60, 70), 2);
        al_draw_filled_rectangle(cx - 14, bottom - 4, cx + 14, bottom, col(g - 30, g - 30, g - 24));
    }
}
