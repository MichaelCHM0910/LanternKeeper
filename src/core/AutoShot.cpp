#include "core/AutoShot.h"

#include "scenes/GameScene.h"
#include "scenes/TownScene.h"

#include "core/Game.h"

#include <allegro5/allegro.h>

#include <algorithm>
#include <cstdio>

namespace {
struct Shot {
    int frame;
    const char* name;
};
// 60 幀 = 1 秒
const Shot kShots[] = {
    {70, "01_title"},   {150, "02_menu"},       {900, "03_play"},         {1000, "04_levelup"},
    {1700, "05_crowd"}, {1800, "06_flowfield"}, {1880, "07_all_lit"},     {2060, "08_boss_intro"},
    {2300, "09_boss"},  {2420, "10_pause"},
};
}  // namespace

void AutoShot::scenarioEnd(Game& game, int f) {
    Input& in = game.input();
    auto tap = [&](int key) { in.press(key); };
    if (f == 80) tap(ALLEGRO_KEY_ENTER);
    if (f == 160) game.scenes().request(std::make_unique<GameScene>(game, 1));   // 主選單的 Start 會進小鎮，這裡直接進第 1 關
    if (f == 220) tap(ALLEGRO_KEY_F6);                    // 無敵
    if (f == 230) tap(ALLEGRO_KEY_F4);                    // 點燈 → 全圖點亮 → Boss 登場
    // 先看 Boss 出招，之後連續燈火爆發
    bool ult = (f >= 800 && f < 940) || (f >= 1150 && f < 1500);    // 這兩段時間連續放大招（主角的燈火爆發）
    if (ult && f % 40 == 0) tap(ALLEGRO_KEY_F5);            // 能量集滿
    if (ult && f % 40 == 1) tap(ALLEGRO_KEY_Q);            // 大招
    if (f > 240 && f % 30 == 15) tap(ALLEGRO_KEY_1);      // 升級卡片
    if (f == 2048) tap(ALLEGRO_KEY_DOWN);                 // 結算：選「回主選單」
    if (f == 2050) tap(ALLEGRO_KEY_ENTER);                // 結算 → 主選單
    if (f == 2090 || f == 2092) tap(ALLEGRO_KEY_DOWN);    // 選單 → 說明頁（截圖 s2/2120）
    if (f == 2094) tap(ALLEGRO_KEY_ENTER);
    if (f == 2135) tap(ALLEGRO_KEY_SPACE);                // 說明 → 回主選單
    if (f == 2180) game.options().god = false;            // 接下來要示範死亡
    if (f == 2190) game.scenes().request(std::make_unique<GameScene>(game, 1));   // 再開一局
    if (f == 2260) { tap(ALLEGRO_KEY_F7); }                // 快轉，站著不動等死
    if (f == 2261) { tap(ALLEGRO_KEY_F7); }
    if (f == 2262) { tap(ALLEGRO_KEY_F7); }               // 快轉，站著不動等死
}

void AutoShot::scenarioStages(Game& game, int f) {      // 這個腳本會跑兩關，最後到結局
    Input& in = game.input();                           // 每一幀都要把持續按住的鍵按下去（視窗失焦也不會放開）
    auto tap = [&](int key) { in.press(key); };
    auto hold = [&](int key) { held_.push_back(key); };
    auto releaseAll = [&] {
        for (int k : held_) in.release(k);
        held_.clear();
    };
    for (int stage = 2; stage <= 3; ++stage) {
        const int b = stage == 2 ? 0 : 1700;   // 每一關的起始幀
        if (f == b + 20) { releaseAll(); game.scenes().request(std::make_unique<GameScene>(game, stage)); }
        if (f == 100) tap(ALLEGRO_KEY_F6);   // 無敵（切換關卡後還在，所以只按一次）
        if (f == b + 100) { hold(stage == 2 ? ALLEGRO_KEY_W : ALLEGRO_KEY_D); }   // 到處走
        for (int k = 0; k < 6; ++k) {
            if (f == b + 300 + k * 30) tap(ALLEGRO_KEY_F3);   // 升級幾次，武器多一點
            if (f == b + 315 + k * 30) tap(ALLEGRO_KEY_1);
        }
        if (f == b + 480) { releaseAll(); hold(ALLEGRO_KEY_A); }
        if (f == b + 560) tap(ALLEGRO_KEY_F7);              // 快轉 → 出現新敵人
        if (f == b + 700) { releaseAll(); tap(ALLEGRO_KEY_F4); }   // 點亮全部 → Boss
        if (stage == 3 && f == b + 1010) hold(ALLEGRO_KEY_S);   // 第 2 關站著不動：確認 Boss 會穿過迷宮追過來
        if (stage == 3 && f == b + 1200) { releaseAll(); hold(ALLEGRO_KEY_D); }
        if (f > b + 1100 && f < b + 1600 && (f - b) % 70 == 0) tap(ALLEGRO_KEY_F5);   // 大招 → 看各階段
        if (f > b + 1100 && f < b + 1600 && (f - b) % 70 == 1) tap(ALLEGRO_KEY_Q);
    }
    if (f == 3300) { releaseAll(); tap(ALLEGRO_KEY_F8); }   // 第 3 關直接過關 → 結算
    if (f == 3400) tap(ALLEGRO_KEY_ENTER);                   // → 結局
    if (f > 3560 && f < 3900 && f % 30 == 0) tap(ALLEGRO_KEY_ENTER);   // 結局對話：一直按下一句
    if (f % 30 == 15 && f < 3300) tap(ALLEGRO_KEY_1);
    for (int k : held_) in.press(k, false);
}

