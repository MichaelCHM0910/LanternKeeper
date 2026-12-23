#pragma once
#include "entities/Entity.h"
#include "entities/MoveStrategy.h"

#include <memory>

enum class EnemyKind { Wisp, Bat, Thief, Elite, Archer, Bug, Boss };

class Enemy : public Entity {
public:
    Enemy(EnemyKind kind, Vec2 pos, std::unique_ptr<MoveStrategy> move);
    // 工廠函式：依種類設定數值與移動規則
    static std::unique_ptr<Enemy> create(EnemyKind kind, Vec2 pos);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override { drawWith(cam, 1.0f); }
    // alphaMul < 1：畫成半透明。黑幕蓋上之後再疊一層淡淡的身影 → 遠處、暗處的怪物也看得出是怪物
    virtual void drawWith(const Camera& cam, float alphaMul) const;
    virtual void drawGlow(const Camera& cam) const;   // 黑暗中仍看得見的部分（眼睛、火焰核心）
    virtual void takeHit(Level& level, float dmg, Vec2 knockDir, float knock);

    void moveBy(Level& level, Vec2 delta);
    void vanish();   // 不掉落東西直接消失（逃走、天亮）

    // 活著且不在死亡動畫中 → 會被攻擊、會撞人
    bool active() const { return alive && dyingTime_ < 0.0f; }
    // 剛生出來、正在從地面冒出來（這段時間不會動、也不會撞傷主角）
    bool spawning() const { return spawnTime_ > 0.0f; }

    EnemyKind kind;
    int id = 0;   // 由 Level 指定，武器用來記錄「打過誰」
    float hp = 10, maxHp = 10;
    float speed = 60;
    float contactDamage = 8;
    bool flying = false;
    float lifeLimit = -1;   // > 0：幾秒後逃走消失（金幣小偷）
    float lifeMax = -1;     // lifeLimit 的初始值（畫倒數圈用）

protected:
    void startDying(Level& level, bool dropLoot);
    Vec2 lungeVelocity(Level& level, float dt, Vec2 normal);

    // 撲擊（小型 FSM，鬼火與精英怪）：靠近主角 → 蓄力（發抖、眼睛變紅）→ 往前猛衝 → 冷卻
    enum class Lunge { None, Windup, Dash };
    Lunge lunge_ = Lunge::None;
    float lungeT_ = 0.0f;
    float lungeCd_ = 1.5f;
    Vec2 lungeDir_;
    Vec2 face_{0, 1};          // 面向（畫眼睛看的方向）
    float spawnTime_ = 0.0f;   // > 0：冒出來的動畫還剩幾秒
    float emberT_ = 0.0f;      // 鬼火拖尾火星的計時

    std::unique_ptr<MoveStrategy> move_;   // 擁有自己的移動規則
    Vec2 knock_;
    float hitFlash_ = 0.0f;
    float anim_ = 0.0f;
    float dyingTime_ = -1.0f;
    float deathDuration_ = 0.35f;
};
