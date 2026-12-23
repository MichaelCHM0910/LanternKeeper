#include "town/Npc.h"

#include "core/Camera.h"
#include "core/Game.h"
#include "core/Sprites.h"
#include "logic/SaveData.h"
#include "scenes/TownScene.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <cmath>
#include <string>

using draw::col;

// ============================================================
//  村長婆婆：交代任務、推進劇情
// ============================================================
void Granny::interact(TownScene& town) {
    const SaveData& s = town.game().save();
    // 還有關卡沒過 → 交代下一關的任務；三關都過了 → 閒聊
    std::string id = s.cleared >= 3 ? "granny_peace" : "task" + std::to_string(s.cleared + 1);
    town.playDialogue(id);
}

char Granny::badge(const SaveData& s) const {
    return s.cleared < 3 && !s.seen.count("task" + std::to_string(s.cleared + 1)) ? '!' : 0;
}

void Granny::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    float bob = std::sin(t_ * 2.0f) * 1.0f;
    al_draw_filled_ellipse(s.x, s.y + 13, 12, 4, col(0, 0, 0, 90));
    if (sprite::draw("npc_granny", 1, 0, t_, 3.0f, s.x, s.y + 15, 48)) return;
    // 拐杖
    al_draw_line(s.x + 13, s.y - 6, s.x + 15, s.y + 13, col(110, 76, 46), 2.5f);
    al_draw_filled_circle(s.x + 13, s.y - 7, 3, col(130, 90, 56));
    // 長袍（有點駝背）+ 披肩
    al_draw_filled_rounded_rectangle(s.x - 10, s.y - 6 + bob, s.x + 10, s.y + 12, 5, 5, col(106, 74, 104));
    al_draw_filled_ellipse(s.x, s.y - 5 + bob, 12, 6, col(176, 146, 112));
    // 頭、白髮、髮髻
    al_draw_filled_circle(s.x, s.y - 14 + bob, 7.5f, col(234, 202, 172));
    al_draw_filled_ellipse(s.x, s.y - 19 + bob, 8, 4.5f, col(206, 206, 214));
    al_draw_filled_circle(s.x, s.y - 24 + bob, 4.5f, col(206, 206, 214));
    al_draw_filled_circle(s.x + 4, s.y - 25 + bob, 1.5f, col(210, 60, 60));
    // 瞇瞇眼
    al_draw_line(s.x - 4, s.y - 14 + bob, s.x - 1.5f, s.y - 14 + bob, col(80, 60, 50), 1.2f);
    al_draw_line(s.x + 1.5f, s.y - 14 + bob, s.x + 4, s.y - 14 + bob, col(80, 60, 50), 1.2f);
}

// ============================================================
//  鐵匠：打招呼 → 鐵匠鋪
// ============================================================
void Smith::update(float dt) {
    Npc::update(dt);
    hammer_ = std::fmod(hammer_ + dt, 1.6f);
}

void Smith::interact(TownScene& town) {
    const SaveData& s = town.game().save();
    town.playDialogue(s.seen.count("smith_first") ? "smith" : "smith_first", [&town] { town.openShop(); });
}

char Smith::badge(const SaveData& s) const {
    for (int i = 0; i < kSmithItems; ++i) {
        int price = smithPrice(static_cast<SmithItem>(i), s.smith[i]);
        if (price > 0 && s.coins >= price) return '$';
    }
    return 0;
}

