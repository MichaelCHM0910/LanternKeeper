#pragma once
// 三隻 Boss 共用的抽象基底類別。
// Level 和 HUD 只透過 Boss* 操作：「現在能不能打」「登場演出到哪裡」「名字和血條刻度」，
// 不需要知道是守墓人、竹林大妖還是熔岩巨像 → 新增 Boss 時不用改 Level 和 HUD。
#include "entities/Enemy.h"

#include <memory>
#include <vector>

class Boss : public Enemy {
public:
    explicit Boss(Vec2 pos) : Enemy(EnemyKind::Boss, pos, nullptr) {}
    // 工廠函式：依關卡建立對應的 Boss（第 1 關守墓人、第 2 關竹林大妖、第 3 關熔岩巨像）
    static std::unique_ptr<Boss> create(int stage, Vec2 pos);

    virtual void drawTelegraph(const Camera& cam) const = 0;   // 地面上的攻擊預警（畫在角色下面）
    virtual bool invulnerable() const = 0;                     // 登場、換階段演出時打不到
    virtual bool introPlaying() const = 0;                     // 登場演出中（Level 會暫停其他東西）
    virtual float introProgress() const = 0;                   // 0~1，HUD 的登場字卡用

    // ---- HUD 顯示用 ----
    virtual const char* name() const = 0;          // 血條上的名字
    virtual const char* angryName() const = 0;     // 第二階段之後的名字
    virtual const char* title() const = 0;         // 登場字卡的小標題
    virtual const char* description() const = 0;   // 登場字卡的說明
    virtual std::vector<float> phaseMarks() const = 0;   // 血條上換階段的刻度（例如 0.5）
    virtual const char* statusText() const { return nullptr; }   // 血條上的狀態（例如「暈眩：傷害 2 倍」）

    int phase() const { return phase_; }

protected:
    // 走向主角的方向：很近就直走，否則沿 BFS 流場走（竹林、礦坑有很多牆，直走會卡住）
    Vec2 chaseDir(const Level& level) const;
    // 走路狀態每幀呼叫：主角離太遠一段時間 → Boss 瞬移到主角附近（畫面外）
    void catchUp(Level& level, float dt);
    int phase_ = 1;
    float farTime_ = 0;
};
