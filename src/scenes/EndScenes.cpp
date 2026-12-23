#include "scenes/EndScenes.h"

#include "core/Game.h"
#include "scenes/GameScene.h"
#include "scenes/MenuScenes.h"
#include "scenes/TownScene.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using draw::col;

void drawStats(Game& game, const LevelStats& s, float y) {
    const float cx = Game::kWidth / 2.0f;
    ALLEGRO_FONT* f = game.font(22);
    std::vector<std::string> rows = {
        std::string("關卡　　第 ") + std::to_string(s.stage) + " 關．" + Level::stageName(s.stage) + "（" + difficultyRule(s.difficulty).name + "）",
        "存活時間　" + draw::formatTime(s.time),
        "點亮燈籠　" + std::to_string(s.lanternsLit) + " / " + std::to_string(s.lanternsTotal) + " 盞",
        "擊倒妖靈　" + std::to_string(s.kills),
        "等級　　　Lv" + std::to_string(s.level) + "　　金幣　" + std::to_string(s.coins),
    };
    // 輸掉時告訴玩家差多少：Boss 還剩幾 % 血（下一次知道要再加把勁）
    if (s.bossHpLeft > 0) rows.insert(rows.begin() + 3, std::string(Level::bossName(s.stage)) + "剩餘　" + std::to_string(static_cast<int>(std::ceil(s.bossHpLeft * 100))) + "% 血量");
    draw::panel(cx - 230, y, cx + 230, y + 22 + rows.size() * 34.0f, 190);
    float ty = y + 14;
    for (const auto& r : rows) {
        draw::text(f, col(230, 230, 240), cx - 200, ty, 0, r);
        ty += 34;
    }
}

// 「金幣 +N 帶回小鎮（現在共有 M 枚）」：讓玩家知道輸了也有進度
void drawCoinNote(Game& game, const LevelStats& s, float y) {
    std::string t = "帶回小鎮的金幣 +" + std::to_string(s.coins) + "（現在共有 " + std::to_string(game.save().coins) + " 枚，可以到鐵匠鋪強化）";
    draw::text(game.font(20), col(255, 225, 140), Game::kWidth / 2.0f, y, ALLEGRO_ALIGN_CENTRE, t);
}

// ---------------- Game Over ----------------
GameOverScene::GameOverScene(Game& game, LevelStats stats, bool timeUp)
    : Scene(game), stats_(stats), timeUp_(timeUp), menu_({"重新開始  Restart", "回小鎮"}, Game::kWidth / 2.0f, 540) {}

void GameOverScene::onEnter() {
    game_.audio().stopMusic();
    game_.audio().playSfx("gameover");
}

void GameOverScene::update(float dt) {
    t_ += dt;
    if (t_ < 0.5f) return;
    switch (menu_.update(game_.input(), &game_.audio())) {
    case 0: game_.scenes().request(std::make_unique<GameScene>(game_, stats_.stage)); break;
    case 1: game_.scenes().request(std::make_unique<TownScene>(game_)); break;
    default: break;
    }
}

void GameOverScene::draw() {
    al_clear_to_color(col(16, 8, 12));
    const float cx = Game::kWidth / 2.0f;
    draw::text(game_.font(72), col(230, 90, 80), cx, 90, ALLEGRO_ALIGN_CENTRE, "GAME OVER");
    draw::text(game_.font(24), col(220, 200, 200), cx, 190, ALLEGRO_ALIGN_CENTRE,
               timeUp_ ? std::string("夜晚結束前沒能打倒") + Level::bossName(stats_.stage) : std::string("小燈的燈火熄滅了"));
    drawStats(game_, stats_, 250);
    drawCoinNote(game_, stats_, 495);
    menu_.draw(game_.font(28));
}

// ---------------- 過關結算 ----------------
// 第 1、2 關過關後回小鎮（下一關在告示板解鎖），第 3 關過關後播結局
ResultScene::ResultScene(Game& game, LevelStats stats)
    : Scene(game), stats_(stats),
      menu_({stats.stage < 3 ? std::string("回到小鎮") : std::string("迎接黎明（結局）"), "回主選單"}, Game::kWidth / 2.0f, 540) {}

void ResultScene::update(float dt) {
    t_ += dt;
    if (t_ < 0.5f) return;
    switch (menu_.update(game_.input(), &game_.audio())) {
    case 0:
        if (stats_.stage < 3) game_.scenes().request(std::make_unique<TownScene>(game_));
        else game_.scenes().request(std::make_unique<EndingScene>(game_));
        break;
    case 1: game_.scenes().request(std::make_unique<MenuScene>(game_)); break;
    default: break;
    }
}

