#include "world/Level.h"

#include "core/Game.h"
#include "core/Input.h"
#include "entities/Boss.h"
#include "logic/CardDraw.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

using draw::col;

namespace {
// erase-remove：把 alive == false 的物件從容器移除（unique_ptr 會自動 delete）
template <typename T>
void eraseDead(std::vector<std::unique_ptr<T>>& v) {
    v.erase(std::remove_if(v.begin(), v.end(), [](const std::unique_ptr<T>& x) { return !x->alive; }), v.end());
}
template <typename T>
void moveAll(std::vector<std::unique_ptr<T>>& from, std::vector<std::unique_ptr<T>>& to) {
    for (auto& x : from) to.push_back(std::move(x));
    from.clear();
}
}  // namespace

Level::Level(Game& game, int stage)
    : game_(game), stage_(stage), difficulty_(game.options().difficulty), rule_(difficultyRule(difficulty_)), rng_(std::random_device{}()) {}
Level::~Level() = default;

const char* Level::stageName(int stage) {
    switch (stage) {
    case 1: return "墓園";
    case 2: return "竹林";
    case 3: return "廢礦坑";
    default: return "?";
    }
}

const char* Level::bossName(int stage) {
    switch (stage) {
    case 1: return "守墓人";
    case 2: return "竹林大妖";
    case 3: return "熔岩巨像";
    default: return "?";
    }
}

int Level::bossFightCap() const {
    // 第 1 關是教學關，Boss 戰時小怪最少；再乘上難度的數量倍率
    const int base = stage_ == 1 ? 25 : (stage_ == 2 ? 35 : 40);
    return static_cast<int>(base * rule_.spawn);
}

bool Level::load() {
    std::string mapPath = "assets/maps/stage" + std::to_string(stage_) + ".txt";
    if (!map_.load(mapPath)) {
        std::fprintf(stderr, "[Level] 無法讀取地圖 %s\n", mapPath.c_str());
        return false;
    }
    map_.setTheme(stage_);   // 地面、牆、障礙物依關卡換畫法（墓園／竹林／礦坑）
    flow_.reset(map_.width(), map_.height(), map_.solidGrid());
    bigFlow_.reset(map_.width(), map_.height(), FlowField::dilate(map_.width(), map_.height(), map_.solidGrid()));

    std::string wavePath = "assets/waves/stage" + std::to_string(stage_) + ".txt";
    if (!waves_.load(wavePath)) std::fprintf(stderr, "[Level] 出怪檔 %s 讀取失敗或是空的\n", wavePath.c_str());
    if (waves_.badLines() > 0) std::fprintf(stderr, "[Level] 出怪檔有 %d 行格式錯誤，已略過\n", waves_.badLines());

    light_.init(Game::kWidth, Game::kHeight);

    player_ = std::make_unique<Player>();
    player_->pos = map_.playerStart();
    player_->weapons.push_back(Weapon::create(WeaponType::Fireball));   // 初始武器
    // 鐵匠鋪的永久強化（存在 save.txt）
    SmithBonus bonus = smithBonus(game_.save());
    player_->maxHp += bonus.maxHp;
    player_->hp = player_->maxHp;
    player_->speed *= bonus.speedMul;
    player_->pickupRadius *= bonus.pickupMul;
    player_->revives = bonus.revives;
    applyOptions();   // 攻擊力 = 鐵匠鋪加成

    for (Vec2 p : map_.lanternSpots()) lanterns_.push_back(std::make_unique<Lantern>(p));
    cam_.snap(player_->pos, map_.pixelW(), map_.pixelH());
    showBanner(std::string("第 ") + std::to_string(stage_) + " 夜．" + stageName(stage_),
               "找到並點亮 " + std::to_string(lanterns_.size()) + " 盞石燈籠（畫面邊緣的橘色箭頭會指路）");
    if (stage_ == 2) queueHint("竹林像迷宮一樣", "竹叢擋路，跟著橘色箭頭找路；Boss 撞到竹叢會暈倒");
    if (stage_ == 3) queueHint("小心落石！", "地上有裂痕的地方會落石，出現紅圈就快離開");
    return true;
}

// ============================================================
//  更新
// ============================================================
void Level::update(float dt, const Input& in) {
    if (hitStop_ > 0) {   // 停格：這幾幀整個世界不動
        hitStop_ -= dt;
        return;
    }
    if (bannerTime_ > 0) bannerTime_ -= dt;
    if (bannerTime_ <= 0 && !hints_.empty()) {   // 輪到排隊中的提示
        showBanner(hints_.front().first, hints_.front().second);
        hints_.pop_front();
    }
    if (flash_ > 0) flash_ -= dt;
    if (critStopCd_ > 0) critStopCd_ -= dt;
    if (slowMo_ > 0) {   // 慢動作（打倒 Boss 的瞬間）
        slowMo_ -= dt;
        dt *= 0.35f;
    }
    Player& p = *player_;
    const bool intro = bossIntro();
    cinema_ = std::clamp(cinema_ + (intro ? dt : -dt) * 2.5f, 0.0f, 1.0f);
    if (!intro) elapsed_ += dt;   // 登場演出時夜晚倒數暫停

    // 1. 主角（武器也在這裡更新，發射的子彈先進待加入清單）；登場演出時不能動
    if (!intro) {
        p.handleInput(in);
        if (in.pressed(ALLEGRO_KEY_Q)) useUltimate();
        p.update(*this, dt);
    }

    // 2. BFS 流場：主角換格子時才重新計算
    int ptx = TileMap::toTile(p.pos.x), pty = TileMap::toTile(p.pos.y);
    if (ptx != flowX_ || pty != flowY_) {
        flow_.compute(ptx, pty);
        if (boss_) bigFlow_.computeNear(ptx, pty);   // 只有 Boss 在場時才需要
        flowX_ = ptx;
        flowY_ = pty;
    }

    // 3. 依出怪檔生成敵人（Boss 登場演出時暫停）
    if (!bossDefeated_ && !intro) {
        spawnBuf_.clear();
        waves_.update(elapsed_, spawnBuf_);
        for (const auto& kind : spawnBuf_)
            for (int n = copiesOf(kind); n > 0; --n) spawnFromWave(kind);
    }

    // 4. 其他物件（登場演出時只有 Boss 在動）
    for (auto& e : enemies_)
        if (!intro || e->kind == EnemyKind::Boss) e->update(*this, dt);
    if (!intro) {
        separateEnemies();
        for (auto& pr : projectiles_) pr->update(*this, dt);
        for (auto& pk : pickups_) pk->update(*this, dt);
        for (auto& l : lanterns_) l->update(*this, dt);
        handleContacts();
        updateShelter(dt);
        updateHazards(dt);
        if (stage_ == 3 && !bossDefeated_) updateRockfall(dt);
    }

    // 燈籠全亮 → 倒數後 Boss 登場；黑幕慢慢變淡
    if (bossCountdown_ > 0) {
        bossCountdown_ -= dt;
        if (bossCountdown_ <= 0) spawnBoss();
    }
    // 每點亮一盞，整張地圖就亮一點；全部點亮時幾乎沒有暗處
    float litK = lanterns_.empty() ? 0.0f : static_cast<float>(lit_) / lanterns_.size();
    float targetDark = allLit_ ? 0.30f : 0.88f - 0.20f * litK;
    darkness_ += (targetDark - darkness_) * std::min(1.0f, dt * 1.5f);

    // 5. 夜晚倒數：時間到還沒打倒 Boss 就失敗
    if (!bossDefeated_ && !timeUp_ && elapsed_ >= nightLength_) {
        timeUp_ = true;
        p.hp = 0;
        showBanner("天亮了……沒能守住小鎮");
    }

    updateAmbient(dt);
    fx_.update(dt);
    // 登場演出時鏡頭轉向 Boss，結束後再回到主角
    cam_.follow(intro && boss_ ? boss_->pos : p.pos, map_.pixelW(), map_.pixelH(), intro ? dt * 0.5f : dt);
    cam_.shake = fx_.shakeOffset();

    // 6. 幀尾：統一加入新物件、移除死亡物件
    flushPending();
    sweepDead();
}

