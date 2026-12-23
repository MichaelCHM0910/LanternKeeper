#pragma once
// 小鎮裡可以互動的東西：村長婆婆、鐵匠、告示板，還有村民、民宅的門、藏金幣的木桶。
// TownScene 只透過 Npc* 呼叫 update／draw／interact，按 E 時「要做什麼」由每個子類別自己決定：
//   婆婆 → 播劇情對話（交代任務）   鐵匠 → 打招呼後打開商店   告示板 → 打開選關面板
//
// 為什麼不繼承 Entity：Entity::update 需要 Level（關卡裡的碰撞、敵人），小鎮沒有 Level，
// NPC 也不需要 AI 或碰撞判定，所以另外做一個小的基底類別。
#include "core/Vec2.h"

#include <string>

struct Camera;
struct SaveData;
class TownScene;

class Npc {
public:
    explicit Npc(Vec2 p) : pos(p) {}
    virtual ~Npc() = default;
    Npc(const Npc&) = delete;
    Npc& operator=(const Npc&) = delete;

    virtual void update(float dt) { t_ += dt; }
    virtual void draw(const Camera& cam) const = 0;
    virtual void interact(TownScene& town) = 0;          // 玩家在旁邊按 E
    virtual const char* label() const = 0;               // 名字（提示文字用）
    virtual const char* action() const { return "說話"; }
    // 頭上的小圖示：'!' = 有新的事情要說、'$' = 有買得起的東西、0 = 沒有
    virtual char badge(const SaveData&) const { return 0; }
    // 身體的中心：擋路和「能不能按 E」都從這裡量。人物就是腳下的 pos；
    // 告示板比較高，中心在木板中間 → 從北邊、南邊靠近都一樣能互動
    virtual Vec2 center() const { return pos; }

    Vec2 pos;
    float radius = 15.0f;        // 擋路的範圍
    float talkRange = 72.0f;     // 走到這個距離內才能按 E

protected:
    float t_ = 0.0f;
};

class Granny : public Npc {
public:
    using Npc::Npc;
    void draw(const Camera& cam) const override;
    void interact(TownScene& town) override;
    const char* label() const override { return "村長婆婆"; }
    char badge(const SaveData& s) const override;
};

class Smith : public Npc {
public:
    explicit Smith(Vec2 p) : Npc(p) { radius = 18.0f; }
    void update(float dt) override;
    void draw(const Camera& cam) const override;
    void interact(TownScene& town) override;
    const char* label() const override { return "鐵匠阿鋼"; }
    const char* action() const override { return "說話（鐵匠鋪）"; }
    char badge(const SaveData& s) const override;

private:
    float hammer_ = 0.0f;   // 打鐵動畫：每 1.6 秒敲一下
};

class NoticeBoard : public Npc {
public:
    explicit NoticeBoard(Vec2 p) : Npc(p) { radius = 28.0f; }
    Vec2 center() const override { return pos + Vec2{0.0f, -14.0f}; }   // 木板中間（pos 是柱子底部）
    void draw(const Camera& cam) const override;
    void interact(TownScene& town) override;
    const char* label() const override { return "告示板"; }
    const char* action() const override { return "查看（選擇關卡）"; }
    char badge(const SaveData& s) const override;
};

// ---- 12-12 小鎮閒聊：不推進劇情，只是讓小鎮更熱鬧、順便藏一點金幣 ----

// 村民：在家門口附近慢慢走來走去；說的話會隨著「通過幾夜」改變
//   對話段落 id = <prefix>_<已通過的夜數>，例如 fu_0、fu_1……（在 dialogue.txt 裡）
class Villager : public Npc {
public:
    Villager(Vec2 home, const char* name, const char* spriteName, const char* prefix, float wander)
        : Npc(home), home_(home), name_(name), sprite_(spriteName), prefix_(prefix), wander_(wander) {}
    void update(float dt) override;
    void draw(const Camera& cam) const override;
    void interact(TownScene& town) override;
    const char* label() const override { return name_; }
    char badge(const SaveData& s) const override;   // 這個進度的閒聊還沒聽過 → '!'

private:
    std::string dialogueId(const SaveData& s) const;
    Vec2 home_;
    const char* name_;
    const char* sprite_;
    const char* prefix_;
    float wander_;           // 左右走動的範圍（像素）
    float dir_ = 1.0f;
    float pause_ = 0.0f;     // 走到端點停一下
    bool talking_ = false;   // 被搭話時停下來
};

// 民宅的門：敲門 → 住在裡面的人隔著門聊天；第一次敲門會送金幣
class HouseDoor : public Npc {
public:
    HouseDoor(Vec2 p, const char* who, std::string id, int gift)
        : Npc(p), who_(who), id_(std::move(id)), gift_(gift) { radius = 0; talkRange = 60.0f; }
    void draw(const Camera&) const override {}   // 門是房子的一部分（TownScene 畫）
    void interact(TownScene& town) override;
    const char* label() const override { return who_; }
    const char* action() const override { return "敲門"; }

private:
    const char* who_;
    std::string id_;   // 對話段落：<id>_gift（第一次）、<id>（之後）
    int gift_;
};

// 木桶：翻一翻可能找到別人藏的金幣（每個只能拿一次，記在存檔的 seen）
class Stash : public Npc {
public:
    Stash(Vec2 p, std::string id, int coins, bool found)
        : Npc(p), id_(std::move(id)), coins_(coins), found_(found) { radius = 0; talkRange = 58.0f; }
    void draw(const Camera& cam) const override;   // 還沒被找到時偶爾閃一下，提示玩家
    void interact(TownScene& town) override;
    const char* label() const override { return "木桶"; }
    const char* action() const override { return "翻找"; }

private:
    std::string id_;
    int coins_;
    bool found_;
};