void AutoShot::scenarioTown(Game& game, int f) {
    Input& in = game.input();
    for (int k : tapped_) in.release(k);
    tapped_.clear();
    auto tap = [&](int key) {
        in.press(key);
        tapped_.push_back(key);
    };
    auto hold = [&](int key) { held_.push_back(key); };
    auto releaseAll = [&] {
        for (int k : held_) in.release(k);
        held_.clear();
    };
    if (f == 20) game.scenes().request(std::make_unique<TownScene>(game));   // 新存檔 → 開場劇情
    if (f == 120 || f == 160 || f == 200 || f == 240) tap(ALLEGRO_KEY_ENTER);
    if (f == 300) tap(ALLEGRO_KEY_ESCAPE);                 // 略過剩下的開場
    if (f == 360) hold(ALLEGRO_KEY_D);                     // 走去鐵匠鋪
    if (f == 490) { releaseAll(); hold(ALLEGRO_KEY_W); }
    if (f == 560) releaseAll();
    if (f == 580) tap(ALLEGRO_KEY_E);                      // 鐵匠：第一次對話 → 商店
    if (f == 640) tap(ALLEGRO_KEY_ENTER);
    if (f == 700) tap(ALLEGRO_KEY_ESCAPE);
    if (f == 740) tap(ALLEGRO_KEY_ENTER);                  // 買厚實斗篷
    if (f == 780) tap(ALLEGRO_KEY_DOWN);
    if (f == 800) tap(ALLEGRO_KEY_ENTER);                  // 買精鍛燈芯
    if (f == 860) { tap(ALLEGRO_KEY_DOWN); tap(ALLEGRO_KEY_DOWN); }
    if (f == 880) tap(ALLEGRO_KEY_DOWN);
    if (f == 890) tap(ALLEGRO_KEY_DOWN);
    if (f == 900) tap(ALLEGRO_KEY_ENTER);                  // 不滅燈油：錢不夠
    if (f == 960) tap(ALLEGRO_KEY_ESCAPE);
    if (f == 980) hold(ALLEGRO_KEY_S);                     // 從鐵匠鋪往下走到大路
    if (f == 1010) { releaseAll(); hold(ALLEGRO_KEY_A); }  // 往左走到廣場中間（會停在石燈籠右邊）
    if (f == 1150) { releaseAll(); hold(ALLEGRO_KEY_D); }  // 被守護石燈籠擋住 → 先往右一點
    if (f == 1160) { releaseAll(); hold(ALLEGRO_KEY_S); }  // 往南走過石燈籠
    if (f == 1220) { releaseAll(); hold(ALLEGRO_KEY_A); }  // 回到路中間（避開路口兩邊的路燈）
    if (f == 1240) { releaseAll(); hold(ALLEGRO_KEY_S); }  // 走到南邊出口（自動打開告示板）
    if (f == 1395) releaseAll();
    if (f == 1400) tap(ALLEGRO_KEY_ENTER);                 // 第 1 夜 → 出發前劇情
    for (int k = 0; k < 6; ++k)
        if (f == 1430 + k * 40) tap(ALLEGRO_KEY_ENTER);    // → 第 1 關（鐵匠強化有生效）
    if (f == 1760) tap(ALLEGRO_KEY_F8);                    // 直接過關 → 結算
    if (f == 1900) tap(ALLEGRO_KEY_ENTER);                 // 回到小鎮 → 關卡後劇情
    if (f > 2000 && f < 2440 && f % 40 == 0) tap(ALLEGRO_KEY_ENTER);
    // 12-12：暫停 → 設定面板 → 回去；走到南邊出口打開告示板，按 2 直接選第 2 夜
    if (f == 2480) tap(ALLEGRO_KEY_ESCAPE);
    if (f == 2500) tap(ALLEGRO_KEY_DOWN);
    if (f == 2520) tap(ALLEGRO_KEY_ENTER);
    if (f == 2550) tap(ALLEGRO_KEY_RIGHT);                 // 主音量 +10%
    if (f == 2570) tap(ALLEGRO_KEY_ESCAPE);
    if (f == 2590) tap(ALLEGRO_KEY_ESCAPE);
    if (f == 2600) hold(ALLEGRO_KEY_S);
    if (f == 2780) releaseAll();
    if (f == 2800) tap(ALLEGRO_KEY_2);
    for (int k : held_) in.press(k, false);
}

