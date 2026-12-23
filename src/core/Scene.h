#pragma once
// 所有畫面（標題、選單、關卡、結算…）的抽象基底類別
class Game;

class Scene {
public:
    explicit Scene(Game& game) : game_(game) {}
    virtual ~Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    virtual void onEnter() {}
    virtual void update(float dt) = 0;
    virtual void draw() = 0;

protected:
    Game& game_;   // 不擁有：Game 的壽命一定比 Scene 長
};
