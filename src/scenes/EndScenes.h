#pragma once
// Game Over 畫面、過關結算畫面、結局畫面
#include "core/Scene.h"
#include "ui/DialogueBox.h"
#include "ui/MenuList.h"
#include "world/Level.h"

class GameOverScene : public Scene {
public:
    GameOverScene(Game& game, LevelStats stats, bool timeUp);
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

private:
    LevelStats stats_;
    bool timeUp_;
    MenuList menu_;
    float t_ = 0.0f;
};

class ResultScene : public Scene {
public:
    ResultScene(Game& game, LevelStats stats);
    void update(float dt) override;
    void draw() override;

private:
    LevelStats stats_;
    MenuList menu_;
    float t_ = 0.0f;
};

// 三關都通過後的結局：夜空慢慢變成黎明，先播結局對話（立繪），再一行一行浮現結語
class EndingScene : public Scene {
public:
    explicit EndingScene(Game& game) : Scene(game) {}
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

private:
    float t_ = 0.0f;
    float textT_ = -1.0f;   // 對話結束後才開始計時（< 0 = 對話還沒結束）
    DialogueBox dialogue_;
};

void drawStats(Game& game, const LevelStats& s, float y);
void drawCoinNote(Game& game, const LevelStats& s, float y);
