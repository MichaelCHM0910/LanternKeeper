#include "logic/Upgrades.h"

const char* upgradeName(UpgradeId id) {
    switch (id) {
    case UpgradeId::Fireball:  return "燈火彈";
    case UpgradeId::Orbit:     return "旋轉燈籠";
    case UpgradeId::Talisman:  return "符咒";
    case UpgradeId::FlameRing: return "火焰環";
    case UpgradeId::Speed:     return "輕快步伐";
    case UpgradeId::MaxHp:     return "強健體魄";
    case UpgradeId::Pickup:    return "引魂之手";
    case UpgradeId::Light:     return "明亮燈芯";
    case UpgradeId::Heal:      return "肉包大餐";
    case UpgradeId::EvoFireball:  return "鳳凰火";
    case UpgradeId::EvoOrbit:     return "走馬燈";
    case UpgradeId::EvoTalisman:  return "五雷符";
    case UpgradeId::EvoFlameRing: return "紅蓮業火";
    }
    return "?";
}

std::string upgradeDesc(UpgradeId id, int lv) {
    // 每把武器 Lv1~Lv5 的說明，數值對應 Weapon.cpp 裡的表格
    static const char* fireball[5] = {"自動朝最近的敵人發射火球", "傷害提高、冷卻縮短", "一次發射 2 顆",
                                      "傷害提高、冷卻縮短", "一次 3 顆，並可穿透 1 個敵人"};
    static const char* orbit[5] = {"2 盞小燈籠繞著你旋轉，碰到敵人造成傷害", "增加為 3 盞", "傷害提高、轉得更快",
                                   "增加為 4 盞", "增加為 5 盞，旋轉半徑變大"};
    static const char* talisman[5] = {"朝移動方向射出符咒，可穿透多個敵人", "穿透 +1、傷害提高", "一次射出 2 張",
                                      "穿透 +1、傷害提高", "一次射出 3 張"};
    static const char* ring[5] = {"每隔幾秒擴散一圈火焰並擊退敵人", "範圍變大", "傷害提高、冷卻縮短", "範圍變大",
                                  "冷卻大幅縮短"};
    int i = (lv < 1 ? 1 : (lv > 5 ? 5 : lv)) - 1;
    switch (id) {
    case UpgradeId::Fireball:  return fireball[i];
    case UpgradeId::Orbit:     return orbit[i];
    case UpgradeId::Talisman:  return talisman[i];
    case UpgradeId::FlameRing: return ring[i];
    case UpgradeId::Speed:     return "移動速度 +8%";
    case UpgradeId::MaxHp:     return "最大 HP +20，並回復 20 HP";
    case UpgradeId::Pickup:    return "魂珠吸取範圍 +25%";
    case UpgradeId::Light:     return "燈火照亮的半徑 +30";
    case UpgradeId::Heal:      return "回復 50 HP，並獲得 20 金幣";
    case UpgradeId::EvoFireball:  return "火球化成鳳凰，打中後爆炸，燒傷周圍所有敵人";
    case UpgradeId::EvoOrbit:     return "內外兩圈燈籠反方向旋轉";
    case UpgradeId::EvoTalisman:  return "打中敵人後放出閃電，連續跳到附近 3 隻敵人";
    case UpgradeId::EvoFlameRing: return "連續兩圈巨大火焰，每次施放回復 3 HP";
    }
    return "";
}

// ---------------- 武器進化 ----------------
// 進化卡片的順序和武器相同，所以加減固定的距離就能互相換算
UpgradeId evolutionOf(UpgradeId weapon) {
    return static_cast<UpgradeId>(static_cast<int>(UpgradeId::EvoFireball) + static_cast<int>(weapon));
}

UpgradeId weaponOfEvolution(UpgradeId evo) {
    return static_cast<UpgradeId>(static_cast<int>(evo) - static_cast<int>(UpgradeId::EvoFireball));
}

UpgradeId evolutionPassive(UpgradeId weapon) {
    switch (weapon) {
    case UpgradeId::Fireball: return UpgradeId::Light;
    case UpgradeId::Orbit:    return UpgradeId::Speed;
    case UpgradeId::Talisman: return UpgradeId::Pickup;
    default:                  return UpgradeId::MaxHp;   // 火焰環
    }
}

bool canEvolve(int weaponLevel, int passiveLevel, bool alreadyEvolved) {
    return !alreadyEvolved && weaponLevel >= kMaxUpgradeLevel && passiveLevel >= 1;
}

// 武器卡和被動卡都會寫出對應的進化，玩家才知道該怎麼搭配
std::string evolutionHint(UpgradeId id) {
    for (int i = 0; i < kWeaponKinds; ++i) {
        UpgradeId w = static_cast<UpgradeId>(i), p = evolutionPassive(w);
        std::string evo = upgradeName(evolutionOf(w));
        if (id == w) return std::string("Lv5 ＋ ") + upgradeName(p) + " → " + evo;
        if (id == p) return std::string("搭配 ") + upgradeName(w) + " Lv5 → " + evo;
    }
    return "";
}
