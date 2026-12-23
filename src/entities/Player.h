#pragma once
// 主角「小燈」
#include "core/Cooldown.h"
#include "entities/Entity.h"
#include "weapons/Weapon.h"

#include <array>
#include <deque>
#include <memory>
#include <vector>

class Input;
class TileMap;

class Player : public Entity {
public:
    static constexpr float kMaxEnergy = 100.0f;

    Player();
    void handleInput(const Input& in);
    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;

    // 小鎮用：只走路（沒有衝刺、武器、受傷），撞牆用 TileMap 處理
    void walk(const TileMap& map, float dt);
    void takeDamage(Level& level, float dmg);
    bool dead() const { return hp <= 0.0f; }
    bool dashing() const { return dashTime_ > 0.0f; }
    bool invulnerable() const { return dead() || dashing() || hurtTime_ > 0.0f || reviveTime_ > 0.0f; }
    bool reviving() const { return reviveTime_ > 0.0f; }

    // 升級所需經驗：前面快、後面慢（二次曲線）。
    // Lv1→2 要 7、Lv5 要 27、Lv10 要 67、Lv15 要 124；累積到 Lv10 和舊公式（5 + 5L）差不多
    int expToNext() const { return 4 + level * 3 + level * level / 3; }
    Weapon* weapon(WeaponType t) const;
    int maxWeaponLevel() const;

    // 數值（升級和鐵匠鋪會改）
    float hp = 100, maxHp = 100;
    float speed = 170;
    float pickupRadius = 60;
    float lightRadius = 200;
    float damageMul = 1.0f;
    int level = 1, exp = 0;
    float energy = 0;
    int coins = 0;
    int revives = 0;   // 鐵匠鋪「不滅燈油」：倒下時可以復活的次數
    std::array<int, 4> passive{};   // 速度、HP、吸取範圍、燈火半徑的等級

    Vec2 moveDir;            // 這一幀的移動輸入（已正規化）
    Vec2 facing{0.0f, 1.0f}; // 最後一次移動的方向（符咒往這裡射）
    Cooldown dashCd{2.0f};
    float deathTime = 0.0f;  // 死亡後經過的時間（死亡動畫用）

    std::vector<std::unique_ptr<Weapon>> weapons;   // 主角擁有自己的武器

private:
    bool wantDash_ = false;
    float dashTime_ = 0.0f;
    Vec2 dashDir_;
    float hurtTime_ = 0.0f;   // 受傷後的短暫無敵
    float reviveTime_ = 0.0f; // 復活後的無敵時間（身上有金色光圈）
    float anim_ = 0.0f;
    std::deque<Vec2> trail_;  // 衝刺殘影
};