void Level::flushPending() {
    moveAll(newEnemies_, enemies_);
    moveAll(newProjectiles_, projectiles_);
    moveAll(newPickups_, pickups_);
}

void Level::sweepDead() {
    eraseDead(enemies_);
    eraseDead(projectiles_);
    eraseDead(pickups_);
}

void Level::spawnEnemy(std::unique_ptr<Enemy> e) {
    if (!e) return;
    e->id = nextEnemyId_++;
    // 難度倍率：所有敵人（出怪檔、包圍波、Boss 召喚、Boss 本身）都從這裡加入，所以只要乘一次。
    // 小偷是獎勵，不變硬
    if (e->kind != EnemyKind::Thief) {
        e->hp *= rule_.enemyHp;
        e->maxHp *= rule_.enemyHp;
        if (e->kind != EnemyKind::Boss) e->speed *= rule_.enemySpeed;
    }
    newEnemies_.push_back(std::move(e));
}

void Level::spawnProjectile(std::unique_ptr<Projectile> p) { newProjectiles_.push_back(std::move(p)); }

void Level::spawnPickup(PickupKind kind, Vec2 pos, int value) {
    Vec2 pop = fromAngle(randf(0, 2 * PI)) * randf(30, 110);
    newPickups_.push_back(std::make_unique<Pickup>(kind, pos, pop, value));
}

// 難度：小怪數量：惡夢 1.3 倍 = 每 10 隻變成 13 隻。小偷、精英怪、包圍波比較特別，維持原本的次數
int Level::copiesOf(const std::string& kind) {
    if (kind == "thief" || kind == "elite" || kind == "ring") return 1;
    return spawnCount_.add(rule_.spawn);
}

void Level::spawnFromWave(const std::string& kind) {
    EnemyKind k;
    if (kind == "wisp") k = EnemyKind::Wisp;
    else if (kind == "bat") k = EnemyKind::Bat;
    else if (kind == "thief") k = EnemyKind::Thief;
    else if (kind == "elite") k = EnemyKind::Elite;
    else if (kind == "archer") k = EnemyKind::Archer;
    else if (kind == "bug") k = EnemyKind::Bug;
    else if (kind == "ring") {
        spawnRing(static_cast<int>(14 * rule_.spawn));
        return;
    } else {
        std::fprintf(stderr, "[Level] 出怪檔中有未知的敵人種類：%s\n", kind.c_str());
        return;
    }
    if (k != EnemyKind::Thief && !canSpawnEnemy()) return;   // 到上限就不生（小偷是獎勵，不受限制）
    // Boss 戰時只生 1/3 的小怪：不然 Boss 會被小怪包住，打不到
    if (boss_ && (bossSpawnSkip_++ % 3) != 0) return;

    auto e = Enemy::create(k, Vec2{});
    e->pos = randomSpawnPoint(e->radius);
    float scale = 1.0f + elapsed_ / (stage_ == 1 ? 320.0f : 240.0f);   // 越晚出現的越硬（第 1 關成長慢一點）
    e->hp *= scale;
    e->maxHp = e->hp;
    e->speed *= randf(0.85f, 1.2f);   // 每隻速度不一樣 → 不會排成整齊的一團，比較像一群活的怪物
    stageHint(k);
    if (k == EnemyKind::Thief)
        showBanner("金幣小偷出現了！", "牠會一直逃跑，20 秒內打倒牠可以拿到大量金幣（跟著金色箭頭追）");
    spawnEnemy(std::move(e));
}

bool Level::canSpawnEnemy() const {
    int n = static_cast<int>(newEnemies_.size());
    for (const auto& e : enemies_)
        if (e->active() && e->kind != EnemyKind::Boss) ++n;
    return n < (boss_ ? bossFightCap() : static_cast<int>(kEnemyCap * rule_.spawn));
}

void Level::spawnRing(int n) {
    if (boss_) return;   // Boss 戰不放包圍波
    const Vec2 c = player_->pos;
    const float r = 430.0f;   // 大約在畫面邊緣，玩家看得到一圈怪物冒出來
    int made = 0;
    for (int i = 0; i < n && canSpawnEnemy(); ++i) {
        Vec2 q = c + fromAngle(i * 2 * PI / n) * r;
        auto e = Enemy::create(EnemyKind::Wisp, q);
        if (map_.circleHitsSolid(q, e->radius)) continue;
        if (q.x < 64 || q.y < 64 || q.x > map_.pixelW() - 64 || q.y > map_.pixelH() - 64) continue;
        e->hp *= 1.0f + elapsed_ / (stage_ == 1 ? 320.0f : 240.0f);
        e->maxHp = e->hp;
        e->speed *= randf(0.9f, 1.1f);
        spawnEnemy(std::move(e));
        ++made;
    }
    if (made > 0 && !ringHintShown_) {
        ringHintShown_ = true;
        showBanner("被包圍了！", "按 Space 衝刺可以穿過怪物（衝刺途中無敵）");
    }
}

void Level::stageHint(EnemyKind k) {
    if (k == EnemyKind::Archer && !seenArcher_) {
        seenArcher_ = true;
        queueHint("骷髏弓手出現了！", "牠會保持距離射箭；舉弓時地上有紅線，看到就橫著閃開");
    }
    if (k == EnemyKind::Bug && !seenBug_) {
        seenBug_ = true;
        queueHint("礦燈蟲出現了！", "靠近後會停下來閃紅光，1 秒後自爆；看到紅圈就離開");
    }
}

void Level::addHazard(Vec2 pos, float delay, float radius, float dmg, HazardLook look) {
    hazards_.push_back(Hazard{pos, delay, radius, dmg, look});
}

void Level::updateHazards(float dt) {
    Player& p = *player_;
    for (auto& h : hazards_) {
        h.t += dt;
        if (h.landed || h.t < h.delay) continue;
        h.landed = true;   // 落地的瞬間判定一次
        if (cam_.visible(h.pos, 100)) game_.audio().playSfx("rock", 0.5f);
        if (dist(h.pos, p.pos) < h.radius + p.radius && !p.invulnerable()) damagePlayer(h.dmg);
        for (auto& e : enemies_)   // 也會砸到小怪（可以引怪過去）
            if (e->active() && e->kind != EnemyKind::Boss && dist(h.pos, e->pos) < h.radius + e->radius)
                e->takeHit(*this, 30.0f, e->pos - h.pos, 160.0f);
        fx_.shake(0.18f);
        bool rock = h.look == HazardLook::Rock;
        fx_.burst(h.pos, rock ? col(150, 130, 115) : col(120, 190, 90), 16, 170, 0.5f, 4);
        fx_.ring(h.pos, 6, h.radius + 10, 0.3f, rock ? col(220, 200, 170) : col(180, 240, 150), 4);
    }
    // 落地 0.6 秒後移除（碎片淡出）；值的容器用 erase-remove 一次刪掉
    hazards_.erase(std::remove_if(hazards_.begin(), hazards_.end(),
                                  [](const Hazard& h) { return h.landed && h.t > h.delay + 0.6f; }),
                   hazards_.end());
}

