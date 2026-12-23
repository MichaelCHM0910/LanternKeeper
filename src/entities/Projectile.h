#pragma once
// 攻擊物件：主角武器發出的（打敵人），以及敵人發出的 EnemyShot（打主角）
#include "entities/Entity.h"

#include <allegro5/allegro.h>

#include <vector>

class Projectile : public Entity {
public:
    virtual float lightRadius() const { return 0.0f; }   // > 0 會在黑夜中發光
    virtual float glowSize() const { return 0.0f; }       // > 0：黑幕上面再疊一團光（加法混色）
    virtual ALLEGRO_COLOR glowColor() const { return al_map_rgb_f(0, 0, 0); }

protected:
    // 同一個攻擊物件不會重複打同一隻敵人（記錄敵人 id，而不是指標，避免懸空指標）
    bool alreadyHit(int id) const;
    void markHit(int id) { hitIds_.push_back(id); }

private:
    std::vector<int> hitIds_;
};

// 直線飛行：燈火彈、符咒，以及它們的進化（鳳凰火、五雷符）
class Bolt : public Projectile {
public:
    enum class Look { Fireball, Talisman, Phoenix, Thunder };
    Bolt(Look look, Vec2 p, Vec2 vel, float dmg, int pierce, float r);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    float lightRadius() const override { return look_ == Look::Phoenix ? 95.0f : (isFire() ? 55.0f : 30.0f); }
    float glowSize() const override;
    ALLEGRO_COLOR glowColor() const override;

private:
    bool isFire() const { return look_ == Look::Fireball || look_ == Look::Phoenix; }

    Look look_;
    Vec2 vel_;
    float dmg_;
    int pierce_;   // 還能再穿透幾隻
    int chains_ = 2;   // 五雷符：前 2 次命中會放連鎖閃電（避免一張符咒電遍全場）
    float life_ = 1.6f;
    float t_ = 0.0f;
};

// 火焰環：從施放位置往外擴散的一圈火
class FlameWave : public Projectile {
public:
    // lotus = 進化後的紅蓮業火；delay = 幾秒後才開始擴散
    FlameWave(Vec2 center, float maxRadius, float dmg, bool lotus = false, float delay = 0.0f);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    float lightRadius() const override { return ringR_ > 0 ? ringR_ + 30.0f : 0.0f; }

private:
    float maxR_, dmg_;
    bool lotus_;
    bool started_ = false;
    float ringR_ = 0.0f;
    float t_ = 0.0f;
};

// 敵人的飛行道具：骷髏弓手的箭、熔岩巨像的火球。碰到主角就造成傷害（衝刺無敵時會穿過去）
class EnemyShot : public Projectile {
public:
    enum class Look { Arrow, Fireball };
    EnemyShot(Look look, Vec2 p, Vec2 vel, float dmg);

    void update(Level& level, float dt) override;
    void draw(const Camera& cam) const override;
    float lightRadius() const override { return look_ == Look::Fireball ? 60.0f : 26.0f; }
    float glowSize() const override { return look_ == Look::Fireball ? 40.0f : 0.0f; }
    ALLEGRO_COLOR glowColor() const override { return al_map_rgb_f(0.8f, 0.3f, 0.08f); }

private:
    Look look_;
    Vec2 vel_;
    float dmg_;
    float life_ = 3.0f;
    float t_ = 0.0f;
};