// 腳本 6：測試設定頁的無敵、加速
void AutoShot::scenarioSettings(Game& game, int f) {
    Input& in = game.input();
    for (int k : held_) in.release(k);
    held_.clear();
    auto walk = [&](int from, int frames, int key) {
        if (f >= from && f < from + frames) held_.push_back(key);
    };
    if (f == 80) in.press(ALLEGRO_KEY_ENTER);                        // 標題 → 主選單
    if (f == 120) in.press(ALLEGRO_KEY_DOWN);
    if (f == 130) in.press(ALLEGRO_KEY_ENTER);                       // → 設定
    for (int k = 0; k < 5; ++k)
        if (f == 160 + k * 5) in.press(ALLEGRO_KEY_DOWN);            // 移到無敵
    if (f == 190) in.press(ALLEGRO_KEY_RIGHT);                       // 打開無敵
    if (f == 200) in.press(ALLEGRO_KEY_DOWN);                        // 移到遊戲加速
    if (f == 205 || f == 215) in.press(ALLEGRO_KEY_RIGHT);           // ×1 → ×1.5 → ×2
    if (f == 230) {   // 放開方向鍵，不然進小鎮會一直走
        in.release(ALLEGRO_KEY_DOWN);
        in.release(ALLEGRO_KEY_RIGHT);
    }
    if (f == 240) in.press(ALLEGRO_KEY_ESCAPE);
    if (f == 260) game.scenes().request(std::make_unique<TownScene>(game));
    if (f == 320) in.press(ALLEGRO_KEY_ESCAPE);                      // 略過開場
    walk(340, 19, ALLEGRO_KEY_D);                                    // ×2 加速，走一半的時間就到告示板
    walk(360, 10, ALLEGRO_KEY_S);
    if (f == 380) in.press(ALLEGRO_KEY_E);                           // 新存檔：應該只解鎖第 1 關
    if (f == 420) in.press(ALLEGRO_KEY_ESCAPE);
    if (f == 440) game.scenes().request(std::make_unique<GameScene>(game, 1));
    if (f == 600) in.press(ALLEGRO_KEY_F9);                          // ×2 → 回到 ×1
    if (f == 660) in.press(ALLEGRO_KEY_F4);                          // 點亮全部 → Boss
    if (f > 450 && f % 10 == 5) in.press(ALLEGRO_KEY_1);             // 有升級卡片就選第 1 張
    for (int k : held_) in.press(k, false);
}