void Level::updateRockfall(float dt) {
    rockTimer_ -= dt;
    if (rockTimer_ > 0) return;
    rockTimer_ = boss_ ? 1.1f : 0.8f;
    const Vec2 pp = player_->pos;
    int ptx = TileMap::toTile(pp.x), pty = TileMap::toTile(pp.y);
    // 主角站在落石區：一半的機率直接瞄準主角；否則在附近的落石區隨機挑一格
    if (map_.at(ptx, pty) == 'r' && randf(0, 1) < 0.5f) {
        addHazard(pp + Vec2{randf(-30, 30), randf(-30, 30)}, 1.3f, 44, 14, HazardLook::Rock);
        return;
    }
    for (int tries = 0; tries < 25; ++tries) {
        int tx = ptx + randi(-12, 12), ty = pty + randi(-8, 8);
        if (map_.at(tx, ty) != 'r') continue;
        addHazard(TileMap::tileCenter(tx, ty) + Vec2{randf(-10, 10), randf(-10, 10)}, 1.3f, 44, 14, HazardLook::Rock);
        return;
    }
}

void Level::drawHazards(bool groundLayer) const {
    for (const auto& h : hazards_) {
        if (!cam_.visible(h.pos, h.radius + 40)) continue;
        Vec2 s = cam_.toScreen(h.pos);
        bool rock = h.look == HazardLook::Rock;
        if (groundLayer) {
            if (h.landed) {   // 落地後的碎片／斷竹，慢慢淡出
                float a = std::max(0.0f, 1.0f - (h.t - h.delay) / 0.6f);
                for (int i = 0; i < 6; ++i) {
                    Vec2 q = s + fromAngle(i * 1.05f + h.pos.x) * (h.radius * 0.5f);
                    if (rock) al_draw_filled_circle(q.x, q.y, 5, col(110, 95, 85, static_cast<int>(255 * a)));
                    else al_draw_line(q.x - 8, q.y + 3, q.x + 8, q.y - 3, col(110, 170, 80, static_cast<int>(255 * a)), 4);
                }
                continue;
            }
            // 預警圈：外框 + 從中心往外填滿，填滿的瞬間落地
            float k = std::min(1.0f, h.t / h.delay);
            al_draw_filled_circle(s.x, s.y, h.radius, col(255, 50, 30, 45));
            al_draw_filled_circle(s.x, s.y, h.radius * k, col(255, 70, 40, 80));
            al_draw_circle(s.x, s.y, h.radius, col(255, 120, 90, 220), 2.5f);
            continue;
        }
        if (h.landed) continue;
        // 最後 0.35 秒：東西從天上掉下來（越接近落地越大）
        float fall = (h.delay - h.t) / 0.35f;
        if (fall > 1.0f) continue;
        float y = s.y - fall * 420;
        if (rock) {
            float r = h.radius * 0.6f;
            al_draw_filled_circle(s.x, y, r, col(92, 80, 72));
            al_draw_filled_circle(s.x - r * 0.3f, y - r * 0.3f, r * 0.55f, col(130, 115, 100));
            al_draw_circle(s.x, y, r, col(40, 32, 28), 2);
        } else {   // 一束斜斜的竹子
            for (int i = -1; i <= 1; ++i) {
                float x = s.x + i * 10;
                al_draw_line(x - 6, y - 70, x + 6, y + 6, col(70, 130, 60), 8);
                al_draw_line(x - 6, y - 70, x + 6, y + 6, col(130, 200, 100), 3);
                al_draw_line(x - 4, y - 40, x + 4, y - 40, col(40, 80, 40), 2);   // 竹節
            }
        }
    }
}

Vec2 Level::randomSpawnPoint(float r) {

    const Vec2 center = player_->pos;
    for (int tries = 0; tries < 40; ++tries) {
        Vec2 q = center + fromAngle(randf(0, 2 * PI)) * randf(680, 780);   // 畫面外一點點
        if (q.x < 64 || q.y < 64 || q.x > map_.pixelW() - 64 || q.y > map_.pixelH() - 64) continue;
        if (map_.circleHitsSolid(q, r)) continue;
        if (flow_.distance(TileMap::toTile(q.x), TileMap::toTile(q.y)) < 0) continue;   // 走不到玩家的地方不生
        return q;
    }
    for (int tries = 0; tries < 300; ++tries) {   // 備案：地圖上任一個離玩家夠遠的空地
        int tx = randi(2, map_.width() - 3), ty = randi(2, map_.height() - 3);
        if (flow_.distance(tx, ty) > 14) return TileMap::tileCenter(tx, ty);
    }
    return map_.playerStart();
}

void Level::separateEnemies() {
    // 讓敵人不要疊在一起：重疊的兩隻各往反方向推開一半（簡單的 O(n^2)）
    const size_t n = enemies_.size();
    for (size_t i = 0; i < n; ++i) {
        Enemy& a = *enemies_[i];
        if (!a.active() || a.kind == EnemyKind::Boss) continue;
        for (size_t j = i + 1; j < n; ++j) {
            Enemy& b = *enemies_[j];
            if (!b.active() || b.kind == EnemyKind::Boss || a.flying != b.flying) continue;
            Vec2 d = b.pos - a.pos;
            float rr = a.radius + b.radius;
            float d2 = d.lengthSq();
            if (d2 >= rr * rr || d2 < 1e-4f) continue;
            float len = std::sqrt(d2);
            Vec2 push = d / len * ((rr - len) * 0.5f);
            a.moveBy(*this, push * -1.0f);
            b.moveBy(*this, push);
        }
    }
    // Boss 周圍留一圈空間：小怪靠太近就被推開，玩家的子彈才打得到 Boss
    if (boss_ && boss_->active()) {
        for (auto& e : enemies_) {
            if (e.get() == boss_ || !e->active()) continue;
            Vec2 d = e->pos - boss_->pos;
            float minD = boss_->radius + e->radius + 28.0f;
            float len = d.length();
            if (len >= minD) continue;
            Vec2 dir = len > 1e-3f ? d / len : Vec2{1.0f, 0.0f};
            e->moveBy(*this, dir * std::min(minD - len, 6.0f));
        }
    }
}

Enemy* Level::bossTarget() {
    if (boss_ && boss_->active() && !boss_->invulnerable()) return boss_;
    return nullptr;
}

bool Level::bossIntro() const { return boss_ && boss_->introPlaying(); }

void Level::handleContacts() {
    Player& p = *player_;
    if (p.invulnerable()) return;
    for (auto& e : enemies_) {
        if (!e->active() || e->spawning() || e->contactDamage <= 0) continue;
        float rr = e->radius + p.radius - 3;
        if (distSq(e->pos, p.pos) < rr * rr) {
            damagePlayer(e->contactDamage);
            break;   // 受傷後有無敵時間，一幀只算一次
        }
    }
}

void Level::onPlayerRevived() {
    Player& p = *player_;
    showBanner("燈火重燃！", "不滅燈油讓小燈站了起來（這一關不能再復活了）");
    game_.audio().playSfx("revive");
    flashScreen(col(255, 230, 170), 0.6f);
    fx_.burst(p.pos, col(255, 220, 130), 50, 260, 1.0f, 4);
    fx_.shake(0.4f);
    // 把身邊的小怪震開，給玩家喘口氣
    for (auto& e : enemies_) {
        if (!e->active() || e->kind == EnemyKind::Boss) continue;
        if (distSq(e->pos, p.pos) < 240.0f * 240.0f) e->takeHit(*this, 60.0f, e->pos - p.pos, 320.0f);
    }
}

