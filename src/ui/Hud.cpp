#include "ui/Hud.h"

#include "core/Game.h"
#include "entities/Boss.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using draw::col;
using draw::fade;

namespace {
const float W = Game::kWidth, H = Game::kHeight;

// 圓形技能鈕：ratio = 冷卻或充能進度（1 = 可以用）
void skillButton(Game& game, float cx, float cy, float ratio, ALLEGRO_COLOR ready, const char* name, const char* key,
                 const std::string& status, double now) {
    bool ok = ratio >= 1.0f;
    float pulse = ok ? 0.5f + 0.5f * static_cast<float>(std::sin(now * 6)) : 0.0f;
    if (ok) al_draw_filled_circle(cx, cy, 34 + pulse * 4, fade(ready, 0.25f));
    al_draw_filled_circle(cx, cy, 29, col(14, 14, 22, 210));
    // 由下往上填滿的進度
    if (ratio > 0) al_draw_filled_circle(cx, cy, 25 * std::sqrt(std::clamp(ratio, 0.0f, 1.0f)), fade(ready, ok ? 0.55f : 0.3f));
    al_draw_arc(cx, cy, 29, -PI / 2, 2 * PI * std::clamp(ratio, 0.0f, 1.0f), ok ? ready : col(150, 150, 170), 4);
    draw::text(game.boldFont(16), ok ? col(255, 255, 255) : col(170, 170, 185), cx, cy - 17, ALLEGRO_ALIGN_CENTRE, name);
    // 狀態文字：還要等幾秒／充能百分比／就緒
    draw::text(game.boldFont(15), ok ? col(255, 250, 200) : col(210, 210, 225), cx, cy + 2, ALLEGRO_ALIGN_CENTRE, status);
    // 按鍵提示（鍵帽）
    ALLEGRO_FONT* f = game.boldFont(13);
    float kw = al_get_text_width(f, key) + 12.0f;
    al_draw_filled_rounded_rectangle(cx - kw / 2, cy + 33, cx + kw / 2, cy + 51, 4, 4, col(230, 225, 210));
    al_draw_text(f, col(30, 30, 40), cx, cy + 34, ALLEGRO_ALIGN_CENTRE, key);
}
}  // namespace