// 腳本 7：難度選項、武器進化、特效
void AutoShot::scenarioEvolution(Game& game, int f) {
    Input& in = game.input();
    for (int k : tapped_) in.release(k);
    tapped_.clear();
    auto tap = [&](int key) {
        in.press(key);
        tapped_.push_back(key);
    };
    if (f == 20) game.scenes().request(std::make_unique<TownScene>(game));
    if (f == 80) tap(ALLEGRO_KEY_ESCAPE);                            // 略過開場
    if (f >= 100 && f < 138) in.press(ALLEGRO_KEY_D, false);         // 走到告示板
    if (f == 138) in.release(ALLEGRO_KEY_D);
    if (f >= 140 && f < 160) in.press(ALLEGRO_KEY_S, false);
    if (f == 160) in.release(ALLEGRO_KEY_S);
    if (f == 165) tap(ALLEGRO_KEY_E);
    if (f == 180 || f == 205 || f == 230 || f == 250) tap(ALLEGRO_KEY_RIGHT);   // 普通 → 惡夢 → 輕鬆 → 普通 → 惡夢
    if (f == 270) game.scenes().request(std::make_unique<GameScene>(game, 1));
    if (f == 300) game.options().god = true;
    if (f == 310) tap(ALLEGRO_KEY_F7);                               // 快轉 → 怪物多一點
    if (f >= 320 && f < 1660 && f % 30 == 0) tap(ALLEGRO_KEY_F3);    // 一直升級
    if (f >= 320 && f % 30 == 28) tap(ALLEGRO_KEY_1);    // 第 1 張：可以進化時一定是進化卡
    if (f == 1700) tap(ALLEGRO_KEY_F7);                              // 再快轉 → 一大群怪物，看四種進化武器
    if (f == 2100) tap(ALLEGRO_KEY_F5);
    if (f == 2105) tap(ALLEGRO_KEY_Q);
    if (f == 2220) tap(ALLEGRO_KEY_F4);                              // 點亮全部 → Boss
}

void AutoShot::beforeUpdate(Game& game, int f) {
    if (scenario_ == 7) {
        scenarioEvolution(game, f);
        return;
    }
    if (scenario_ == 6) {
        scenarioSettings(game, f);
        return;
    }
    if (scenario_ == 5) {   // 告示板從正北、正南都能按 E 打開
        Input& in = game.input();
        for (int k : held_) in.release(k);
        held_.clear();
        auto walk = [&](int from, int frames, int key) {
            if (f >= from && f < from + frames) held_.push_back(key);
        };
        if (f == 20) game.scenes().request(std::make_unique<TownScene>(game));
        if (f == 120) in.press(ALLEGRO_KEY_ESCAPE);   // 略過開場
        walk(160, 38, ALLEGRO_KEY_D);                 // 走到告示板正上方（北邊）
        walk(200, 20, ALLEGRO_KEY_S);
        if (f == 240) in.press(ALLEGRO_KEY_E);
        if (f == 280) in.press(ALLEGRO_KEY_ESCAPE);   // 關掉面板，從左邊繞到正下方（南邊）
        walk(300, 20, ALLEGRO_KEY_A);
        walk(320, 31, ALLEGRO_KEY_S);
        walk(351, 20, ALLEGRO_KEY_D);
        if (f == 390) in.press(ALLEGRO_KEY_E);
        if (f == 430) in.press(ALLEGRO_KEY_ESCAPE);   // 接著走到右下民宅：跟小蓮說話、敲門
        walk(440, 20, ALLEGRO_KEY_S);
        walk(462, 135, ALLEGRO_KEY_D);
        if (f == 610) in.press(ALLEGRO_KEY_E);
        if (f == 670) in.press(ALLEGRO_KEY_ESCAPE);
        walk(680, 30, ALLEGRO_KEY_A);
        if (f == 720) in.press(ALLEGRO_KEY_E);
        if (f == 790) in.press(ALLEGRO_KEY_ESCAPE);   // 略過 → 收到謝禮金幣
        for (int k : held_) in.press(k, false);
        return;
    }
    if (scenario_ == 4) {
        scenarioTown(game, f);
        return;
    }
    if (scenario_ == 3) {
        scenarioStages(game, f);
        return;
    }
    if (scenario_ == 2) {
        scenarioEnd(game, f);
        return;
    }
    Input& in = game.input();
    auto tap = [&](int key) { in.press(key); };
    auto hold = [&](int key) { held_.push_back(key); };
    auto releaseAll = [&] {
        for (int k : held_) in.release(k);
        held_.clear();
    };

    if (f == 80) tap(ALLEGRO_KEY_ENTER);                  // 標題 → 選單
    if (f == 160) game.scenes().request(std::make_unique<GameScene>(game, 1));   // 直接進第 1 關（Start 會先進小鎮）
    if (f == 200) { tap(ALLEGRO_KEY_F6); hold(ALLEGRO_KEY_W); }   // 無敵，往上走
    if (f == 420) { releaseAll(); hold(ALLEGRO_KEY_A); }
    if (f == 600) { releaseAll(); hold(ALLEGRO_KEY_S); hold(ALLEGRO_KEY_D); }
    if (f == 760) { releaseAll(); hold(ALLEGRO_KEY_D); }
    if (f == 950) tap(ALLEGRO_KEY_F3);                    // 立即升級 → 卡片
    if (f == 1060) tap(ALLEGRO_KEY_2);
    for (int k = 0; k < 6; ++k)                           // 多升幾級、拿更多武器
        if (f == 1100 + k * 40) tap(ALLEGRO_KEY_F3);
    for (int k = 0; k < 6; ++k)
        if (f == 1130 + k * 40) tap(ALLEGRO_KEY_1);
    if (f == 1400) { tap(ALLEGRO_KEY_F7); tap(ALLEGRO_KEY_F7); tap(ALLEGRO_KEY_F7); }   // 快轉 3 分鐘
    if (f == 1450) { releaseAll(); hold(ALLEGRO_KEY_A); }
    if (f == 1780) tap(ALLEGRO_KEY_F2);                   // 顯示流場
    if (f == 1820) tap(ALLEGRO_KEY_F2);
    if (f == 1850) tap(ALLEGRO_KEY_F4);                   // 點亮全部燈籠 → Boss
    if (f == 1860) { releaseAll(); }
    if (f == 2100) tap(ALLEGRO_KEY_F5);
    if (f == 2110) tap(ALLEGRO_KEY_Q);                    // 燈火爆發
    if (f == 2400) tap(ALLEGRO_KEY_ESCAPE);               // 暫停
    if (f > 1400 && f < 2380 && f % 30 == 0) tap(ALLEGRO_KEY_1);   // 有升級卡片就選第 1 張
    if (f == 1870) hold(ALLEGRO_KEY_D);                   // Boss 戰時繞圈走
    if (f == 1990) { releaseAll(); hold(ALLEGRO_KEY_S); }
    if (f == 2150) { releaseAll(); hold(ALLEGRO_KEY_A); }

    for (int k : held_) in.press(k, false);               // 持續按住（視窗失焦也不會放開）
}

