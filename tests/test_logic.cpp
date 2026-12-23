// 不需要開視窗的邏輯測試（把可測試的邏輯和 Allegro 分開）
// 執行：make test
#include "core/Cooldown.h"
#include "logic/CardDraw.h"
#include "logic/Dialogue.h"
#include "logic/FlowField.h"
#include "logic/PlayOptions.h"
#include "logic/SaveData.h"
#include "logic/Upgrades.h"
#include "logic/WaveScript.h"

#include <cstdio>
#include <set>
#include <sstream>

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond);        \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static void testFlowField() {
    // 5x3 地圖，# 是牆：
    //   . . # . .
    //   . . # . .
    //   . . . . .
    std::vector<bool> solid(15, false);
    solid[2] = solid[7] = true;
    FlowField f;
    f.reset(5, 3, solid);
    f.compute(0, 0);
    CHECK(f.distance(0, 0) == 0);
    CHECK(f.distance(2, 0) == -1);   // 牆
    CHECK(f.distance(4, 0) == 8);    // 要繞過牆：下 2、右 4、上 2
    auto [nx, ny] = f.nextStep(4, 0);
    CHECK(f.distance(nx, ny) < 8);   // 追的方向：步數變小
    auto [fx, fy] = f.fleeStep(1, 0);
    CHECK(f.distance(fx, fy) > f.distance(1, 0));   // 逃的方向：步數變大
    f.compute(2, 0);   // 起點是牆 → 全部走不到
    CHECK(f.distance(0, 0) == -1);
    f.computeNear(2, 0);   // computeNear：改用附近的可走格當起點
    CHECK(f.distance(0, 0) >= 0);

    // dilate：牆往外加粗一格。5x5 中間一格牆 → 3x3 都變牆，四個角落還能走
    std::vector<bool> one(25, false);
    one[12] = true;
    std::vector<bool> big = FlowField::dilate(5, 5, one);
    CHECK(big[6] && big[12] && big[18]);
    CHECK(big[0]);    // 地圖邊緣也當成牆
    std::vector<bool> open7(49, false);
    std::vector<bool> d7 = FlowField::dilate(7, 7, open7);
    CHECK(!d7[24]);   // 7x7 空地的中心離邊緣夠遠，還能走
}

static void testWaveScript() {
    std::istringstream in("# 註解\n0 wisp 3 1.0\n5 bat 2 0.5\nthis is bad\n2 thief 1 0\n");
    WaveScript w;
    CHECK(w.parse(in));
    CHECK(w.entries().size() == 3);
    CHECK(w.badLines() == 1);
    std::vector<std::string> out;
    w.update(0.0f, out);
    CHECK(out.size() == 1);          // t=0：第 1 隻鬼火
    out.clear();
    w.update(2.0f, out);
    CHECK(out.size() == 3);          // t=1,2 的鬼火 + t=2 的小偷
    out.clear();
    w.update(10.0f, out);
    CHECK(out.size() == 2);          // 2 隻蝙蝠
    out.clear();
    w.update(20.0f, out);
    CHECK(out.empty());              // 全部出完了
}

static void testCooldown() {
    Cooldown c(1.0f);
    CHECK(c.ready());
    CHECK(c.tryUse());
    CHECK(!c.ready());
    CHECK(!c.tryUse());
    c.update(0.5f);
    CHECK(!c.ready());
    c.update(0.6f);
    CHECK(c.ready());
    CHECK(c.remaining() == 0.0f);    // invariant：不會變成負的
    c.trigger();
    c.setDuration(0.3f);
    CHECK(c.remaining() <= 0.3f);    // invariant：remaining <= duration
}

static void testCardDraw() {
    std::mt19937 rng(42);
    for (int round = 0; round < 100; ++round) {
        auto cards = drawDistinct(std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}, 3, rng);
        CHECK(cards.size() == 3);
        CHECK(std::set<int>(cards.begin(), cards.end()).size() == 3);   // 不重複
    }
    auto few = drawDistinct(std::vector<int>{1, 2}, 3, rng);
    CHECK(few.size() == 2);
}

static void testSaveData() {
    SaveData s;
    CHECK(s.unlockedStage() == 1);
    s.coins = 100;
    CHECK(smithPrice(SmithItem::MaxHp, 0) == 30);
    CHECK(smithPrice(SmithItem::MaxHp, 1) == 60);           // 越買越貴
    CHECK(smithBuy(s, SmithItem::MaxHp));                    // 100 - 30
    CHECK(smithBuy(s, SmithItem::MaxHp));                    // 70 - 60
    CHECK(s.coins == 10 && s.level(SmithItem::MaxHp) == 2);
    CHECK(!smithBuy(s, SmithItem::MaxHp));                   // 錢不夠：什麼都不改
    CHECK(s.coins == 10 && s.level(SmithItem::MaxHp) == 2);
    s.coins = 1000;
    CHECK(smithBuy(s, SmithItem::Revive));
    CHECK(!smithBuy(s, SmithItem::Revive));                  // 復活只有 1 級
    CHECK(smithPrice(SmithItem::Revive, 1) == -1);
    CHECK(smithBonus(s).maxHp == 30.0f && smithBonus(s).revives == 1);

    // 寫出去再讀回來要一模一樣
    s.cleared = 2;
    s.seen = {"intro", "after1"};
    std::stringstream ss;
    s.write(ss);
    SaveData t;
    CHECK(t.read(ss));
    CHECK(t.coins == s.coins && t.cleared == 2 && t.smith == s.smith && t.seen == s.seen);
    CHECK(t.unlockedStage() == 3);

    // 被亂改的存檔：數值夾回範圍、不認得的欄位略過
    std::istringstream bad("coins -50\ncleared 9\nsmith 99 -1\nhello world\n");
    SaveData u;
    CHECK(u.read(bad));
    CHECK(u.coins == 0 && u.cleared == 3);
    CHECK(u.level(SmithItem::MaxHp) == 5 && u.level(SmithItem::Attack) == 0);
}