void Hud::draw(Game& game, const Level& level) {
    const Player& p = level.player();
    double now = al_get_time();
    float dt = lastTime_ > 0 ? static_cast<float>(now - lastTime_) : 0.0f;
    lastTime_ = now;
    // 字級：HUD 小字至少 16px（1280x720 下 13px 太小，看不清楚）
    ALLEGRO_FONT* f16 = game.font(16);
    ALLEGRO_FONT* f18 = game.font(18);

    // ---- 低血量：畫面四周泛紅 ----
    float hpK = p.hp / p.maxHp;
    if (hpK < 0.3f && !p.dead()) {
        float a = (0.3f - hpK) / 0.3f * (0.6f + 0.4f * static_cast<float>(std::sin(now * 5)));
        for (int i = 0; i < 12; ++i) {
            int alpha = static_cast<int>(a * (12 - i) * 9);
            float m = i * 8.0f;
            al_draw_rectangle(m, m, W - m, H - m, col(200, 0, 0, alpha), 8);
        }
    }

    // ---- 電影黑邊（Boss 登場）----
    float cin = level.cinema();
    if (cin > 0) {
        al_draw_filled_rectangle(0, 0, W, 80 * cin, col(0, 0, 0));
        al_draw_filled_rectangle(0, H - 80 * cin, W, H, col(0, 0, 0));
    }
    const Boss* boss = level.boss();
    // 每一關 Boss 的主題色：墓園紫、竹林綠、礦坑橘（發怒後一律紅色）
    static const ALLEGRO_COLOR kBossCol[] = {col(140, 90, 230), col(140, 90, 230), col(90, 180, 80), col(230, 130, 40)};
    static const ALLEGRO_COLOR kNameCol[] = {col(225, 210, 255), col(225, 210, 255), col(200, 245, 180), col(255, 215, 160)};
    const int sc = std::clamp(level.stage(), 1, 3);   // 用來查主題色
    if (boss && boss->introPlaying()) {
        // 登場字卡：名字從左邊滑進來
        float k = boss->introProgress();
        float a = std::clamp((k - 0.35f) / 0.2f, 0.0f, 1.0f) * std::clamp((1.0f - k) / 0.1f, 0.0f, 1.0f);
        float slide = (1.0f - std::min(1.0f, (k - 0.35f) / 0.25f)) * 80;
        float y = H - 250;
        al_draw_filled_rectangle(0, y - 10, W * 0.62f, y + 132, col(0, 0, 0, static_cast<int>(150 * a)));
        draw::text(game.font(20), fade(kNameCol[sc], a), 64 - slide, y, 0, boss->title());
        draw::text(game.boldFont(52), fade(col(245, 235, 255), a), 60 - slide, y + 18, 0, boss->name());
        al_draw_line(60 - slide, y + 92, 700 - slide, y + 92, fade(kBossCol[sc], a), 2);
        draw::text(game.font(18), fade(col(220, 210, 230), a), 64 - slide, y + 100, 0, boss->description());
        return;   // 演出時不顯示其他介面
    }
    if (cin > 0.5f) return;

    // ---- 最上方：經驗條（整個畫面寬）----
    float expK = static_cast<float>(p.exp) / p.expToNext();
    al_draw_filled_rectangle(0, 0, W, 10, col(10, 12, 24, 220));
    al_draw_filled_rectangle(0, 0, W * expK, 10, col(80, 190, 255));
    al_draw_filled_rectangle(0, 0, W * expK, 3, col(190, 235, 255));
    al_draw_line(0, 10, W, 10, col(0, 0, 0, 160), 1);

    // ---- 左上：等級 + 血條 ----
    draw::panel(12, 18, 320, 76, 150);
    ALLEGRO_FONT* lvF = game.boldFont(22);
    draw::text(lvF, col(150, 220, 255), 24, 26, 0, "Lv" + std::to_string(p.level));
    float hx = 92, hy = 30, hw = 214, hh = 22;
    al_draw_filled_rounded_rectangle(hx, hy, hx + hw, hy + hh, 4, 4, col(20, 16, 22, 230));
    ALLEGRO_COLOR hpCol = hpK > 0.5f ? col(90, 210, 100) : (hpK > 0.3f ? col(240, 190, 60) : col(235, 60, 55));
    if (hpK > 0) al_draw_filled_rounded_rectangle(hx + 2, hy + 2, hx + 2 + (hw - 4) * hpK, hy + hh - 2, 3, 3, hpCol);
    al_draw_filled_rectangle(hx + 2, hy + 2, hx + 2 + (hw - 4) * hpK, hy + 6, col(255, 255, 255, 60));   // 亮面
    al_draw_rounded_rectangle(hx, hy, hx + hw, hy + hh, 4, 4, col(240, 230, 210, 180), 1.5f);
    draw::text(game.boldFont(15), col(255, 255, 255), hx + hw / 2, hy + 2, ALLEGRO_ALIGN_CENTRE,
               std::to_string(static_cast<int>(std::ceil(p.hp))) + " / " + std::to_string(static_cast<int>(p.maxHp)));
    if (level.sheltered() && p.hp < p.maxHp) {
        draw::text(f16, col(150, 255, 160), hx, hy + hh + 1, 0, "燈火庇護：回血中");
    }
    if (p.revives > 0) {   // 鐵匠鋪的「不滅燈油」：還可以復活幾次
        al_draw_filled_ellipse(hx + hw - 70, hy + hh + 11, 6, 3, col(200, 160, 70));
        al_draw_filled_ellipse(hx + hw - 70, hy + hh + 6, 2.5f, 4, col(255, 220, 120));
        draw::text(f16, col(255, 220, 140), hx + hw, hy + hh + 1, ALLEGRO_ALIGN_RIGHT, "復活 ×" + std::to_string(p.revives));
    }

    // 武器：名字 + 等級點點
    float wy = 86;
    for (const auto& w : p.weapons) {
        UpgradeId wid = static_cast<UpgradeId>(w->type());
        const bool evo = w->evolved();   // 進化後：換名字、紅金色、點點全滿
        draw::panel(12, wy, 210, wy + 26, 120);
        if (evo) al_draw_rounded_rectangle(12, wy, 210, wy + 26, 8, 8, col(255, 130, 70), 2);
        draw::text(f16, evo ? col(255, 170, 100) : col(255, 225, 180), 22, wy + 3, 0, upgradeName(evo ? evolutionOf(wid) : wid));
        for (int i = 0; i < 5; ++i) {
            float px = 130 + i * 15.0f, py = wy + 13;
            if (i < w->level()) al_draw_filled_circle(px, py, 4.5f, evo ? col(255, 90, 70) : col(255, 190, 80));
            else al_draw_circle(px, py, 4, col(140, 130, 120), 1.2f);
        }
        wy += 30;
    }

    // ---- 上方中央：夜晚倒數 + 燈籠 ----
    float left = level.nightLeft();
    ALLEGRO_COLOR timeCol = left < 60 ? col(255, 110, 90) : col(255, 255, 255);
    draw::panel(W / 2 - 110, 16, W / 2 + 110, 132, 150);
    std::string nightTxt = level.allLit() ? "黎明前" : "夜晚剩餘";
    if (level.difficulty() != Difficulty::Normal) nightTxt = std::string(difficultyRule(level.difficulty()).name) + "．" + nightTxt;
    draw::text(f16, level.difficulty() == Difficulty::Nightmare ? col(255, 140, 140) : col(190, 190, 210), W / 2, 20, ALLEGRO_ALIGN_CENTRE, nightTxt);
    draw::text(game.boldFont(34), timeCol, W / 2, 36, ALLEGRO_ALIGN_CENTRE, draw::formatTime(left));
    int total = static_cast<int>(level.lanterns().size());
    std::string lanternTxt = level.allLit() ? std::string("燈籠全亮！打倒") + Level::bossName(level.stage())
                                            : "點亮石燈籠 " + std::to_string(level.lanternsLit()) + " / " + std::to_string(total);
    draw::text(game.boldFont(16), level.allLit() ? col(255, 150, 130) : col(255, 210, 140), W / 2, 106, ALLEGRO_ALIGN_CENTRE, lanternTxt);
    for (int i = 0; i < total; ++i) {
        float x = W / 2 - (total - 1) * 16.0f + i * 32.0f, y = 92;
        bool lit = i < level.lanternsLit();
        if (lit) al_draw_filled_circle(x, y, 11, col(255, 180, 70, 70));
        al_draw_filled_triangle(x - 8, y - 6, x + 8, y - 6, x, y - 12, lit ? col(255, 200, 110) : col(90, 90, 100));
        al_draw_filled_rectangle(x - 5, y - 6, x + 5, y + 4, lit ? col(255, 180, 70) : col(60, 60, 70));
        al_draw_rectangle(x - 5, y - 6, x + 5, y + 4, col(20, 20, 20), 1);
    }

    // ---- 右上：金幣、擊倒數 ----
    LevelStats st = level.stats();
    draw::panel(W - 172, 18, W - 12, 76, 150);
    al_draw_filled_circle(W - 152, 34, 8, col(230, 180, 50));
    al_draw_filled_circle(W - 152, 34, 4.5f, col(255, 225, 110));
    draw::text(game.boldFont(20), col(255, 230, 130), W - 136, 22, 0, std::to_string(p.coins));
    al_draw_filled_circle(W - 152, 60, 7, col(200, 195, 210));   // 小骷髏
    al_draw_filled_circle(W - 155, 59, 1.8f, col(30, 30, 40));
    al_draw_filled_circle(W - 149, 59, 1.8f, col(30, 30, 40));
    draw::text(f18, col(220, 220, 230), W - 136, 49, 0, "擊倒 " + std::to_string(st.kills));

    // ---- 左下：技能鈕 ----
    char buf[32];
    if (p.dashCd.ready()) std::snprintf(buf, sizeof buf, "就緒");
    else std::snprintf(buf, sizeof buf, "%.1f 秒", p.dashCd.remaining());
    skillButton(game, 54, H - 82, p.dashCd.progress(), col(140, 220, 255), "衝刺", "Space", buf, now);
    float eK = p.energy / Player::kMaxEnergy;
    if (eK >= 1.0f) std::snprintf(buf, sizeof buf, "就緒");
    else std::snprintf(buf, sizeof buf, "%d%%", static_cast<int>(eK * 100));
    skillButton(game, 130, H - 82, eK, col(255, 200, 80), "爆發", "Q", buf, now);

    // ---- Boss 血條 ----
    if (boss) {
        float k = std::max(0.0f, boss->hp / boss->maxHp);
        if (bossTrail_ < k) bossTrail_ = k;
        bossTrail_ = std::max(k, bossTrail_ - dt * 0.35f);   // 白色殘影慢慢追上
        float bw = 640, bx = W / 2 - bw / 2, by = H - 58;
        bool p2 = boss->phase() >= 2;
        draw::text(game.boldFont(20), p2 ? col(255, 150, 130) : kNameCol[sc], W / 2, by - 30, ALLEGRO_ALIGN_CENTRE,
                   p2 ? boss->angryName() : boss->name());
        al_draw_filled_rectangle(bx - 3, by - 3, bx + bw + 3, by + 21, col(0, 0, 0, 200));
        al_draw_filled_rectangle(bx, by, bx + bw * bossTrail_, by + 18, col(255, 245, 230));
        al_draw_filled_rectangle(bx, by, bx + bw * k, by + 18, p2 ? col(220, 60, 50) : kBossCol[sc]);
        al_draw_filled_rectangle(bx, by, bx + bw * k, by + 5, col(255, 255, 255, 50));
        al_draw_rectangle(bx - 3, by - 3, bx + bw + 3, by + 21, col(230, 210, 170, 200), 2);
        for (float m : boss->phaseMarks())   // 換階段的刻度
            al_draw_line(bx + bw * m, by - 3, bx + bw * m, by + 21, col(255, 255, 255, 160), 2);
        if (const char* st2 = boss->statusText()) {   // 例如竹林大妖暈眩時的弱點提示
            float pulse = 0.6f + 0.4f * static_cast<float>(std::sin(now * 8));
            draw::text(game.boldFont(17), fade(col(255, 235, 90), pulse), W / 2, by + 24, ALLEGRO_ALIGN_CENTRE, st2);
        }
        if (boss->invulnerable()) draw::text(f16, col(255, 230, 160), W / 2, by - 1, ALLEGRO_ALIGN_CENTRE, "無敵");
    }

    // ---- 提示橫幅（標題 + 一行說明）----
    if (level.bannerAlpha() > 0 && !level.banner().empty()) {
        float a = level.bannerAlpha();
        bool hasSub = !level.bannerSub().empty();
        float y = 150, h = hasSub ? 76 : 48;   // 在計時面板（到 y=132）下面
        for (int i = 0; i < 20; ++i) {   // 中間深、兩側淡的背景帶
            float x0 = W * i / 20, x1 = W * (i + 1) / 20;
            float edge = 1.0f - std::fabs(i - 9.5f) / 10.0f;
            al_draw_filled_rectangle(x0, y, x1, y + h, col(0, 0, 0, static_cast<int>(170 * a * edge)));
        }
        draw::text(game.boldFont(28), fade(col(255, 225, 150), a), W / 2, y + 6, ALLEGRO_ALIGN_CENTRE, level.banner());
        if (hasSub) draw::text(game.font(19), fade(col(230, 230, 240), a), W / 2, y + 45, ALLEGRO_ALIGN_CENTRE, level.bannerSub());
    }
}