// 攻擊力倍率 = 鐵匠鋪強化
void Level::applyOptions() {
    player_->damageMul = smithBonus(game_.save()).damageMul;
}

void Level::damagePlayer(float dmg) {
    if (game_.options().god) return;   // 無敵模式
    player_->takeDamage(*this, dmg * rule_.damageTaken);
}

// 主角打中敵人：所有武器共用。爆擊：傷害 1.8 倍、數字變成大字、火花更多；打中精英怪或 Boss 再加一點停格
void Level::strike(Enemy& e, float dmg, Vec2 dir, float knock, ALLEGRO_COLOR spark) {
    if (!e.active()) return;
    const bool crit = randf(0, 1) < kCritChance;
    if (crit) dmg *= kCritMul;
    fx_.setCrit(crit);
    e.takeHit(*this, dmg, dir, knock);
    fx_.setCrit(false);
    fx_.sparks(e.pos, dir, spark, crit ? 9 : 3, crit ? 460.0f : 300.0f);
    if (!crit) return;
    fx_.glowRing(e.pos, 4, 34, 0.22f, col(255, 210, 90), 3);
    if ((e.kind == EnemyKind::Boss || e.kind == EnemyKind::Elite) && critStopCd_ <= 0) {
        critStopCd_ = 0.6f;
        hitStop(0.045f);
        fx_.shake(0.12f);
    }
}

// 鳳凰火的爆炸：範圍內的敵人都受傷；exceptId = 直接被打中的那隻，已經扣過血了
void Level::explode(Vec2 p, float radius, float dmg, int exceptId) {
    fx_.glowRing(p, 8, radius, 0.32f, col(255, 130, 40), 5);
    fx_.glowBurst(p, col(255, 110, 30), 14, 260, 0.45f, 5);
    fx_.glowBurst(p, col(255, 210, 90), 6, 140, 0.35f, 3);
    fx_.shake(0.08f);
    game_.audio().playSfx("explode", 0.22f);
    for (auto& e : enemies_) {
        if (!e->active() || e->id == exceptId) continue;
        float rr = radius + e->radius;
        if (distSq(p, e->pos) < rr * rr) strike(*e, dmg, e->pos - p, 120.0f, col(255, 160, 60));
    }
}

// 連鎖閃電：從 from 開始，每次跳到最近、而且還沒電過的敵人
void Level::chainLightning(Enemy& from, float dmg, int jumps) {
    Vec2 at = from.pos;
    std::vector<int> done{from.id};
    for (int j = 0; j < jumps; ++j) {
        Enemy* next = nullptr;
        for (Enemy* e : nearestEnemies(at, 180.0f, jumps + 2)) {   // 電過的最多 jumps 隻，多找 2 隻就夠
            if (std::find(done.begin(), done.end(), e->id) != done.end()) continue;
            next = e;
            break;
        }
        if (!next) break;
        fx_.lightning(at, next->pos, col(110, 170, 255));
        done.push_back(next->id);
        at = next->pos;
        strike(*next, dmg, {}, 0, col(170, 210, 255));
    }
    if (done.size() > 1) game_.audio().playSfx("thunder", 0.35f);
}