bool AutoShot::afterDraw(int f) {
    if (scenario_ == 7) {
        if (f == 175 || f == 200 || f == 225 || f == 265 || (f >= 900 && f < 1660 && f % 30 == 26) || (f >= 1680 && f % 14 == 0) || (f >= 2105 && f < 2150 && f % 6 == 0)) {
            al_make_directory("shots/s7");
            char name[64];
            std::snprintf(name, sizeof name, "shots/s7/%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 2900;
    }
    if (scenario_ == 6) {
        if (f >= 200 && f % 30 == 0) {
            al_make_directory("shots/s6");
            char name[64];
            std::snprintf(name, sizeof name, "shots/s6/%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 2000;
    }
    if (scenario_ == 5) {
        if (f == 235 || f == 270 || f == 385 || f == 420 || f == 605 || f == 665 || f == 785 || f == 815) {   // 北：提示、面板；南：提示、面板
            char name[64];
            std::snprintf(name, sizeof name, "shots/s5_%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 830;
    }
    if (scenario_ == 4) {
        if (f >= 40 && f % 20 == 0) {
            al_make_directory("shots/s4");
            char name[64];
            std::snprintf(name, sizeof name, "shots/s4/%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 2900;
    }
    if (scenario_ == 3) {
        if (f >= 60 && f % 20 == 0) {
            al_make_directory("shots/s3");
            char name[64];
            std::snprintf(name, sizeof name, "shots/s3/%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 4020;
    }
    if (scenario_ == 2) {   // 每 20 幀存一張，之後再挑
        if (f >= 240 && f <= 3400 && f % 20 == 0) {
            al_make_directory("shots/s2");
            char name[64];
            std::snprintf(name, sizeof name, "shots/s2/%04d.png", f);
            al_save_bitmap(name, al_get_backbuffer(al_get_current_display()));
        }
        return f < 3410;
    }
    for (const Shot& s : kShots) {
        if (s.frame != f) continue;
        al_make_directory("shots");
        std::string path = std::string("shots/") + s.name + ".png";
        if (!al_save_bitmap(path.c_str(), al_get_backbuffer(al_get_current_display())))
            std::fprintf(stderr, "[AutoShot] 存檔失敗 %s\n", path.c_str());
    }
    return f < 2440;
}
