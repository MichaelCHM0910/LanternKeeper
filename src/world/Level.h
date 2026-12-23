#pragma once
// 關卡：擁有這一關所有的遊戲物件，負責更新順序、碰撞檢查與生成／移除。
//
// 重要規則（mark-then-sweep）：
//   一幀當中「不會」對 enemies_ / projectiles_ / pickups_ 做 push_back 或 erase。
//   - 新物件先放進 newXxx_ 待加入清單
//   - 死亡物件只設 alive = false
//   - 這一幀最後由 flushPending() 和 sweepDead() 統一加入、移除
//   所以在走訪容器時拿到的 Enemy* 在整個這一幀都是有效的。
#include "core/Camera.h"
#include "entities/Enemy.h"
#include "entities/Lantern.h"
#include "entities/Pickup.h"
#include "entities/Player.h"
#include "entities/Projectile.h"
#include "logic/Difficulty.h"
#include "logic/FlowField.h"
#include "logic/Upgrades.h"
#include "logic/WaveScript.h"
#include "world/Effects.h"
#include "world/Lighting.h"
#include "world/TileMap.h"

#include <deque>
#include <memory>
#include <random>
#include <string>
#include <vector>

class Game;
class Input;
class Boss;

// 從天上掉下來的東西（第 3 關落石、竹林大妖的落竹）：先在地上畫預警圈，delay 秒後落地造成範圍傷害
enum class HazardLook { Rock, Bamboo };
struct Hazard {
    Vec2 pos;
    float delay;    // 幾秒後落地
    float radius;
    float dmg;
    HazardLook look;
    float t = 0.0f;
    bool landed = false;
};

struct LevelStats {
    int stage = 1;
    float time = 0;
    int kills = 0;
    int coins = 0;
    int level = 1;
    int lanternsLit = 0, lanternsTotal = 0;
    float bossHpLeft = -1;   // Boss 剩下的血量比例；-1 = Boss 還沒出現
    Difficulty difficulty = Difficulty::Normal;
};

class Level {
public:
    Level(Game& game, int stage);
    ~Level();
    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    bool load();
    void update(float dt, const Input& in);
    void draw(bool debugFlow);

    // ---- 查詢（給實體、武器、HUD 用）----
    Game& game() { return game_; }
    Player& player() { return *player_; }
    const Player& player() const { return *player_; }
    const TileMap& map() const { return map_; }
    const FlowField& flow() const { return flow_; }
    const FlowField& bigFlow() const { return bigFlow_; }   // 牆加粗一格的流場（Boss 走路用）
    Effects& fx() { return fx_; }
    std::vector<std::unique_ptr<Enemy>>& enemies() { return enemies_; }
    std::vector<Enemy*> nearestEnemies(Vec2 p, float maxDist, int n) const;
    const Boss* boss() const { return boss_; }
    int stage() const { return stage_; }
    Difficulty difficulty() const { return difficulty_; }
    Enemy* bossTarget();   // 武器瞄準用：Boss 存在而且可以被打時回傳它，否則 nullptr
    const std::vector<std::unique_ptr<Lantern>>& lanterns() const { return lanterns_; }

    // ---- 延遲加入 ----
    void spawnEnemy(std::unique_ptr<Enemy> e);
    // 畫面上的小怪數量還沒到上限才可以再生（出怪檔、Boss 召喚都要先問這個；不告訴玩家）
    bool canSpawnEnemy() const;
    static constexpr int kEnemyCap = 150;        // 平常
    int bossFightCap() const;                    // Boss 戰：少一點，才打得到 Boss（第 1 關最少）
    void spawnProjectile(std::unique_ptr<Projectile> p);
    void spawnPickup(PickupKind kind, Vec2 pos, int value = 1);
    void addHazard(Vec2 pos, float delay, float radius, float dmg, HazardLook look);

    // ---- 事件 ----
    void onEnemyKilled(Enemy& e);
    void onLanternLit(Lantern& l);
    void collect(Pickup& p);
    void damagePlayer(float dmg);
    void onPlayerRevived();   // 不滅燈油：主角倒下後復活
    void showBanner(const std::string& text, const std::string& sub = "");
    void hitStop(float seconds) { hitStop_ = std::max(hitStop_, seconds); }   // 停格（打擊感）
    // ---- 主角的攻擊（武器和子彈都呼叫這裡，不直接呼叫 takeHit）----
    // 統一處理爆擊（10% 機率 1.8 倍傷害）、打擊火花、爆擊時的停格
    void strike(Enemy& e, float dmg, Vec2 dir, float knock, ALLEGRO_COLOR spark);
    void explode(Vec2 p, float radius, float dmg, int exceptId);          // 鳳凰火：範圍傷害
    void chainLightning(Enemy& from, float dmg, int jumps);               // 五雷符：跳到附近的敵人
    static constexpr float kCritChance = 0.10f, kCritMul = 1.8f;
    void flashScreen(ALLEGRO_COLOR c, float seconds) {
        flashColor_ = c;
        flash_ = flashMax_ = seconds;
    }

    // ---- 升級 ----
    std::vector<UpgradeId> upgradeOptions(int n);
    int nextLevelOf(UpgradeId id) const;
    void applyUpgrade(UpgradeId id);
    int pendingLevelUps() const { return pendingLevelUps_; }
    void consumeLevelUp() {
        if (pendingLevelUps_ > 0) --pendingLevelUps_;
    }