static void testDialogue() {
    std::istringstream in("# 註解\n[intro]\n婆婆|小燈，醒醒。\n小燈 | 天黑了嗎？\n沒有分隔線\n[empty]\n");
    DialogueScript d;
    CHECK(d.parse(in));
    CHECK(d.get("intro").size() == 2);
    CHECK(d.get("intro")[1].speaker == "小燈" && d.get("intro")[1].text == "天黑了嗎？");   // 前後空白會被去掉
    CHECK(d.badLines() == 1);
    CHECK(d.has("empty") && d.get("empty").empty());
    CHECK(d.get("nope").empty());

    std::string s = "ab小燈";
    CHECK(utf8Length(s) == 4);            // 中文字一個算一個
    CHECK(utf8Prefix(s, 3) == "ab小");
    CHECK(utf8Prefix(s, 0).empty());
    CHECK(utf8Prefix(s, 10) == s);
}

static void testPlayOptions() {
    PlayOptions o;
    CHECK(!o.god && o.speed() == 1.0f);   // 預設 = 正常遊玩
    o.cycleSpeed(1);
    CHECK(o.speed() == 1.5f);
    o.cycleSpeed(1);
    CHECK(o.speed() == 2.0f);             // 最快 2 倍
    o.cycleSpeed(1);                      // 最快的下一檔回到 ×1
    CHECK(o.speed() == 1.0f);
    o.cycleSpeed(-1);
    CHECK(o.speed() == 2.0f);
    o.speedStep = 9;                      // 超出範圍的值會夾回最快檔
    CHECK(o.speed() == 2.0f);
}

static void testDifficulty() {
    const DifficultyRule& easy = difficultyRule(Difficulty::Easy);
    const DifficultyRule& normal = difficultyRule(Difficulty::Normal);
    const DifficultyRule& hard = difficultyRule(Difficulty::Nightmare);
    // 普通 = 原本的遊戲，全部 1 倍
    CHECK(normal.enemyHp == 1 && normal.enemySpeed == 1 && normal.damageTaken == 1 && normal.spawn == 1 && normal.coins == 1);
    CHECK(easy.enemyHp < 1 && easy.damageTaken < 1 && hard.enemyHp > 1 && hard.damageTaken > 1);
    CHECK(easy.coins < 1 && hard.coins > 1);   // 越難，獎勵越多
    CHECK(PlayOptions{}.difficulty == Difficulty::Normal);
    CHECK(cycleDifficulty(Difficulty::Nightmare, 1) == Difficulty::Easy);
    CHECK(cycleDifficulty(Difficulty::Easy, -1) == Difficulty::Nightmare);

    // 小數倍率：長期平均要剛好
    FractionCounter c;
    int total = 0;
    for (int i = 0; i < 100; ++i) total += c.add(1.3f);
    CHECK(total >= 129 && total <= 131);
    FractionCounter e;
    total = 0;
    for (int i = 0; i < 100; ++i) total += e.add(0.8f);
    CHECK(total >= 79 && total <= 81);

    // 最高難度紀錄：存讀一致、壞掉的值夾回範圍、舊存檔沒有這一行也能讀
    SaveData s;
    s.best = {3, 1, 0};
    std::stringstream ss;
    s.write(ss);
    SaveData t;
    CHECK(t.read(ss) && t.best == s.best);
    std::istringstream bad("best 9 -4\n"), old("coins 5\ncleared 2\n");
    CHECK(t.read(bad) && t.best[0] == 3 && t.best[1] == 0);
    CHECK(t.read(old) && t.cleared == 2 && t.best[0] == 0);
}

static void testEvolution() {
    CHECK(!canEvolve(4, 5, false));   // 武器還沒滿級
    CHECK(!canEvolve(5, 0, false));   // 沒有指定的被動
    CHECK(!canEvolve(5, 1, true));    // 已經進化過
    CHECK(canEvolve(5, 1, false));
    std::set<UpgradeId> passives;
    for (int i = 0; i < kWeaponKinds; ++i) {
        UpgradeId w = static_cast<UpgradeId>(i);
        UpgradeId evo = evolutionOf(w), p = evolutionPassive(w);
        CHECK(isEvolution(evo) && !isEvolution(w) && !isWeaponUpgrade(evo));
        CHECK(weaponOfEvolution(evo) == w);            // 來回換算一致
        CHECK(!isWeaponUpgrade(p) && !isEvolution(p) && p != UpgradeId::Heal);
        passives.insert(p);
        CHECK(std::string(upgradeName(evo)) != "?" && !upgradeDesc(evo, 1).empty());
        CHECK(!evolutionHint(w).empty() && !evolutionHint(p).empty());
    }
    CHECK(passives.size() == 4);                       // 四把武器各用一個不同的被動
    CHECK(evolutionHint(UpgradeId::Heal).empty());
}

int main() {
    testDifficulty();
    testEvolution();
    testPlayOptions();
    testFlowField();
    testWaveScript();
    testCooldown();
    testCardDraw();
    testSaveData();
    testDialogue();
    if (failures == 0) std::printf("All logic tests passed.\n");
    else std::printf("%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
