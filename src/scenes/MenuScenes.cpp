#include "scenes/MenuScenes.h"

#include "core/Game.h"
#include "scenes/GameScene.h"
#include "scenes/TownScene.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>
#include <string>

using draw::col;

// ---------------- 共用背景 ----------------
void drawNightBackground(float t) {
    const float W = Game::kWidth, H = Game::kHeight;
    for (int i = 0; i < 24; ++i) {   // 夜空漸層
        float k = i / 23.0f;
        al_draw_filled_rectangle(0, H * i / 24, W, H * (i + 1) / 24 + 1,
                                 col(static_cast<int>(10 + 22 * k), static_cast<int>(12 + 18 * k), static_cast<int>(30 + 20 * k)));
    }
    for (int i = 0; i < 90; ++i) {   // 星星（位置固定，亮度閃爍）
        unsigned h = static_cast<unsigned>(i) * 2654435761u;
        float x = static_cast<float>(h % 1280), y = static_cast<float>((h >> 11) % 420);
        float tw = 0.5f + 0.5f * std::sin(t * (1.0f + i % 5) + i);
        al_draw_filled_circle(x, y, 1.2f, col(255, 255, 230, static_cast<int>(80 + 150 * tw)));
    }
    al_draw_filled_circle(1040, 120, 46, col(250, 240, 200));   // 月亮
    al_draw_filled_circle(1060, 108, 44, col(24, 26, 46));
    // 地面剪影：墓碑、石燈籠
    al_draw_filled_rectangle(0, H - 120, W, H, col(12, 16, 18));
    for (int i = 0; i < 14; ++i) {
        float x = 40 + i * 95.0f + (i % 3) * 13, y = H - 120;
        float h = 26 + (i * 37 % 20);
        al_draw_filled_rectangle(x - 12, y - h, x + 12, y + 2, col(12, 16, 18));
        al_draw_filled_circle(x, y - h, 12, col(12, 16, 18));
    }
    // 飄上去的燈火
    for (int i = 0; i < 18; ++i) {
        float speed = 18 + (i * 7 % 20);
        float x = 60 + (i * 173 % 1160) + std::sin(t * 0.8f + i) * 20;
        float y = H - std::fmod(t * speed + i * 97, H + 60);
        float a = std::min(1.0f, y / 300.0f);
        al_draw_filled_circle(x, y, 10, col(255, 170, 70, static_cast<int>(40 * a)));
        al_draw_filled_circle(x, y, 4, col(255, 210, 130, static_cast<int>(220 * a)));
    }
}

// ---------------- 標題 ----------------
void TitleScene::onEnter() { game_.audio().playMusic("menu"); }

void TitleScene::update(float dt) {
    t_ += dt;
    Input& in = game_.input();
    if (t_ > 0.5f && (in.anyKeyPressed() || in.mouseClicked())) game_.scenes().request(std::make_unique<MenuScene>(game_));
}

void TitleScene::draw() {
    drawNightBackground(t_);
    const float cx = Game::kWidth / 2.0f;
    float rise = std::max(0.0f, 1.0f - t_ / 1.2f) * 30;
    float a = std::min(1.0f, t_ / 1.2f);
    draw::text(game_.font(96), draw::fade(col(255, 215, 140), a), cx, 170 + rise, ALLEGRO_ALIGN_CENTRE, "燈火守夜人");
    draw::text(game_.font(30), draw::fade(col(210, 200, 230), a), cx, 300 + rise, ALLEGRO_ALIGN_CENTRE, "Lantern Keeper");
    if (t_ > 1.0f && std::fmod(t_, 1.2f) < 0.8f)
        draw::text(game_.font(24), col(240, 240, 240), cx, 480, ALLEGRO_ALIGN_CENTRE, "按任意鍵開始");
}

// ---------------- 主選單 ----------------
MenuScene::MenuScene(Game& game)
    : Scene(game), menu_({"開始遊戲  Start", "設定  Settings", "說明  About", "離開  Exit"}, Game::kWidth / 2.0f, 330) {}

void MenuScene::onEnter() { game_.audio().playMusic("menu"); }