void Smith::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    // 鐵砧（在鐵匠左邊）
    float ax = s.x - 26, ay = s.y + 8;
    al_draw_filled_ellipse(ax, ay + 6, 14, 4, col(0, 0, 0, 90));
    al_draw_filled_rectangle(ax - 5, ay - 4, ax + 5, ay + 6, col(60, 60, 68));
    al_draw_filled_rectangle(ax - 12, ay - 10, ax + 10, ay - 4, col(80, 80, 90));
    al_draw_filled_triangle(ax + 10, ay - 10, ax + 17, ay - 10, ax + 10, ay - 6, col(80, 80, 90));
    al_draw_filled_rectangle(ax - 6, ay - 12, ax + 4, ay - 10, col(255, 140, 60));   // 燒紅的鐵塊

    // 身體：寬肩、圍裙（有 npc_smith.png 就畫圖：一格一格的打鐵動畫，不畫下面的槌子）
    al_draw_filled_ellipse(s.x, s.y + 14, 14, 5, col(0, 0, 0, 90));
    if (sprite::draw("npc_smith", 1, 0, hammer_ / 1.6f, 4.0f, s.x, s.y + 16, 48)) return;
    al_draw_filled_rectangle(s.x - 7, s.y + 6, s.x - 2, s.y + 14, col(50, 44, 44));
    al_draw_filled_rectangle(s.x + 2, s.y + 6, s.x + 7, s.y + 14, col(50, 44, 44));
    al_draw_filled_rounded_rectangle(s.x - 12, s.y - 9, s.x + 12, s.y + 8, 5, 5, col(206, 156, 116));
    al_draw_filled_rounded_rectangle(s.x - 8, s.y - 8, s.x + 8, s.y + 9, 3, 3, col(134, 92, 58));
    // 頭、頭巾、鬍子
    al_draw_filled_circle(s.x, s.y - 17, 8.5f, col(212, 162, 122));
    al_draw_filled_rectangle(s.x - 8.5f, s.y - 24, s.x + 8.5f, s.y - 20, col(196, 60, 48));
    al_draw_filled_ellipse(s.x, s.y - 11, 7, 4, col(54, 38, 32));
    al_draw_filled_circle(s.x - 3, s.y - 17, 1.3f, col(30, 30, 30));
    al_draw_filled_circle(s.x + 3, s.y - 17, 1.3f, col(30, 30, 30));

    // 槌子：舉起 → 敲下（敲到的那一下冒火花）
    float k = hammer_ / 1.6f;   // 0~1
    float lift = k < 0.75f ? k / 0.75f : 1.0f - (k - 0.75f) / 0.25f;   // 慢慢舉起、很快敲下
    const float kPi = 3.14159265f;
    float ang = kPi + 0.5f * kPi * lift;   // π = 往左敲在鐵砧上，1.5π = 舉到頭上
    float hx = s.x - 10, hy = s.y - 4;
    float ex = hx + std::cos(ang) * 16, ey = hy + std::sin(ang) * 16;
    al_draw_line(hx, hy, ex, ey, col(110, 76, 46), 3);
    al_draw_filled_rectangle(ex - 5, ey - 4, ex + 5, ey + 4, col(70, 70, 80));
    if (k < 0.08f) {   // 火花
        for (int i = 0; i < 6; ++i) {
            float a = i * 1.05f + t_ * 7;
            float r = 6 + k * 120;
            al_draw_filled_circle(ax - 1 + std::cos(a) * r, ay - 12 - std::fabs(std::sin(a)) * r, 1.6f, col(255, 200, 90));
        }
    }
}

// ============================================================
//  告示板：選擇已解鎖的關卡
// ============================================================
void NoticeBoard::interact(TownScene& town) { town.openBoard(); }

char NoticeBoard::badge(const SaveData& s) const {
    // 婆婆交代完任務、還沒過的關 → 提醒玩家來這裡出發
    return s.cleared < 3 && s.seen.count("task" + std::to_string(s.cleared + 1)) ? '!' : 0;
}

void NoticeBoard::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    al_draw_filled_ellipse(s.x, s.y + 13, 24, 5, col(0, 0, 0, 90));
    // 兩根柱子 + 木板 + 小屋頂
    al_draw_filled_rectangle(s.x - 20, s.y - 22, s.x - 16, s.y + 13, col(100, 70, 44));
    al_draw_filled_rectangle(s.x + 16, s.y - 22, s.x + 20, s.y + 13, col(100, 70, 44));
    al_draw_filled_rectangle(s.x - 24, s.y - 30, s.x + 24, s.y + 2, col(150, 110, 70));
    al_draw_rectangle(s.x - 24, s.y - 30, s.x + 24, s.y + 2, col(90, 62, 40), 2);
    al_draw_filled_triangle(s.x - 30, s.y - 30, s.x + 30, s.y - 30, s.x, s.y - 44, col(120, 60, 46));
    // 貼著的紙（三張 = 三夜）
    for (int i = 0; i < 3; ++i) {
        float px = s.x - 17 + i * 12, py = s.y - 25 + (i % 2) * 4;
        al_draw_filled_rectangle(px, py, px + 10, py + 14, col(236, 226, 200));
        al_draw_line(px + 2, py + 4, px + 8, py + 4, col(120, 110, 100), 1);
        al_draw_line(px + 2, py + 8, px + 8, py + 8, col(120, 110, 100), 1);
        al_draw_filled_circle(px + 5, py + 1, 1.5f, col(200, 60, 60));
    }
}

