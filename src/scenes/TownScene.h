#pragma once
// 小鎮：關卡之間回來的地方。可以自由走動、跟 NPC 說話、到鐵匠鋪買永久強化、在告示板選關。
// 狀態（FSM）：Walk 走路 → Dialogue 劇情對話 / Shop 鐵匠鋪 / Board 告示板選關 / Menu 暫停選單
#include "core/Camera.h"
#include "core/Scene.h"
#include "entities/Player.h"
#include "ui/DialogueBox.h"
#include "ui/MenuList.h"
#include "ui/SettingsPanel.h"
#include "world/Lighting.h"
#include "world/TileMap.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class Npc;
class Input;

class TownScene : public Scene {
public:
    explicit TownScene(Game& game);
    ~TownScene() override;
    void onEnter() override;
    void update(float dt) override;
    void draw() override;

    // ---- 給 NPC 呼叫 ----
    Game& game() { return game_; }
    // 播一段劇情；播完（或按 ESC 略過）後記錄「看過了」並執行 then
    void playDialogue(const std::string& id, std::function<void()> then = {});
    void openShop();
    void openBoard();
    void showBanner(const std::string& text, const std::string& sub, float seconds = 4.0f);
    void giveCoins(int n, const std::string& message);   // 村民謝禮、木桶裡的金幣：加錢、存檔、音效、橫幅

private:
    enum class Mode { Walk, Dialogue, Shop, Board, Menu };
    // 房子：地圖上連在一起的 H 用 BFS 找出範圍，再依旁邊的 NPC 決定畫成哪一種
    struct Building {
        enum class Style { Chief, Smithy, House, Shrine };
        int x0, y0, x1, y1;   // 地基範圍（格子座標，含兩端）
        Style style;
    };

    void findBuildings();
    void addTownsfolk();
    void updateWalk(float dt, const Input& in);
    void updateShop(const Input& in);
    void updateBoard(const Input& in);
    void updateMenu(const Input& in);
    void startStage(int stage);
    std::string currentGoal() const;

    void drawWorld();
    void drawBuilding(const Building& b) const;
    void drawLamp(Vec2 world) const;
    void drawHud();
    void drawShop();
    void drawBoard();

    TileMap map_;
    bool loadFailed_ = false;
    Camera cam_;
    Lighting light_;
    Player player_;
    std::vector<std::unique_ptr<Npc>> npcs_;   // 小鎮擁有 NPC
    std::vector<Building> buildings_;
    Npc* near_ = nullptr;                      // observer：目前站在旁邊的 NPC（每幀重新找）

    Mode mode_ = Mode::Walk;
    DialogueBox dialogue_;
    std::string dialogueId_;
    std::function<void()> afterDialogue_;
    int shopIndex_ = 0;
    std::string shopMsg_;
    bool shopMsgOk_ = true;
    float shopMsgTime_ = 0.0f;
    float shopFlash_ = 0.0f;
    int boardIndex_ = 0;
    MenuList menu_;
    SettingsPanel settings_;   // 暫停選單裡的「設定」
    bool settingsOpen_ = false;
    std::string banner_, bannerSub_;
    float bannerTime_ = 0.0f;
    float t_ = 0.0f;
    bool leaving_ = false;
};
