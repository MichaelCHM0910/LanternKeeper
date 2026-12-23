#include "scenes/GameScene.h"

#include "core/Game.h"
#include "scenes/EndScenes.h"
#include "scenes/MenuScenes.h"
#include "scenes/TownScene.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <string>

using draw::col;

GameScene::GameScene(Game& game, int stage)
    : Scene(game), stage_(stage), pauseMenu_({"繼續", "設定", "重新開始", "回小鎮", "回主選單"}, Game::kWidth / 2.0f, 240),
      settings_(game, false, 50) {
    level_ = std::make_unique<Level>(game, stage);
    loadFailed_ = !level_->load();
}

GameScene::~GameScene() = default;   // Level 在這裡才是完整型別，unique_ptr 才能正確 delete

// 每一夜有自己的音樂：stage1 墓園、stage2 竹林、stage3 廢礦坑（tools/gen_audio.py 產生）
void GameScene::onEnter() { game_.audio().playMusic("stage" + std::to_string(stage_)); }

void GameScene::commitRun(bool cleared) {
    if (committed_) return;
    committed_ = true;
    SaveData& save = game_.save();
    save.coins += level_->stats().coins;   // 不管輸贏，撿到的金幣都帶回小鎮
    if (cleared) {
        save.cleared = std::max(save.cleared, stage_);
        int& best = save.best[std::clamp(stage_, 1, 3) - 1];   // 這一夜通過過的最高難度
        best = std::max(best, static_cast<int>(level_->stats().difficulty) + 1);
    }
    game_.writeSave();
}

void GameScene::setState(State s) {
    state_ = s;
    stateTime_ = 0;
}

void GameScene::update(float dt) {
    Input& in = game_.input();
    if (loadFailed_) {
        if (in.anyKeyPressed()) game_.scenes().request(std::make_unique<MenuScene>(game_));
        return;
    }
    stateTime_ += dt;
    static const Input kNoInput;   // 死亡演出時不讓玩家操作

    switch (state_) {
    case State::Playing:
        if (in.pressed(ALLEGRO_KEY_ESCAPE)) {
            setState(State::Paused);
            pauseMenu_.setIndex(0);
            settingsOpen_ = false;
            game_.audio().pauseMusic(true);
            return;
        }
        handleDebugKeys(in);
        level_->update(dt, in);
        if (level_->player().dead()) {
            setState(State::Dying);
        } else if (level_->bossDefeated()) {
            setState(State::Victory);
        } else if (level_->pendingLevelUps() > 0) {
            std::vector<UpgradeId> opts = level_->upgradeOptions(3);
            std::vector<int> lv;
            for (UpgradeId id : opts) lv.push_back(level_->nextLevelOf(id));
            panel_.open(opts, lv);
            setState(State::LevelUp);
            game_.audio().playSfx("levelup");
        }
        break;

    case State::LevelUp: {
        int pick = panel_.update(dt, in);
        if (pick >= 0) {
            level_->applyUpgrade(panel_.option(pick));
            level_->consumeLevelUp();
            setState(State::Playing);   // 如果還有待升級，下一幀會再跳出來
        }
        break;
    }

    case State::Paused:
        updatePause(in);
        break;

    case State::Dying:
        level_->update(dt, kNoInput);
        if (stateTime_ > 2.4f && !leaving_) {
            leaving_ = true;
            commitRun(false);
            game_.scenes().request(std::make_unique<GameOverScene>(game_, level_->stats(), level_->timeUp()));
        }
        break;

    case State::Victory:
        level_->update(dt, in);
        if (stateTime_ > 4.0f && !leaving_) {
            leaving_ = true;
            commitRun(true);
            game_.scenes().request(std::make_unique<ResultScene>(game_, level_->stats()));
        }
        break;
    }
}

// 除錯鍵：F2 顯示 BFS、F6 無敵、F8 跳關、F9 加速…，測試時可以快速跳到想看的地方
void GameScene::handleDebugKeys(const Input& in) {
    // 除錯鍵：錄影和測試時使用（F1 顯示說明）
    if (in.pressed(ALLEGRO_KEY_F1)) showDebugHelp_ = !showDebugHelp_;
    if (in.pressed(ALLEGRO_KEY_F2)) debugFlow_ = !debugFlow_;
    if (in.pressed(ALLEGRO_KEY_F3)) level_->debugLevelUp();
    if (in.pressed(ALLEGRO_KEY_F4)) level_->debugLightAll();
    if (in.pressed(ALLEGRO_KEY_F5)) level_->debugFillEnergy();
    if (in.pressed(ALLEGRO_KEY_F6)) game_.options().god = !game_.options().god;
    if (in.pressed(ALLEGRO_KEY_F7)) level_->debugSkipTime(60);
    if (in.pressed(ALLEGRO_KEY_F9)) game_.options().cycleSpeed(1);
    if (in.pressed(ALLEGRO_KEY_F8) && !leaving_) {   // 直接過關（測試第 2、3 關、結局用）
        leaving_ = true;
        commitRun(true);
        game_.scenes().request(std::make_unique<ResultScene>(game_, level_->stats()));
    }
}