std::vector<Enemy*> Level::nearestEnemies(Vec2 p, float maxDist, int n) const {
    std::vector<std::pair<float, Enemy*>> c;
    for (const auto& e : enemies_) {
        if (!e->active()) continue;
        float d = distSq(p, e->pos);
        if (d <= maxDist * maxDist) c.push_back({d, e.get()});
    }
    int k = std::min<int>(n, static_cast<int>(c.size()));
    std::partial_sort(c.begin(), c.begin() + k, c.end(),
                      [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Enemy*> out;
    for (int i = 0; i < k; ++i) out.push_back(c[i].second);
    return out;
}

// ============================================================
//  事件
// ============================================================
void Level::onEnemyKilled(Enemy& e) {
    Player& p = *player_;
    ++kills_;
    p.energy = std::min(Player::kMaxEnergy, p.energy + 2.0f);
    if (!soulHintShown_ && e.kind != EnemyKind::Boss) {   // 第一次打倒怪物：教玩家撿魂珠
        soulHintShown_ = true;
        queueHint("打倒妖靈會掉出藍色魂珠", "靠近就會自動吸過來；集滿最上方的經驗條就能升級");
    }
    auto roll = [this](float chance) { return randf(0, 1) < chance; };

    switch (e.kind) {
    case EnemyKind::Wisp:
        fx_.burst(e.pos, col(120, 255, 230), 4, 120, 0.45f, 3);
        fx_.glowBurst(e.pos, col(90, 200, 220), 9, 170, 0.5f, 3);
        spawnPickup(PickupKind::Soul, e.pos, 1);
        if (roll(0.08f)) spawnPickup(PickupKind::Coin, e.pos);
        if (roll(0.025f)) spawnPickup(PickupKind::MeatBun, e.pos);
        if (roll(0.004f)) spawnPickup(PickupKind::Magnet, e.pos);
        break;
    case EnemyKind::Bat:
        fx_.burst(e.pos, col(150, 110, 190), 5, 110, 0.4f, 3);
        fx_.glowBurst(e.pos, col(160, 90, 230), 6, 150, 0.4f, 2.6f);
        spawnPickup(PickupKind::Soul, e.pos, 1);
        if (roll(0.05f)) spawnPickup(PickupKind::Coin, e.pos);
        break;
    case EnemyKind::Thief:
        fx_.burst(e.pos, col(255, 220, 90), 10, 160, 0.6f, 3);
        fx_.glowBurst(e.pos, col(255, 200, 70), 26, 260, 0.8f, 3);
        for (int i = 0; i < 12; ++i) spawnPickup(PickupKind::Coin, e.pos);
        showBanner("抓到金幣小偷了！", "金幣可以在小鎮的鐵匠鋪買永久強化");
        break;
    case EnemyKind::Elite:
        fx_.burst(e.pos, col(255, 110, 140), 12, 170, 0.6f, 4);
        fx_.glowBurst(e.pos, col(255, 80, 110), 34, 320, 0.8f, 4.5f);
        fx_.glowRing(e.pos, 10, 130, 0.45f, col(255, 100, 120), 6);
        fx_.shake(0.3f);
        spawnPickup(PickupKind::Chest, e.pos);
        spawnPickup(PickupKind::Soul, e.pos, 5);
        spawnPickup(PickupKind::MeatBun, e.pos);
        break;
    case EnemyKind::Archer:
        fx_.burst(e.pos, col(230, 225, 205), 14, 130, 0.5f, 3);   // 骨頭碎片
        spawnPickup(PickupKind::Soul, e.pos, 2);
        if (roll(0.10f)) spawnPickup(PickupKind::Coin, e.pos);
        if (roll(0.03f)) spawnPickup(PickupKind::MeatBun, e.pos);
        break;
    case EnemyKind::Bug:
        fx_.burst(e.pos, col(200, 230, 120), 6, 120, 0.45f, 3);
        fx_.glowBurst(e.pos, col(190, 220, 90), 9, 170, 0.45f, 3);
        spawnPickup(PickupKind::Soul, e.pos, 2);
        if (roll(0.08f)) spawnPickup(PickupKind::Coin, e.pos);
        break;
    case EnemyKind::Boss:
        bossDefeated_ = true;
        boss_ = nullptr;   // 先清掉 observer，物件本身等死亡動畫結束才被移除
        fx_.shake(1.0f);
        fx_.ring(e.pos, 30, 600, 1.2f, col(255, 230, 170), 16);
        fx_.ring(e.pos, 10, 900, 1.8f, col(200, 170, 255), 8);
        fx_.glowRing(e.pos, 20, 520, 1.1f, col(255, 210, 120), 12);
        fx_.glowBurst(e.pos, col(255, 210, 120), 120, 620, 1.6f, 6);
        fx_.sparks(e.pos, {}, col(255, 240, 200), 40, 900);
        fx_.pillar(e.pos, col(255, 220, 150), 80, 2.2f);
        slowMo_ = 1.4f;   // 打倒的瞬間慢動作
        flashScreen(col(255, 250, 235), 0.6f);
        for (int i = 0; i < 30; ++i) spawnPickup(PickupKind::Coin, e.pos);
        for (auto& o : enemies_)
            if (o.get() != &e) o->vanish();   // 天亮了，其他妖靈散去
        for (auto& o : newEnemies_) o->vanish();
        showBanner(std::string(static_cast<Boss&>(e).name()) + "被打倒了！", "天亮了，妖靈們散去");
        game_.audio().playMusic("victory");
        break;
    }
}

void Level::onLanternLit(Lantern& l) {
    ++lit_;
    Player& p = *player_;
    fx_.ring(l.pos, 10, kShelterRadius, 1.0f, col(255, 200, 100), 8);
    fx_.glowRing(l.pos, 10, kShelterRadius, 0.9f, col(255, 170, 70), 6);
    fx_.glowBurst(l.pos + Vec2{0, -16}, col(255, 180, 80), 44, 260, 1.0f, 3.5f);
    fx_.pillar(l.pos, col(255, 170, 70), 38, 1.6f);
    game_.audio().playSfx("lantern");
    // 點燈獎勵：回復 25 HP
    float heal = std::min(25.0f, p.maxHp - p.hp);
    p.hp += heal;
    if (heal >= 1) fx_.number(p.pos - Vec2{0, 30}, static_cast<int>(heal), col(120, 255, 140));

    if (lit_ >= static_cast<int>(lanterns_.size())) {
        onAllLanternsLit();
    } else {
        showBanner("點亮了第 " + std::to_string(lit_) + " 盞燈籠（" + std::to_string(lit_) + "/" +
                       std::to_string(lanterns_.size()) + "）",
                   "站在點亮的燈籠旁邊會慢慢回血");
    }
}

void Level::onAllLanternsLit() {
    if (allLit_) return;
    allLit_ = true;
    // 燈火照亮整個墓園：黑幕散去，光芒把小怪燒掉（不掉落東西），然後 Boss 登場
    flashScreen(col(255, 230, 170), 0.8f);
    fx_.shake(0.7f);
    for (auto& l : lanterns_) fx_.ring(l->pos, 20, 900, 1.6f, col(255, 210, 120), 10);
    for (auto& e : enemies_) {
        if (!e->active() || e->kind == EnemyKind::Boss || e->kind == EnemyKind::Elite) continue;
        if (cam_.visible(e->pos, 40)) fx_.burst(e->pos, col(255, 230, 160), 6, 100, 0.5f, 3);
        e->vanish();
    }
    static const char* rumble[] = {"", "墓地深處傳來了低吼聲", "竹林深處傳來竹子斷裂的聲音", "礦坑深處傳來岩漿翻滾的聲音"};
    showBanner("燈籠全亮了！夜幕散去……", rumble[std::clamp(stage_, 1, 3)]);
    if (!bossSpawned_) bossCountdown_ = 2.0f;
}

void Level::spawnBoss() {
    bossSpawned_ = true;
    // 在主角附近找一塊空地（離主角 300 左右），讓登場演出看得到
    Vec2 at = player_->pos + Vec2{0, -260};
    for (int tries = 0; tries < 40; ++tries) {
        Vec2 q = player_->pos + fromAngle(randf(0, 2 * PI)) * 300.0f;
        if (q.x > 128 && q.y > 128 && q.x < map_.pixelW() - 128 && q.y < map_.pixelH() - 128 && !map_.circleHitsSolid(q, 48) &&
            flow_.distance(TileMap::toTile(q.x), TileMap::toTile(q.y)) >= 0) {   // 要是走得到主角的地方（礦坑有很多牆）
            at = q;
            break;
        }
    }
    if (map_.circleHitsSolid(at, 48)) at = player_->pos;   // 找不到空地：就在主角身上（演出時主角不會受傷）
    auto b = Boss::create(stage_, at);
    boss_ = b.get();   // 物件位址不會因為 unique_ptr 被 move 而改變
    flowX_ = -1;       // 下一幀重算流場（連 Boss 用的加粗流場一起）
    spawnEnemy(std::move(b));
    fx_.shake(0.6f);
    game_.audio().playMusic("boss");
}

void Level::updateShelter(float dt) {
    // 燈火庇護：站在點亮的燈籠附近每秒回 4 HP
    Player& p = *player_;
    sheltered_ = false;
    if (p.dead()) return;
    for (auto& l : lanterns_) {
        if (l->lit() && distSq(l->pos, p.pos) < kShelterRadius * kShelterRadius) sheltered_ = true;
    }
    if (!sheltered_ || p.hp >= p.maxHp) return;
    p.hp = std::min(p.maxHp, p.hp + 4.0f * dt);
    shelterFx_ -= dt;
    if (shelterFx_ <= 0) {   // 往上飄的綠色小光點
        shelterFx_ = 0.15f;
        fx_.emit(p.pos + Vec2{randf(-10, 10), randf(-4, 8)}, {0, -50}, col(130, 255, 150), 0.7f, 2.5f);
    }
    if (!shelterHintShown_) {
        shelterHintShown_ = true;
        showBanner("燈火庇護", "在點亮的燈籠旁邊會持續回血");
    }
}

// 環境光點：每一關不同的氣氛：墓園飄鬼火、竹林有螢火蟲、礦坑飛火星。只在畫面內產生，純裝飾
void Level::updateAmbient(float dt) {
    ambientT_ -= dt;
    if (ambientT_ > 0) return;
    ambientT_ = 0.09f;
    Vec2 q = cam_.pos + Vec2{randf(0, cam_.w), randf(0, cam_.h)};
    switch (stage_) {
    case 1: fx_.emitGlow(q, {randf(-14, 14), randf(-26, -8)}, col(50, 90, 130), 2.6f, 2.2f, 0.1f); break;
    case 2: fx_.emitGlow(q, {randf(-22, 22), randf(-16, 16)}, col(110, 150, 40), 2.4f, 2.0f, 0.1f); break;
    default: fx_.emitGlow(q, {randf(-20, 20), randf(-70, -30)}, col(190, 70, 20), 2.0f, 1.8f, 0.1f); break;
    }
}

void Level::collect(Pickup& pk) {
    Player& p = *player_;
    switch (pk.kind) {
    case PickupKind::Soul:
        addExp(pk.value);
        game_.audio().playSfx("pickup", 0.3f);
        break;
    case PickupKind::Coin:
        p.coins += coinCount_.add(pk.value * rule_.coins);   // 惡夢 2 倍、輕鬆 0.8 倍
        game_.audio().playSfx("coin", 0.4f);
        break;
    case PickupKind::MeatBun:
        p.hp = std::min(p.maxHp, p.hp + 30);
        fx_.number(p.pos - Vec2{0, 24}, 30, col(120, 255, 120));
        break;
    case PickupKind::Magnet:
        for (auto& o : pickups_)
            if (o->kind == PickupKind::Soul) o->attract();
        for (auto& o : newPickups_)
            if (o->kind == PickupKind::Soul) o->attract();
        fx_.ring(p.pos, 10, 400, 0.6f, col(150, 220, 255), 5);
        break;
    case PickupKind::Chest:
        ++pendingLevelUps_;
        fx_.burst(pk.pos, col(255, 220, 120), 30, 180, 0.7f, 3);
        showBanner("打開寶箱：立即升級！");
        game_.audio().playSfx("chest");
        break;
    }
}

void Level::addExp(int v) {
    Player& p = *player_;
    p.exp += v;
    while (p.exp >= p.expToNext()) {
        p.exp -= p.expToNext();
        ++p.level;
        ++pendingLevelUps_;
        // 升級時回復 10% 最大 HP
        float heal = std::min(p.maxHp * 0.1f, p.maxHp - p.hp);
        p.hp += heal;
        if (heal >= 1) fx_.number(p.pos - Vec2{0, 30}, static_cast<int>(heal), col(120, 255, 140));
    }
}

void Level::useUltimate() {
    Player& p = *player_;
    if (p.dead() || p.energy < Player::kMaxEnergy) return;
    p.energy = 0;
    flashScreen(col(255, 240, 200), 0.45f);
    fx_.shake(0.9f);
    slowMo_ = std::max(slowMo_, 0.35f);   // 放招的瞬間稍微變慢，看得清楚
    // 三圈光環一圈追一圈、滿天火星、往四面八方的光束
    fx_.ring(p.pos, 20, 700, 0.7f, col(255, 220, 140), 18);
    fx_.glowRing(p.pos, 10, 760, 0.8f, col(255, 170, 60), 14);
    fx_.glowRing(p.pos, 10, 520, 1.0f, col(255, 90, 40), 9);
    fx_.glowRing(p.pos, 10, 300, 1.2f, col(255, 220, 140), 6);
    for (int i = 0; i < 110; ++i) {   // 從一圈的位置往外噴，中心才不會疊成一團白
        Vec2 d = fromAngle(randf(0, 2 * PI));
        fx_.emitGlow(p.pos + d * randf(30, 70), d * randf(200, 900), col(255, 140, 45), randf(0.6f, 1.2f), randf(3, 6));
    }
    fx_.sparks(p.pos, {}, col(255, 230, 160), 60, 1300);
    for (int i = 0; i < 10; ++i) fx_.lightning(p.pos, p.pos + fromAngle(i * PI / 5 + randf(-0.2f, 0.2f)) * randf(260, 420), col(255, 160, 50), 0.35f);
    fx_.pillar(p.pos, col(255, 200, 100), 70, 1.2f);
    game_.audio().playSfx("ultimate");
    for (auto& e : enemies_) {
        if (!e->active() || !cam_.visible(e->pos, 0)) continue;   // 只影響畫面內
        if (e->kind == EnemyKind::Boss) e->takeHit(*this, e->maxHp * 0.15f, {}, 0);
        else e->takeHit(*this, 99999.0f, e->pos - p.pos, 300.0f);
    }
}

void Level::queueHint(const std::string& text, const std::string& sub) { hints_.push_back({text, sub}); }

void Level::showBanner(const std::string& text, const std::string& sub) {
    banner_ = text;
    bannerSub_ = sub;
    bannerTime_ = sub.empty() ? 3.0f : 4.5f;
}

// ============================================================
//  升級
// ============================================================
int Level::nextLevelOf(UpgradeId id) const {
    const Player& p = *player_;
    if (isWeaponUpgrade(id)) {
        Weapon* w = p.weapon(static_cast<WeaponType>(id));
        return w ? w->level() + 1 : 1;
    }
    if (id == UpgradeId::Heal || isEvolution(id)) return 0;   // 沒有等級的卡片
    return p.passive[static_cast<int>(id) - kWeaponKinds] + 1;
}

// 這把武器現在可以進化嗎？（Lv5、有指定的被動、還沒進化）
bool Level::evolvable(UpgradeId weapon) const {
    const Weapon* w = player_->weapon(static_cast<WeaponType>(weapon));
    if (!w) return false;
    int passive = player_->passive[static_cast<int>(evolutionPassive(weapon)) - kWeaponKinds];
    return canEvolve(w->level(), passive, w->evolved());
}

// 升級三選一：先收集還沒滿級的選項，再用 drawDistinct 隨機抽 n 張，保證不重複。
// 可以進化時，進化卡一定會出現在第一張（好不容易湊齊了，不能再看運氣）
std::vector<UpgradeId> Level::upgradeOptions(int n) {
    std::vector<UpgradeId> pool;
    for (int i = 0; i < kWeaponKinds + kPassiveKinds; ++i) {
        UpgradeId id = static_cast<UpgradeId>(i);
        if (nextLevelOf(id) <= kMaxUpgradeLevel) pool.push_back(id);
    }
    std::vector<UpgradeId> out;
    for (int i = 0; i < kWeaponKinds && static_cast<int>(out.size()) < n; ++i)
        if (evolvable(static_cast<UpgradeId>(i))) out.push_back(evolutionOf(static_cast<UpgradeId>(i)));
    for (UpgradeId id : drawDistinct(pool, n - static_cast<int>(out.size()), rng_)) out.push_back(id);
    if (static_cast<int>(out.size()) < n) out.push_back(UpgradeId::Heal);   // 快全滿級時補一張回血卡
    return out;
}

void Level::applyUpgrade(UpgradeId id) {
    Player& p = *player_;
    if (isEvolution(id)) {
        UpgradeId base = weaponOfEvolution(id);
        if (Weapon* w = p.weapon(static_cast<WeaponType>(base))) w->evolve();
        // 進化的瞬間：慢動作 + 閃光 + 光柱
        slowMo_ = 0.7f;
        flashScreen(col(255, 235, 190), 0.25f);
        fx_.shake(0.5f);
        fx_.pillar(p.pos, col(255, 180, 70), 46, 1.4f);
        fx_.glowRing(p.pos, 10, 320, 0.9f, col(255, 170, 60), 9);
        fx_.glowRing(p.pos, 10, 200, 0.7f, col(255, 90, 60), 6);
        for (int i = 0; i < 48; ++i) {   // 從一圈的位置往外噴，不從中心點噴（全部疊在一起會變成一團白）
            Vec2 d = fromAngle(i * PI / 24);
            fx_.emitGlow(p.pos + d * 36, d * randf(160, 460), col(255, 170, 70), randf(0.6f, 1.2f), 3.5f);
        }
        showBanner(std::string("武器進化：") + upgradeName(id) + "！", upgradeDesc(id, 1));
        game_.audio().playSfx("evolve");
        return;
    }
    if (isWeaponUpgrade(id)) {
        WeaponType t = static_cast<WeaponType>(id);
        if (Weapon* w = p.weapon(t)) w->levelUp();
        else p.weapons.push_back(Weapon::create(t));
    } else {
        switch (id) {
        case UpgradeId::Speed:  ++p.passive[0]; p.speed *= 1.08f; break;
        case UpgradeId::MaxHp:  ++p.passive[1]; p.maxHp += 20; p.hp = std::min(p.maxHp, p.hp + 20); break;
        case UpgradeId::Pickup: ++p.passive[2]; p.pickupRadius *= 1.25f; break;
        case UpgradeId::Light:  ++p.passive[3]; p.lightRadius += 30; break;
        case UpgradeId::Heal:   p.hp = std::min(p.maxHp, p.hp + 50); p.coins += 20; break;
        default: break;
        }
    }
    fx_.glowRing(p.pos, 10, 130, 0.5f, col(110, 200, 255), 5);
    fx_.pillar(p.pos, col(90, 170, 255), 24, 0.7f);
    fx_.glowBurst(p.pos, col(140, 210, 255), 24, 200, 0.7f, 3);
}

LevelStats Level::stats() const {
    LevelStats st{stage_, elapsed_, kills_, player_->coins, player_->level};
    st.difficulty = difficulty_;
    st.lanternsLit = lit_;
    st.lanternsTotal = static_cast<int>(lanterns_.size());
    st.bossHpLeft = boss_ ? std::max(0.0f, boss_->hp / boss_->maxHp) : (bossDefeated_ ? 0.0f : -1.0f);
    return st;
}

void Level::debugLightAll() {
    for (auto& l : lanterns_) l->forceLight(*this);
}

// ============================================================
//  繪製
// ============================================================
void Level::draw(bool debugFlow) {
    const Camera& cam = cam_;
    const Player& p = *player_;

    map_.drawGround(cam);
    // 點亮的燈籠：地上畫出「回血範圍」
    for (auto& l : lanterns_) {
        if (!l->lit() || !cam.visible(l->pos, kShelterRadius)) continue;
        Vec2 s = cam.toScreen(l->pos);
        float pulse = 0.5f + 0.5f * std::sin(elapsed_ * 2.0f);
        al_draw_filled_circle(s.x, s.y, kShelterRadius, col(255, 200, 110, 14));
        al_draw_circle(s.x, s.y, kShelterRadius, col(255, 210, 130, static_cast<int>(50 + 40 * pulse)), 2);
    }
    for (auto& pk : pickups_)
        if (cam.visible(pk->pos, 20)) pk->draw(cam);
    for (auto& e : enemies_)   // Boss 的地面預警（Boss 死了刀痕也要淡出，所以不用 boss_）
        if (e->kind == EnemyKind::Boss) static_cast<const Boss&>(*e).drawTelegraph(cam);
    drawHazards(true);

    // 依 y 座標排序繪製：y 越大（越下面）越晚畫 → 走到墓碑後面會被擋住
    struct Item {
        float y;
        std::function<void()> fn;
    };
    std::vector<Item> items;
    std::vector<std::pair<int, int>> tombs;
    map_.visibleTombstones(cam, tombs);
    for (auto [tx, ty] : tombs)
        items.push_back({(ty + 1) * static_cast<float>(TileMap::kTile) - 4, [this, tx, ty] { map_.drawTombstone(cam_, tx, ty); }});
    for (auto& l : lanterns_) {
        Lantern* lp = l.get();
        items.push_back({lp->pos.y + 14, [this, lp] { lp->draw(cam_); }});
    }
    for (auto& e : enemies_) {
        if (!cam.visible(e->pos, 120)) continue;
        Enemy* ep = e.get();
        items.push_back({ep->pos.y + ep->radius, [this, ep] { ep->draw(cam_); }});
    }
    items.push_back({p.pos.y + 12, [this] { player_->draw(cam_); }});
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.y < b.y; });
    for (auto& it : items) it.fn();

    drawHazards(false);   // 落下中的石頭／竹子、落地後的碎片
    for (auto& w : p.weapons) w->draw(cam, p);
    for (auto& pr : projectiles_) pr->draw(cam);
    fx_.drawParticles(cam);

    // ---- 黑夜光照（燈籠全亮後黑幕變淡）----
    light_.begin(darkness_);
    light_.add(cam.toScreen(p.pos), p.dead() ? p.lightRadius * std::max(0.3f, 1 - p.deathTime) : p.lightRadius, 1.0f);
    for (auto& l : lanterns_) {
        if (l->lit()) light_.add(cam.toScreen(l->pos), 320, 1.0f);
        else light_.add(cam.toScreen(l->pos), 50 + 60 * l->progress(), 0.55f);
    }
    for (auto& pr : projectiles_)
        if (pr->lightRadius() > 0 && cam.visible(pr->pos, 60)) light_.add(cam.toScreen(pr->pos), pr->lightRadius(), 0.6f);
    if (boss_) light_.add(cam.toScreen(boss_->pos), 160, 0.5f, false);
    if (stage_ == 3) {   // 岩漿池自己會發光
        std::vector<std::pair<int, int>> lava;
        map_.visibleTiles(cam, 'V', lava);
        for (size_t i = 0; i < lava.size(); i += 2) {   // 隔一格放一個光源就夠亮了
            auto [tx, ty] = lava[i];
            light_.add(cam.toScreen(TileMap::tileCenter(tx, ty)), 70, 0.45f, false);
        }
    }
    for (auto& h : hazards_)   // 預警圈要在黑暗中看得到
        if (!h.landed) light_.add(cam.toScreen(h.pos), h.radius + 20, 0.5f, false);
    int souls = 0;
    for (auto& pk : pickups_) {
        if (pk->kind == PickupKind::Soul && souls < 30 && cam.visible(pk->pos, 0)) {
            light_.add(cam.toScreen(pk->pos), 14, 0.5f, false);
            ++souls;
        }
    }
    light_.render();
    drawGlowLayer();   // 黑幕上面的發光層：子彈光暈、粒子、閃電、光柱
    if (debugFlow) drawFlowDebug();   // 畫在黑幕上面才看得清楚

    // 黑幕上再疊一層淡淡的怪物身影：遠處、暗處的小怪也看得出形狀（不會只剩兩個小點）
    float sil = std::clamp((darkness_ - 0.30f) / 0.58f, 0.0f, 1.0f) * 0.55f;
    if (sil > 0.02f) {
        for (auto& e : enemies_) {
            if (e->kind == EnemyKind::Boss || !cam.visible(e->pos, 40)) continue;
            if (distSq(e->pos, p.pos) < p.lightRadius * p.lightRadius * 0.4f) continue;   // 主角光圈內本來就看得清楚
            e->drawWith(cam, sil);
        }
    }
    // 黑暗中也看得到的東西：敵人的眼睛、小偷的倒數
    for (auto& e : enemies_)
        if (cam.visible(e->pos, 40)) e->drawGlow(cam);

    drawLanternHints();

    // 主角腳下的小血條：眼睛不用離開主角就知道血量
    if (!p.dead()) {
        Vec2 s = cam.toScreen(p.pos);
        float k = p.hp / p.maxHp;
        ALLEGRO_COLOR c = k > 0.5f ? col(110, 230, 110) : (k > 0.25f ? col(255, 200, 70) : col(255, 70, 60));
        al_draw_filled_rectangle(s.x - 17, s.y + 18, s.x + 17, s.y + 23, col(10, 10, 14, 200));
        al_draw_filled_rectangle(s.x - 16, s.y + 19, s.x - 16 + 32 * k, s.y + 22, c);
        if (sheltered_ && p.hp < p.maxHp)
            draw::text(game_.font(15), col(150, 255, 160), s.x, s.y + 24, ALLEGRO_ALIGN_CENTRE, "+ 回血中");
    }
    fx_.drawNumbers(cam, game_.boldFont(16), game_.boldFont(26), game_.boldFont(36));
    if (!bossIntro()) drawEdgeArrows();
    if (flash_ > 0) {
        al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, draw::fade(flashColor_, 0.8f * flash_ / flashMax_));
    }
}