// ============================================================
//  村民：門口附近走來走去，閒聊內容跟著進度變
// ============================================================
void Villager::update(float dt) {
    Npc::update(dt);
    if (talking_ || pause_ > 0) {
        pause_ -= dt;
        return;
    }
    pos.x += dir_ * 26.0f * dt;
    if (std::fabs(pos.x - home_.x) > wander_) {   // 走到端點：停 1.5 秒再回頭
        pos.x = home_.x + (pos.x > home_.x ? wander_ : -wander_);
        dir_ = -dir_;
        pause_ = 1.5f;
    }
}

std::string Villager::dialogueId(const SaveData& s) const {
    return std::string(prefix_) + "_" + std::to_string(std::min(s.cleared, 3));
}

void Villager::interact(TownScene& town) {
    talking_ = true;
    town.playDialogue(dialogueId(town.game().save()), [this] { talking_ = false; });
}

char Villager::badge(const SaveData& s) const { return s.seen.count(dialogueId(s)) ? 0 : '!'; }

void Villager::draw(const Camera& cam) const {
    Vec2 s = cam.toScreen(pos);
    al_draw_filled_ellipse(s.x, s.y + 13, 11, 4, col(0, 0, 0, 90));
    bool moving = !talking_ && pause_ <= 0;
    if (sprite::draw(sprite_, 1, 0, moving ? t_ : 0.0f, 6.0f, s.x, s.y + 15, 48, {1.0f, dir_ < 0, false, 1.0f})) return;
    // 沒有圖：簡單的小人
    al_draw_filled_rounded_rectangle(s.x - 9, s.y - 6, s.x + 9, s.y + 12, 4, 4, col(90, 110, 140));
    al_draw_filled_circle(s.x, s.y - 13, 7, col(234, 200, 170));
}

// ============================================================
//  民宅的門：敲門聊天，第一次送金幣
// ============================================================
void HouseDoor::interact(TownScene& town) {
    const SaveData& s = town.game().save();
    std::string giftId = id_ + "_gift";
    if (s.seen.count(giftId)) {
        town.playDialogue(id_);
        return;
    }
    int gift = gift_;
    town.playDialogue(giftId, [&town, gift] { town.giveCoins(gift, "收到 " + std::to_string(gift) + " 枚金幣的謝禮"); });
}

// ============================================================
//  木桶：藏起來的金幣
// ============================================================
void Stash::interact(TownScene& town) {
    if (found_) {
        town.showBanner("木桶裡空空的", "已經被你翻過了", 2.0f);
        return;
    }
    found_ = true;
    town.game().save().seen.insert(id_);
    town.giveCoins(coins_, "在木桶裡找到 " + std::to_string(coins_) + " 枚金幣！");
}

void Stash::draw(const Camera& cam) const {
    if (found_) return;
    // 每 2.5 秒閃一下金光（位置錯開，不會全部同時閃）
    float k = std::fmod(t_ + pos.x * 0.01f, 2.5f);
    if (k > 0.5f) return;
    Vec2 s = cam.toScreen(pos);
    float a = std::sin(k / 0.5f * 3.14159f);
    float r = 3 + 5 * a;
    ALLEGRO_COLOR c = col(255, 225, 120, static_cast<int>(230 * a));
    al_draw_line(s.x + 6 - r, s.y - 12, s.x + 6 + r, s.y - 12, c, 2);
    al_draw_line(s.x + 6, s.y - 12 - r, s.x + 6, s.y - 12 + r, c, 2);
}