    // ---- 狀態 ----
    float elapsed() const { return elapsed_; }
    float nightLeft() const { return std::max(0.0f, nightLength_ - elapsed_); }
    bool timeUp() const { return timeUp_; }
    bool bossDefeated() const { return bossDefeated_; }
    int lanternsLit() const { return lit_; }
    LevelStats stats() const;
    const std::string& banner() const { return banner_; }
    const std::string& bannerSub() const { return bannerSub_; }
    bool bossIntro() const;          // Boss 登場演出中（畫面上下黑邊、其他東西暫停）
    float cinema() const { return cinema_; }   // 黑邊的進度 0~1
    bool sheltered() const { return sheltered_; }   // 主角正站在點亮的燈籠旁（會回血）
    bool allLit() const { return allLit_; }
    // 不急的教學提示：排隊，等目前的橫幅消失後才顯示（不會蓋掉重要訊息）
    void queueHint(const std::string& text, const std::string& sub);
    float bannerAlpha() const { return std::min(1.0f, bannerTime_ / 0.5f); }
    static const char* stageName(int stage);
    static const char* bossName(int stage);
    static constexpr float kShelterRadius = 230.0f;   // 點亮的燈籠周圍：回血範圍

    // ---- 除錯（錄影、測試用）----
    void applyOptions();   // 重新計算主角的攻擊力
    void debugLightAll();
    void debugLevelUp() { ++pendingLevelUps_; }
    void debugFillEnergy() { player_->energy = Player::kMaxEnergy; }
    void debugSkipTime(float s) { elapsed_ += s; }

private:
    void useUltimate();
    void addExp(int v);
    void spawnFromWave(const std::string& kind);
    int copiesOf(const std::string& kind);   // 依難度決定出怪檔的一隻要變成幾隻
    void spawnRing(int n);   // 包圍波：一圈鬼火同時從主角四周冒出來
public:
    Vec2 randomSpawnPoint(float r);   // 畫面外、走得到主角的空地（出怪、Boss 追不上時瞬移）
private:
    void spawnBoss();
    void separateEnemies();
    void handleContacts();
    void flushPending();
    void sweepDead();
    void drawFlowDebug();
    void drawEdgeArrows();
    void updateHazards(float dt);
    void updateRockfall(float dt);   // 第 3 關：落石區不定時落石
    void drawHazards(bool groundLayer) const;
    void stageHint(EnemyKind k);     // 第一次遇到新敵人時的說明
    void drawEdgeArrow(Vec2 world, ALLEGRO_COLOR c, const char* label, bool major = true);
    void drawLanternHints();   // 燈籠上方的點燈進度文字
    void updateShelter(float dt);
    void updateAmbient(float dt);
    void drawGlowLayer();
    bool evolvable(UpgradeId weapon) const;
    void onAllLanternsLit();
    float randf(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }
    int randi(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng_); }

    Game& game_;
    int stage_;
    const Difficulty difficulty_;     // 進關時就固定，中途不會變
    const DifficultyRule& rule_;      // 這個難度的倍率表
    FractionCounter spawnCount_, coinCount_;
    TileMap map_;
    FlowField flow_;
    FlowField bigFlow_;
    WaveScript waves_;
    Effects fx_;
    Lighting light_;
    Camera cam_;

    std::unique_ptr<Player> player_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    std::vector<std::unique_ptr<Projectile>> projectiles_;
    std::vector<std::unique_ptr<Pickup>> pickups_;
    std::vector<std::unique_ptr<Lantern>> lanterns_;
    // 待加入清單（這一幀結束才併入上面的容器）
    std::vector<std::unique_ptr<Enemy>> newEnemies_;
    std::vector<std::unique_ptr<Projectile>> newProjectiles_;
    std::vector<std::unique_ptr<Pickup>> newPickups_;

    // observer pointer：Boss 的擁有權在 enemies_；Boss 死亡的同一幀就設回 nullptr
    Boss* boss_ = nullptr;
    std::vector<Hazard> hazards_;   // 一般的值（不是指標），落地後過一下就移除
    float rockTimer_ = 3.0f;
    bool seenArcher_ = false, seenBug_ = false;

    std::mt19937 rng_;
    std::vector<std::string> spawnBuf_;
    float elapsed_ = 0.0f;
    float nightLength_ = 480.0f;   // 8 分鐘
    int pendingLevelUps_ = 0;
    int lit_ = 0;
    int kills_ = 0;
    int nextEnemyId_ = 1;
    int flowX_ = -1, flowY_ = -1;
    bool bossSpawned_ = false;
    bool bossDefeated_ = false;
    bool timeUp_ = false;
    bool allLit_ = false;
    float bossCountdown_ = -1.0f;   // 燈籠全亮後倒數，歸零時 Boss 登場
    bool ringHintShown_ = false;
    bool soulHintShown_ = false;
    std::deque<std::pair<std::string, std::string>> hints_;   // 排隊中的提示（標題, 說明）
    int bossSpawnSkip_ = 0;         // Boss 戰時出怪檔只生 1/3 的敵人
    float darkness_ = 0.88f;        // 黑幕濃度，燈籠全亮後慢慢變淡
    float hitStop_ = 0.0f;
    float critStopCd_ = 0.0f;       // 爆擊停格的冷卻：太常停格會覺得卡
    float ambientT_ = 0.0f;         // 環境光點（鬼火、螢火蟲、火星）的計時
    float slowMo_ = 0.0f;
    float cinema_ = 0.0f;
    bool sheltered_ = false;
    float shelterFx_ = 0.0f;
    bool shelterHintShown_ = false;
    float flash_ = 0.0f, flashMax_ = 0.35f;
    ALLEGRO_COLOR flashColor_{1, 1, 1, 1};
    std::string banner_, bannerSub_;
    float bannerTime_ = 0.0f;
};