void ResultScene::draw() {
    drawNightBackground(t_ + 10.0f);
    al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, col(255, 210, 160, 40));
    const float cx = Game::kWidth / 2.0f;
    draw::text(game_.font(64), col(255, 225, 150), cx, 80, ALLEGRO_ALIGN_CENTRE,
               "第 " + std::to_string(stats_.stage) + " 夜　過關！");
    draw::text(game_.font(24), col(240, 235, 220), cx, 178, ALLEGRO_ALIGN_CENTRE,
               std::string(Level::bossName(stats_.stage)) + "倒下了，" + Level::stageName(stats_.stage) + "迎來了黎明。");
    drawStats(game_, stats_, 230);
    drawCoinNote(game_, stats_, 480);
    menu_.draw(game_.font(28));
}

// ---------------- 結局 ----------------
void EndingScene::onEnter() {
    game_.audio().playMusic("ending");
    game_.save().seen.insert("ending");
    game_.writeSave();
}

void EndingScene::update(float dt) {
    t_ += dt;
    Input& in = game_.input();
    if (textT_ < 0) {   // 第一階段：天慢慢亮，1.5 秒後播結局對話
        if (t_ > 1.5f && !dialogue_.active()) {
            const auto& lines = game_.story().get("ending");
            if (lines.empty()) textT_ = 0;
            else dialogue_.start(lines);
        }
        if (dialogue_.update(dt, in, &game_.audio())) textT_ = 0;
        return;
    }
    textT_ += dt;
    if (textT_ > 3.0f && (in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE) || in.mouseClicked()))
        game_.scenes().request(std::make_unique<MenuScene>(game_));
}

void EndingScene::draw() {
    const float W = Game::kWidth, H = Game::kHeight, cx = W / 2.0f;
    // 天空：從深藍色的夜晚，慢慢變成橘色的黎明（用很多條橫帶做出漸層）
    float dawn = std::min(1.0f, t_ / 10.0f);
    for (int i = 0; i < 24; ++i) {
        float k = i / 23.0f;   // 0 = 最上面，1 = 地平線
        int r = static_cast<int>(10 + (40 + 215 * k) * dawn), g = static_cast<int>(12 + (40 + 130 * k) * dawn),
            b = static_cast<int>(30 + (60 - 10 * k) * dawn);
        al_draw_filled_rectangle(0, H * i / 24, W, H * (i + 1) / 24 + 1, col(std::min(r, 255), std::min(g, 255), std::min(b, 255)));
    }
    // 太陽從地平線升起
    float sunY = H * 0.78f - 120 * dawn;
    al_draw_filled_circle(cx, sunY, 90, col(255, 220, 140, static_cast<int>(60 * dawn)));
    al_draw_filled_circle(cx, sunY, 56, col(255, 230, 160, static_cast<int>(255 * dawn)));
    // 小鎮的剪影：屋頂和三盞點亮的燈籠
    al_draw_filled_rectangle(0, H * 0.78f, W, H, col(24, 20, 26));
    for (int i = 0; i < 9; ++i) {
        float x = 70 + i * 140.0f, h = 40 + (i * 37) % 50;
        al_draw_filled_rectangle(x - 40, H * 0.78f - h, x + 40, H * 0.78f, col(24, 20, 26));
        al_draw_filled_triangle(x - 52, H * 0.78f - h, x + 52, H * 0.78f - h, x, H * 0.78f - h - 36, col(24, 20, 26));
    }
    for (int i = 0; i < 3; ++i) {
        float x = cx - 300 + i * 300.0f, y = H * 0.78f - 12;
        al_draw_filled_circle(x, y, 22, col(255, 190, 90, 60));
        al_draw_filled_rectangle(x - 6, y - 8, x + 6, y + 6, col(255, 200, 110));
    }
    if (textT_ < 0) {   // 對話中：只畫天空和小鎮
        dialogue_.draw(game_);
        return;
    }
    static const char* lines[] = {
        "三個漫長的夜晚過去了。",
        "墓園、竹林、廢礦坑的燈籠都重新亮了起來，",
        "妖靈們再也不敢靠近小鎮。",
        "守夜人小燈提著燈籠，迎接了久違的黎明。",
    };
    float y = 110;
    for (int i = 0; i < 4; ++i) {
        float a = std::clamp((textT_ - 0.5f - i * 1.6f) / 1.2f, 0.0f, 1.0f);
        if (a > 0) draw::text(game_.font(28), draw::fade(col(255, 245, 230), a), cx, y, ALLEGRO_ALIGN_CENTRE, lines[i]);
        y += 52;
    }
    float a = std::clamp((textT_ - 7.0f) / 1.0f, 0.0f, 1.0f);
    if (a > 0) {
        draw::text(game_.boldFont(44), draw::fade(col(255, 225, 150), a), cx, 340, ALLEGRO_ALIGN_CENTRE, "燈火守夜人　完");
        draw::text(game_.font(18), draw::fade(col(240, 230, 220), a), cx, 400, ALLEGRO_ALIGN_CENTRE, "感謝遊玩！　按 Enter 回主選單");
    }
}
