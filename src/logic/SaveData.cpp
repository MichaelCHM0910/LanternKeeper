#include "logic/SaveData.h"

#include <algorithm>
#include <fstream>
#include <istream>
#include <ostream>
#include <sstream>

namespace {
// 價格 = 基本價 ×（目前等級 + 1）：越後面越貴
constexpr int kBasePrice[kSmithItems] = {30, 40, 30, 25, 150};
constexpr int kMaxLevel[kSmithItems] = {5, 5, 5, 5, 1};
}  // namespace

const char* smithName(SmithItem it) {
    switch (it) {
    case SmithItem::MaxHp:  return "厚實斗篷";
    case SmithItem::Attack: return "精鍛燈芯";
    case SmithItem::Speed:  return "輕便草鞋";
    case SmithItem::Pickup: return "磁石護符";
    case SmithItem::Revive: return "不滅燈油";
    }
    return "?";
}

std::string smithDesc(SmithItem it) {
    switch (it) {
    case SmithItem::MaxHp:  return "初始 HP +15";
    case SmithItem::Attack: return "攻擊力 +8%";
    case SmithItem::Speed:  return "移動速度 +5%";
    case SmithItem::Pickup: return "拾取範圍 +20%";
    case SmithItem::Revive: return "每一關倒下時可以復活 1 次（回復一半 HP）";
    }
    return "";
}

int smithMaxLevel(SmithItem it) { return kMaxLevel[static_cast<int>(it)]; }

int smithPrice(SmithItem it, int currentLevel) {
    if (currentLevel >= smithMaxLevel(it)) return -1;
    return kBasePrice[static_cast<int>(it)] * (currentLevel + 1);
}

bool smithBuy(SaveData& s, SmithItem it) {
    int& lv = s.smith[static_cast<int>(it)];
    int price = smithPrice(it, lv);
    if (price < 0 || s.coins < price) return false;
    s.coins -= price;
    ++lv;
    return true;
}

SmithBonus smithBonus(const SaveData& s) {
    SmithBonus b;
    b.maxHp = 15.0f * s.level(SmithItem::MaxHp);
    b.damageMul = 1.0f + 0.08f * s.level(SmithItem::Attack);
    b.speedMul = 1.0f + 0.05f * s.level(SmithItem::Speed);
    b.pickupMul = 1.0f + 0.20f * s.level(SmithItem::Pickup);
    b.revives = s.level(SmithItem::Revive);
    return b;
}

// ---------------- 讀寫 ----------------
bool SaveData::read(std::istream& in) {
    *this = SaveData{};   // 先回到預設值，讀到什麼就蓋掉什麼
    std::string line;
    bool any = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string key;
        ss >> key;
        if (key == "coins") {
            ss >> coins;
        } else if (key == "cleared") {
            ss >> cleared;
        } else if (key == "smith") {
            for (int i = 0; i < kSmithItems; ++i) {
                int v = 0;
                if (ss >> v) smith[i] = v;
            }
        } else if (key == "best") {
            for (int& b : best) {
                int v = 0;
                if (ss >> v) b = v;
            }
        } else if (key == "seen") {
            std::string id;
            while (ss >> id) seen.insert(id);
        } else {
            continue;   // 不認得的欄位：略過
        }
        any = true;
    }
    // 夾回合理範圍（invariant：之後的程式可以放心使用這些數值）
    coins = std::clamp(coins, 0, 999999);
    cleared = std::clamp(cleared, 0, 3);
    for (int& b : best) b = std::clamp(b, 0, 3);
    for (int i = 0; i < kSmithItems; ++i) smith[i] = std::clamp(smith[i], 0, smithMaxLevel(static_cast<SmithItem>(i)));
    return any;
}

void SaveData::write(std::ostream& out) const {
    out << "# 燈火守夜人 存檔\n";
    out << "coins " << coins << "\n";
    out << "cleared " << cleared << "\n";
    out << "smith";
    for (int v : smith) out << ' ' << v;
    out << "\n";
    out << "best";
    for (int b : best) out << ' ' << b;
    out << "\n";
    out << "seen";
    for (const auto& id : seen) out << ' ' << id;
    out << "\n";
}

bool SaveData::loadFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        *this = SaveData{};
        return false;
    }
    return read(in);
}

bool SaveData::saveFile(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    write(out);
    return static_cast<bool>(out);
}