// 發光層：畫在黑幕上面、用加法混色，所以在黑夜裡會真的亮起來
void Level::drawGlowLayer() {
    fx_.ensureGlowSprite();
    Effects::beginAdditive();
    for (auto& pr : projectiles_)
        if (pr->glowSize() > 0 && cam_.visible(pr->pos, 80)) fx_.halo(cam_.toScreen(pr->pos), pr->glowSize(), pr->glowColor());
    for (auto& w : player_->weapons) w->drawGlow(cam_, *player_, fx_);
    float flicker = 0.9f + 0.1f * std::sin(elapsed_ * 9);
    for (auto& l : lanterns_)   // 點亮的石燈籠：火光微微閃爍
        if (l->lit() && cam_.visible(l->pos, 120)) fx_.halo(cam_.toScreen(l->pos) + Vec2{0, -16}, 95 * flicker, col(110, 62, 20));
    for (auto& pk : pickups_)
        if (pk->kind == PickupKind::Chest && cam_.visible(pk->pos, 60)) fx_.halo(cam_.toScreen(pk->pos), 60 * flicker, col(150, 110, 30));
    Effects::endAdditive();
    fx_.drawGlow(cam_);
}

void Level::drawEdgeArrow(Vec2 world, ALLEGRO_COLOR c, const char* label, bool major) {
    const Vec2 center{Game::kWidth / 2.0f, Game::kHeight / 2.0f};
    Vec2 s = cam_.toScreen(world);
    Vec2 d = (s - center).normalized();
    // 把方向延伸到畫面邊框（左右內縮 40、上方避開 HUD 內縮 150、下方避開技能列 100）
    // 有橫幅時上方再往下讓一點，箭頭文字不會疊在橫幅上
    float top = bannerTime_ > 0 && !banner_.empty() ? 250.0f : 150.0f;
    float tx = d.x != 0 ? (center.x - 40) / std::fabs(d.x) : 1e9f;
    float ty = d.y != 0 ? (center.y - (d.y < 0 ? top : 100.0f)) / std::fabs(d.y) : 1e9f;
    Vec2 a = center + d * std::min(tx, ty);
    Vec2 side{-d.y, d.x};
    if (!major) {   // 次要目標：小小的、淡淡的，不寫字，避免畫面邊緣一堆箭頭搶注意力
        Vec2 tip = a + d * 9, b1 = a - d * 5 + side * 7, b2 = a - d * 5 - side * 7;
        al_draw_filled_triangle(tip.x, tip.y, b1.x, b1.y, b2.x, b2.y, draw::fade(c, 0.45f));
        return;
    }
    float pulse = 0.7f + 0.3f * std::sin(elapsed_ * 6);
    Vec2 tip = a + d * 18, b1 = a - d * 9 + side * 14, b2 = a - d * 9 - side * 14;
    al_draw_filled_triangle(tip.x + 1, tip.y + 2, b1.x + 1, b1.y + 2, b2.x + 1, b2.y + 2, col(0, 0, 0, 120));
    al_draw_filled_triangle(tip.x, tip.y, b1.x, b1.y, b2.x, b2.y, draw::fade(c, pulse));
    int dist = static_cast<int>(::dist(world, player_->pos) / TileMap::kTile);
    std::string txt = std::string(label) + " " + std::to_string(dist) + "m";
    ALLEGRO_FONT* f = game_.boldFont(17);
    // 文字放在箭頭內側，並夾在畫面內（靠左右邊時不會被切掉）
    Vec2 lp = a - d * 38;
    float half = al_get_text_width(f, txt.c_str()) / 2.0f + 6;
    lp.x = std::clamp(lp.x, half + 8, Game::kWidth - half - 8);
    al_draw_filled_rounded_rectangle(lp.x - half, lp.y - 12, lp.x + half, lp.y + 12, 5, 5, col(0, 0, 0, 150));
    draw::text(f, c, lp.x, lp.y - 11, ALLEGRO_ALIGN_CENTRE, txt);
}

