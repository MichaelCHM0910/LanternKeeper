#include "ui/LevelUpPanel.h"

#include "core/Game.h"
#include "core/Input.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <string>

using draw::col;

namespace {
constexpr float kCardW = 290, kCardH = 360, kGap = 40, kCardY = 190;
constexpr float kFlipTime = 0.28f, kStagger = 0.09f, kInputDelay = 0.4f;
}  // namespace

void LevelUpPanel::open(std::vector<UpgradeId> options, std::vector<int> nextLevels) {
    options_ = std::move(options);
    nextLevels_ = std::move(nextLevels);
    t_ = 0;
    hover_ = 0;
}

float LevelUpPanel::cardX(int i) const {
    int n = static_cast<int>(options_.size());
    float total = n * kCardW + (n - 1) * kGap;
    return (Game::kWidth - total) / 2 + i * (kCardW + kGap);
}

int LevelUpPanel::update(float dt, const Input& in) {
    t_ += dt;
    if (t_ < kInputDelay) return -1;   // 剛跳出來時不接受輸入，避免移動中誤按
    int n = static_cast<int>(options_.size());

    Vec2 m = in.mouse();
    for (int i = 0; i < n; ++i) {
        bool inside = m.x >= cardX(i) && m.x <= cardX(i) + kCardW && m.y >= kCardY && m.y <= kCardY + kCardH;
        if (inside && in.mouseMoved()) hover_ = i;
        if (inside && in.mouseClicked()) return i;
    }
    if (in.pressed(ALLEGRO_KEY_1) && n >= 1) return 0;
    if (in.pressed(ALLEGRO_KEY_2) && n >= 2) return 1;
    if (in.pressed(ALLEGRO_KEY_3) && n >= 3) return 2;
    if (in.pressed(ALLEGRO_KEY_LEFT) || in.pressed(ALLEGRO_KEY_A)) hover_ = (hover_ + n - 1) % n;
    if (in.pressed(ALLEGRO_KEY_RIGHT) || in.pressed(ALLEGRO_KEY_D)) hover_ = (hover_ + 1) % n;
    if (in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_E)) return hover_;
    return -1;
}

void LevelUpPanel::draw(Game& game) const {
    al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, col(0, 0, 10, 150));
    draw::text(game.font(40), col(255, 225, 150), Game::kWidth / 2.0f, 100, ALLEGRO_ALIGN_CENTRE, "升級！選擇一項強化");

    ALLEGRO_FONT* fName = game.font(28);
    ALLEGRO_FONT* fSmall = game.font(18);
    ALLEGRO_FONT* fDesc = game.font(18);
    for (int i = 0; i < static_cast<int>(options_.size()); ++i) {
        // 翻牌：寬度從 0 → 1，前半段顯示背面，後半段顯示正面
        float p = std::clamp((t_ - i * kStagger) / kFlipTime, 0.0f, 1.0f);
        float sx = std::fabs(std::cos(p * PI));   // 1 → 0 → 1
        bool front = p >= 0.5f;
        float cx = cardX(i) + kCardW / 2;
        float hw = kCardW / 2 * std::max(0.02f, sx);
        float y0 = kCardY - (front && i == hover_ ? 10.0f : 0.0f);
        float y1 = y0 + kCardH;

        if (!front) {
            al_draw_filled_rounded_rectangle(cx - hw, y0, cx + hw, y1, 12, 12, col(70, 40, 30));
            al_draw_rounded_rectangle(cx - hw, y0, cx + hw, y1, 12, 12, col(230, 180, 90), 3);
            continue;
        }
        UpgradeId id = options_[i];
        const bool evo = isEvolution(id);
        bool weapon = isWeaponUpgrade(id) || evo;
        ALLEGRO_COLOR border = i == hover_ ? col(255, 230, 140) : col(170, 140, 90);
        if (evo) {   // 進化卡：外面有一圈呼吸的紅金色光
            float pulse = 0.5f + 0.5f * std::sin(t_ * 5);
            border = col(255, 170, 60);
            for (int g = 4; g >= 1; --g)
                al_draw_rounded_rectangle(cx - hw - g * 3, y0 - g * 3, cx + hw + g * 3, y1 + g * 3, 14, 14,
                                          col(255, 110, 40, static_cast<int>((26 + 34 * pulse))), 5);
        }
        al_draw_filled_rounded_rectangle(cx - hw, y0, cx + hw, y1, 12, 12, evo ? col(62, 24, 22, 250) : col(28, 24, 36, 245));
        al_draw_rounded_rectangle(cx - hw, y0, cx + hw, y1, 12, 12, border, i == hover_ ? 4.0f : 2.0f);
        if (sx < 0.8f) continue;   // 還在翻，先不畫文字

        draw::text(fSmall, col(160, 160, 170), cx - kCardW / 2 + 18, y0 + 14, 0, "[" + std::to_string(i + 1) + "]");
        draw::text(fSmall, weapon ? col(255, 170, 90) : col(140, 210, 255), cx + kCardW / 2 - 18, y0 + 14,
                   ALLEGRO_ALIGN_RIGHT, evo ? "武器進化" : weapon ? "武器" : (id == UpgradeId::Heal ? "補給" : "被動"));
        // 圖示（先用圓形 + 顏色代替，之後換成圖片）
        al_draw_filled_circle(cx, y0 + 105, 42, weapon ? col(120, 60, 30) : col(30, 70, 110));
        al_draw_filled_circle(cx, y0 + 105, 26, weapon ? col(255, 170, 80) : col(140, 210, 255));
        draw::text(fName, col(255, 255, 255), cx, y0 + 160, ALLEGRO_ALIGN_CENTRE, upgradeName(id));

        int lv = nextLevels_[i];
        std::string lvText = evo ? std::string(upgradeName(weaponOfEvolution(id))) + " Lv5 → 進化" : lv == 0 ? "" : (lv == 1 ? (weapon ? "新武器！" : "Lv1") : "Lv" + std::to_string(lv - 1) + " → Lv" + std::to_string(lv));
        draw::text(fSmall, col(255, 215, 120), cx, y0 + 200, ALLEGRO_ALIGN_CENTRE, lvText);
        draw::wrapText(fDesc, col(220, 220, 225), cx, y0 + 240, kCardW - 50, 28, upgradeDesc(id, std::max(1, lv)));
        // 最下面一行小字：這張卡和哪個進化有關
        std::string hint = evolutionHint(id);
        if (!hint.empty()) draw::text(game.font(15), col(255, 170, 110), cx, y1 - 34, ALLEGRO_ALIGN_CENTRE, hint);
    }
    draw::text(game.font(16), col(190, 190, 200), Game::kWidth / 2.0f, kCardY + kCardH + 30, ALLEGRO_ALIGN_CENTRE,
               "滑鼠點選，或按 1 / 2 / 3");
}
