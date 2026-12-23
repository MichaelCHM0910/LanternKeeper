#pragma once
// 標題畫面、主選單、設定、說明
#include "core/Scene.h"
#include "ui/MenuList.h"
#include "ui/SettingsPanel.h"

class TitleScene : public Scene {
public:
    explicit TitleScene(Game& game) : Scene(game) {}
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

private:
    float t_ = 0.0f;
};

class MenuScene : public Scene {
public:
    explicit MenuScene(Game& game);
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

private:
    MenuList menu_;
    float t_ = 0.0f;
};

class SettingsScene : public Scene {
public:
    explicit SettingsScene(Game& game);
    void update(float dt) override;
    void draw() override;

private:
    SettingsPanel panel_;
    float t_ = 0.0f;
};

class AboutScene : public Scene {
public:
    explicit AboutScene(Game& game) : Scene(game) {}
    void update(float dt) override;
    void draw() override;

private:
    float t_ = 0.0f;
};

// 選單共用的夜空背景
void drawNightBackground(float t);