void Level::drawEdgeArrows() {
    // 在畫面外的重要目標：畫面邊緣畫箭頭指向它（燈籠橘色、小偷金色、Boss 紅色）
    // 燈籠只強調「最近的那一盞」，其他的畫成小箭頭 → 玩家知道下一步去哪
    const Lantern* nearest = nullptr;
    float best = 1e18f;
    for (auto& l : lanterns_) {
        if (l->lit()) continue;
        float d = distSq(l->pos, player_->pos);
        if (d < best) best = d, nearest = l.get();
    }
    for (auto& l : lanterns_)
        if (!l->lit() && l.get() != nearest && !cam_.visible(l->pos, -20)) drawEdgeArrow(l->pos, col(255, 180, 70), "", false);
    if (nearest && !cam_.visible(nearest->pos, -20)) drawEdgeArrow(nearest->pos, col(255, 190, 80), "最近的燈籠");
    for (auto& e : enemies_)
        if (e->kind == EnemyKind::Thief && e->active() && !cam_.visible(e->pos, -20)) drawEdgeArrow(e->pos, col(255, 225, 90), "小偷");
    if (boss_ && boss_->active() && !cam_.visible(boss_->pos, -20)) drawEdgeArrow(boss_->pos, col(255, 90, 80), "Boss");
}

