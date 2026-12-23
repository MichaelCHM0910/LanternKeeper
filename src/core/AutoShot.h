#pragma once
// 開發用：LanternKeeper.exe --autoshot
// 自動按照腳本「按鍵」並在固定時間截圖到 shots/，用來快速檢查畫面（正式遊玩不會用到）。
#include <string>
#include <vector>

class Game;

class AutoShot {
public:
    explicit AutoShot(int scenario) : scenario_(scenario) {}
    void beforeUpdate(Game& game, int frame);   // 依腳本注入按鍵
    bool afterDraw(int frame);                  // 需要截圖就存檔；腳本結束回傳 false

private:
    void scenarioEnd(Game& game, int frame);   // 腳本 2：打倒 Boss → 結算 → 死亡 → Game Over
    void scenarioStages(Game& game, int frame);   // 腳本 3：第 2 關、第 3 關（地圖、新敵人、Boss）
    void scenarioTown(Game& game, int frame);     // 腳本 4：小鎮 → 開場劇情 → 鐵匠鋪 → 告示板 → 第 1 關 → 回小鎮
    void scenarioSettings(Game& game, int frame);   // 腳本 6：設定頁打開無敵、×2 → 小鎮告示板 → 第 1 關
    void scenarioEvolution(Game& game, int frame);   // 腳本 7：告示板切換難度 → 第 1 關一直升級到四把武器都進化 → 大招
    int scenario_;
    std::vector<int> held_;   // 持續按住的鍵
    std::vector<int> tapped_;   // 上一幀「按一下」的鍵：下一幀放開（不然 down() 會一直是 true）
};
