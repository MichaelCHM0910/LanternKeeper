#pragma once
// 升級卡片的種類、名稱與說明文字
#include <string>

// 前 4 個是武器（順序和 WeaponType 相同），接著 4 個被動，然後是「全部滿級」時的補血卡，
// 最後 4 個是武器進化（順序也和武器相同）
enum class UpgradeId {
    Fireball, Orbit, Talisman, FlameRing,
    Speed, MaxHp, Pickup, Light,
    Heal,
    EvoFireball, EvoOrbit, EvoTalisman, EvoFlameRing
};

constexpr int kWeaponKinds = 4;
constexpr int kPassiveKinds = 4;
constexpr int kMaxUpgradeLevel = 5;

inline bool isWeaponUpgrade(UpgradeId id) { return static_cast<int>(id) < kWeaponKinds; }

const char* upgradeName(UpgradeId id);
// nextLevel：選了之後會變成幾級（1 = 新武器／第一次拿）
std::string upgradeDesc(UpgradeId id, int nextLevel);

// ---- 武器進化 ----
// 條件：武器 Lv5 + 拿過指定的被動（至少 1 級）+ 還沒進化。
// 武器 ↔ 進化 ↔ 被動的對應：
//   燈火彈   + 明亮燈芯 → 鳳凰火     旋轉燈籠 + 輕快步伐 → 走馬燈
//   符咒     + 引魂之手 → 五雷符     火焰環   + 強健體魄 → 紅蓮業火
inline bool isEvolution(UpgradeId id) { return static_cast<int>(id) >= static_cast<int>(UpgradeId::EvoFireball); }
UpgradeId evolutionOf(UpgradeId weapon);          // 武器 → 進化後的卡片
UpgradeId weaponOfEvolution(UpgradeId evo);       // 進化卡片 → 原本的武器
UpgradeId evolutionPassive(UpgradeId weapon);     // 進化需要哪個被動
bool canEvolve(int weaponLevel, int passiveLevel, bool alreadyEvolved);
// 卡片最下面的提示，例如「Lv5 ＋ 明亮燈芯 → 鳳凰火」；沒有相關的進化就回傳空字串
std::string evolutionHint(UpgradeId id);