void GameScene::updatePause(const Input& in) {
    if (settingsOpen_) {   // 設定面板開著：ESC／返回 → 回到暫停選單
        if (settings_.update(in)) {
            settingsOpen_ = false;
        }
        return;
    }
    int pick = pauseMenu_.update(in, &game_.audio());
    if (in.pressed(ALLEGRO_KEY_ESCAPE)) pick = 0;
    switch (pick) {
    case 0:
        setState(State::Playing);
        game_.audio().pauseMusic(false);
        break;
    case 1:
        settingsOpen_ = true;
        settings_.open();
        break;
    case 2:
        game_.scenes().request(std::make_unique<GameScene>(game_, stage_));
        break;
    case 3:   // 中途放棄：這一關撿到的金幣不會帶回去
        game_.scenes().request(std::make_unique<TownScene>(game_));
        break;
    case 4:
        game_.scenes().request(std::make_unique<MenuScene>(game_));
        break;
    default:
        break;
    }
}

void GameScene::draw() {
    const float W = Game::kWidth, H = Game::kHeight;
    if (loadFailed_) {
        draw::text(game_.font(26), col(255, 120, 120), W / 2, H / 2 - 30, ALLEGRO_ALIGN_CENTRE,
                   "讀取關卡失敗：請確認 assets/maps/stage" + std::to_string(stage_) + ".txt 存在");
        draw::text(game_.font(20), col(220, 220, 220), W / 2, H / 2 + 20, ALLEGRO_ALIGN_CENTRE, "按任意鍵回主選單");
        return;
    }
    level_->draw(debugFlow_);
    if (state_ != State::Dying && state_ != State::Paused) hud_.draw(game_, *level_);

    switch (state_) {
    case State::LevelUp:
        panel_.draw(game_);
        break;
    case State::Paused:
        al_draw_filled_rectangle(0, 0, W, H, col(0, 0, 10, 160));
        if (settingsOpen_) {
            settings_.draw(true);
            break;
        }
        draw::text(game_.font(48), col(255, 215, 140), W / 2, 140, ALLEGRO_ALIGN_CENTRE, "暫停");
        draw::text(game_.font(18), col(190, 190, 200), W / 2, 540, ALLEGRO_ALIGN_CENTRE, "中途回小鎮或主選單：這一關撿到的金幣不會帶回去");
        pauseMenu_.draw(game_.font(28));
        break;
    case State::Dying: {
        float k = std::min(1.0f, stateTime_ / 2.0f);
        al_draw_filled_rectangle(0, 0, W, H, col(40, 0, 0, static_cast<int>(170 * k)));
        draw::text(game_.font(56), draw::fade(col(255, 200, 190), k), W / 2, H / 2 - 50, ALLEGRO_ALIGN_CENTRE,
                   level_->timeUp() ? "天亮了……" : "小燈倒下了……");
        break;
    }
    case State::Victory: {
        float k = std::min(1.0f, stateTime_ / 3.0f);
        al_draw_filled_rectangle(0, 0, W, H, col(255, 230, 190, static_cast<int>(120 * k)));
        draw::text(game_.font(56), draw::fade(col(255, 250, 230), k), W / 2, H / 2 - 50, ALLEGRO_ALIGN_CENTRE, "黎明到來");
        break;
    }
    default:
        break;
    }

    ALLEGRO_FONT* f = game_.font(14);
    if (showDebugHelp_) {
        draw::panel(W - 290, 90, W - 14, 268 + 69, 200);
        static const char* help[] = {"F1 隱藏除錯說明", "F2 顯示 BFS 流場", "F3 立即升級", "F4 點亮全部燈籠",
                                     "F5 能量集滿", "F6 無敵模式", "F7 時間快轉 60 秒", "F8 直接過關（測試用）", "F9 切換遊戲速度", "F11 全螢幕"};
        float y = 100;
        for (const char* s : help) {
            draw::text(f, col(220, 230, 255), W - 276, y, 0, s);
            y += 23;
        }
    } else if (state_ == State::Playing) {
        draw::text(f, col(150, 150, 160, 150), W - 16, H - 22, ALLEGRO_ALIGN_RIGHT, "F1 除錯說明");
    }
    // 右上角標示目前開了哪些輔助選項
    const PlayOptions& o = game_.options();
    std::string tag;
    if (o.god) tag += "無敵模式  ";
    if (o.speedStep > 0) tag += "加速 " + o.speedLabel();
    if (!tag.empty()) draw::text(f, col(255, 120, 120), W - 16, 82, ALLEGRO_ALIGN_RIGHT, tag);
}