void MenuScene::update(float dt) {
    t_ += dt;
    switch (menu_.update(game_.input(), &game_.audio())) {
    case 0: game_.scenes().request(std::make_unique<TownScene>(game_)); break;   // 先進小鎮（第一次會播開場劇情）
    case 1: game_.scenes().request(std::make_unique<SettingsScene>(game_)); break;
    case 2: game_.scenes().request(std::make_unique<AboutScene>(game_)); break;
    case 3: game_.quit(); break;
    default: break;
    }
}

void MenuScene::draw() {
    drawNightBackground(t_ + 3.0f);
    draw::text(game_.font(64), col(255, 215, 140), Game::kWidth / 2.0f, 140, ALLEGRO_ALIGN_CENTRE, "燈火守夜人");
    menu_.draw(game_.font(30));
    const SaveData& s = game_.save();
    if (s.cleared > 0 || s.coins > 0 || !s.seen.empty())
        draw::text(game_.font(18), col(200, 195, 215), Game::kWidth / 2.0f, 580, ALLEGRO_ALIGN_CENTRE,
                   "存檔：已通過 " + std::to_string(s.cleared) + " / 3 夜．金幣 " + std::to_string(s.coins) + "（設定裡可以重置存檔）");
}

// ---------------- 設定 ----------------
SettingsScene::SettingsScene(Game& game) : Scene(game), panel_(game, true, 40) {}

void SettingsScene::update(float dt) {
    t_ += dt;
    if (panel_.update(game_.input())) game_.scenes().request(std::make_unique<MenuScene>(game_));
}

void SettingsScene::draw() {
    drawNightBackground(t_ + 3.0f);
    panel_.draw(false);
}

// ---------------- 說明 ----------------
void AboutScene::update(float dt) {
    t_ += dt;
    Input& in = game_.input();
    if (t_ > 0.3f && (in.anyKeyPressed() || in.mouseClicked())) game_.scenes().request(std::make_unique<MenuScene>(game_));
}

void AboutScene::draw() {
    drawNightBackground(t_ + 3.0f);
    const float cx = Game::kWidth / 2.0f;
    const float left = cx - 350, maxW = 700;   // 面板 cx±400，左右各留 50
    draw::panel(cx - 400, 60, cx + 400, 650, 200);
    draw::text(game_.font(40), col(255, 215, 140), cx, 80, ALLEGRO_ALIGN_CENTRE, "說明");
    ALLEGRO_FONT* f = game_.font(22);
    ALLEGRO_FONT* fb = game_.boldFont(22);
    const ALLEGRO_COLOR textCol = col(225, 225, 235);

    // 1. 故事與目標：長句子用 wrapText 自動換行，不會超出面板
    float y = 150;
    static const char* story[] = {
        "每到夜晚，妖靈會從四面八方湧向小鎮。",
        "從小鎮的告示板選擇難度後出發，走遍地圖、點亮所有石燈籠，夜晚的主人就會現身；打倒它就能迎來黎明。",
        "打倒妖靈會掉落魂珠和金幣；金幣可以在小鎮的鐵匠鋪買強化。",
    };
    for (const char* s : story) y += 34 * draw::wrapText(f, textCol, left, y, maxW, 34, s, 0) + 8;

    // 2. 操作：左欄按鍵、右欄說明，對齊成表格
    y += 14;
    al_draw_line(left, y - 10, left + maxW, y - 10, col(200, 170, 110, 90), 1);
    struct Row { const char* key; const char* desc; };
    static const Row rows[] = {
        {"W A S D", "移動（武器會自動攻擊）"},
        {"Space", "衝刺（衝刺途中無敵，冷卻 2 秒）"},
        {"Q", "燈火爆發（能量集滿後使用）"},
        {"E", "小鎮裡和 NPC 說話、看告示板；對話時跳下一句"},
        {"1 2 3／滑鼠", "升級時選卡片（Lv5 的武器可以進化）"},
        {"ESC", "暫停選單"},
        {"F11", "切換全螢幕"},
    };
    for (const Row& r : rows) {
        draw::text(fb, col(255, 215, 140), left, y, 0, r.key);
        draw::wrapText(f, textCol, left + 190, y, maxW - 190, 34, r.desc, 0);
        y += 36;
    }
    draw::text(game_.font(18), col(170, 170, 180), cx, 612, ALLEGRO_ALIGN_CENTRE, "按任意鍵返回");
}
