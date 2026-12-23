#pragma once
// 關卡場景：持有 Level，管理「遊玩／升級選卡／暫停／死亡／過關」幾個狀態
#include "core/Scene.h"
#include "ui/Hud.h"
#include "ui/LevelUpPanel.h"
#include "ui/MenuList.h"
#include "ui/SettingsPanel.h"

#include <memory>

class Level;
class Input;

class GameScene : public Scene {
public:
    GameScene(Game& game, int stage);
    ~GameScene() override;
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

private:
    enum class State { Playing, LevelUp, Paused, Dying, Victory };
    void setState(State s);
    void handleDebugKeys(const Input& in);
    void updatePause(const Input& in);
    void commitRun(bool cleared);   // 這一關結束：金幣存進存檔、記錄過關（只做一次）

    int stage_;
    std::unique_ptr<Level> level_;   // GameScene 擁有這一關
    bool loadFailed_ = false;
    State state_ = State::Playing;
    float stateTime_ = 0.0f;
    bool leaving_ = false;
    bool committed_ = false;
    bool debugFlow_ = false;
    bool showDebugHelp_ = false;
    LevelUpPanel panel_;
    MenuList pauseMenu_;
    SettingsPanel settings_;          // 暫停選單裡的「設定」
    bool settingsOpen_ = false;
    Hud hud_;
};
