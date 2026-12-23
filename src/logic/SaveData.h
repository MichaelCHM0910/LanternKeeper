#pragma once
// 存檔（save.txt）與鐵匠鋪的價格表。純邏輯、不 include Allegro → 可以在 make test 測試。
//
// save.txt 是純文字，一行一個欄位，可以用記事本打開：
//   coins 120
//   cleared 1
//   smith 2 1 0 0 0
//   best 3 2 0
//   seen intro before1 after1
// 讀檔時不認得的欄位會略過、數值會被夾回合理範圍 → 檔案被改壞也不會讓遊戲當掉。
#include <array>
#include <iosfwd>
#include <set>
#include <string>

// 鐵匠鋪的五種永久強化（順序 = 商店顯示順序 = save.txt 裡 smith 那一行的順序）
enum class SmithItem { MaxHp, Attack, Speed, Pickup, Revive };
constexpr int kSmithItems = 5;

struct SaveData {
    int coins = 0;
    int cleared = 0;                     // 已經通過的最後一關（0 = 一關都還沒過）
    std::array<int, kSmithItems> smith{};   // 每種強化目前的等級
    std::array<int, 3> best{};           // 每一夜通過過的最高難度（0 = 沒有紀錄、1 輕鬆、2 普通、3 惡夢）
    std::set<std::string> seen;          // 看過的劇情對話 id（看過的不會再自動播）

    int unlockedStage() const { return cleared >= 3 ? 3 : cleared + 1; }   // 告示板可以選到第幾關
    int level(SmithItem it) const { return smith[static_cast<int>(it)]; }

    bool read(std::istream& in);
    void write(std::ostream& out) const;
    bool loadFile(const std::string& path);   // 沒有檔案 → 回傳 false，內容維持預設值（新遊戲）
    bool saveFile(const std::string& path) const;
};

// ---- 鐵匠鋪 ----
const char* smithName(SmithItem it);
std::string smithDesc(SmithItem it);       // 每一級的效果
int smithMaxLevel(SmithItem it);
int smithPrice(SmithItem it, int currentLevel);   // 買下一級要多少金幣；已經滿級回傳 -1
// 買一級：金幣夠、還沒滿級才會成功（扣錢 + 升級），否則什麼都不改
bool smithBuy(SaveData& s, SmithItem it);

// 每一級強化對主角數值的影響（Level 開場時套用）
struct SmithBonus {
    float maxHp = 0;        // +HP
    float damageMul = 1;    // 攻擊力倍率
    float speedMul = 1;     // 移動速度倍率
    float pickupMul = 1;    // 拾取範圍倍率
    int revives = 0;        // 每一關可以復活幾次
};
SmithBonus smithBonus(const SaveData& s);