void Level::drawLanternHints() {
    // 燈籠上方的點燈進度文字：站在光圈內 → 「點燈中 1.8 / 3.0 秒」；離開 → 「點燈暫停（進度保留）」
    ALLEGRO_FONT* f = game_.boldFont(16);
    char buf[64];
    for (auto& l : lanterns_) {
        if (l->lit() || !cam_.visible(l->pos, 0)) continue;
        Vec2 s = cam_.toScreen(l->pos);
        float sec = l->progress() * Lantern::kLightTime;
        if (l->playerNear()) {
            std::snprintf(buf, sizeof buf, "點燈中 %.1f / %.1f 秒", sec, Lantern::kLightTime);
            draw::text(f, col(255, 220, 130), s.x, s.y - 74, ALLEGRO_ALIGN_CENTRE, buf);
        } else if (sec > 0) {
            draw::text(f, col(200, 190, 170), s.x, s.y - 74, ALLEGRO_ALIGN_CENTRE, "點燈暫停（進度保留）");
        } else if (distSq(l->pos, player_->pos) < 320.0f * 320.0f) {
            draw::text(f, col(230, 220, 200), s.x, s.y - 74, ALLEGRO_ALIGN_CENTRE, "站進光圈裡 3 秒點亮");
        }
    }
}

// F2 除錯畫面：把 BFS 算出來的步數畫在每一格上，可以直接看到尋路的結果
void Level::drawFlowDebug() {
    // 顯示 BFS 每一格到玩家的步數（F2 切換）
    ALLEGRO_FONT* f = game_.font(11);
    int x0 = std::max(0, TileMap::toTile(cam_.pos.x)), x1 = std::min(map_.width() - 1, TileMap::toTile(cam_.pos.x + cam_.w));
    int y0 = std::max(0, TileMap::toTile(cam_.pos.y)), y1 = std::min(map_.height() - 1, TileMap::toTile(cam_.pos.y + cam_.h));
    for (int ty = y0; ty <= y1; ++ty) {
        for (int tx = x0; tx <= x1; ++tx) {
            int d = flow_.distance(tx, ty);
            if (d < 0) continue;
            Vec2 s = cam_.toScreen(TileMap::tileCenter(tx, ty));
            int g = std::max(0, 255 - d * 8);
            al_draw_filled_rectangle(s.x - 15, s.y - 15, s.x + 15, s.y + 15, col(g, 80, 255 - g, 50));
            al_draw_text(f, col(255, 255, 255, 200), s.x, s.y - 7, ALLEGRO_ALIGN_CENTRE, std::to_string(d).c_str());
        }
    }
}
