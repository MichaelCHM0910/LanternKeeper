#pragma once
// 四種武器繼承共同的 Weapon 基底類別，由主角持有（vector<unique_ptr<Weapon>>）。
// 每把武器 Lv1~Lv5，數值放在 Weapon.cpp 的表格裡。
#include "core/Cooldown.h"
#include "core/Vec2.h"

#include <memory>
#include <unordered_map>

class Effects;
class Level;
class Player;
struct Camera;

enum class WeaponType { Fireball, Orbit, Talisman, FlameRing };   // 順序和 UpgradeId 前 4 個相同

class Weapon {
public:
    static constexpr int kMaxLevel = 5;
    static std::unique_ptr<Weapon> create(WeaponType type);

    explicit Weapon(WeaponType type) : type_(type) {}
    virtual ~Weapon() = default;

    virtual void update(Level& level, Player& owner, float dt) = 0;
    virtual void draw(const Camera&, const Player&) const {}   // 大部分武器不用畫（由子彈自己畫）
    virtual void drawGlow(const Camera&, const Player&, const Effects&) const {}   // 黑夜上面的發光部分

    void levelUp() {
        if (level_ < kMaxLevel) ++level_;
    }
    void evolve() { evolved_ = true; }   // 進化：Lv5 之後的最終型態，每把武器在 update() 裡自己換招
    bool evolved() const { return evolved_; }
    int level() const { return level_; }
    WeaponType type() const { return type_; }

protected:
    WeaponType type_;
    int level_ = 1;
    bool evolved_ = false;
    Cooldown cd_;
};

// 燈火彈：自動朝最近的敵人發射火球
class FireballWeapon : public Weapon {
public:
    FireballWeapon() : Weapon(WeaponType::Fireball) {}
    void update(Level& level, Player& owner, float dt) override;

private:
    int volley_ = 0;   // 第幾輪發射：Boss 戰時偶數輪優先打 Boss
};

// 旋轉燈籠：幾盞小燈籠繞著主角轉
class OrbitWeapon : public Weapon {
public:
    OrbitWeapon() : Weapon(WeaponType::Orbit) {}
    void update(Level& level, Player& owner, float dt) override;
    void draw(const Camera& cam, const Player& owner) const override;
    void drawGlow(const Camera& cam, const Player& owner, const Effects& fx) const override;

private:
    int count() const;   // 現在有幾盞（進化後 = 內圈 5 + 外圈 6）
    Vec2 lanternPos(const Player& owner, int i) const;
    float angle_ = 0.0f;
    std::unordered_map<int, float> hitCooldown_;   // 敵人 id → 還要多久才能再打到它
};

// 符咒：朝移動方向射出，可穿透
class TalismanWeapon : public Weapon {
public:
    TalismanWeapon() : Weapon(WeaponType::Talisman) {}
    void update(Level& level, Player& owner, float dt) override;
};

// 火焰環：每隔幾秒以主角為中心擴散一圈火
class FlameRingWeapon : public Weapon {
public:
    FlameRingWeapon() : Weapon(WeaponType::FlameRing) {}
    void update(Level& level, Player& owner, float dt) override;
};
