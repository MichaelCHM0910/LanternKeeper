#pragma once
// 升級時的「三選一」卡片（翻牌動畫）。選擇：滑鼠點擊、按 1/2/3、或方向鍵 + Enter
#include "logic/Upgrades.h"

#include <vector>

class Game;
class Input;

class LevelUpPanel {
public:
    // nextLevels[i]：選了第 i 張後會變成幾級（0 = 補血卡）
    void open(std::vector<UpgradeId> options, std::vector<int> nextLevels);
    int update(float dt, const Input& in);   // 回傳選到的索引，還沒選回傳 -1
    void draw(Game& game) const;
    UpgradeId option(int i) const { return options_[i]; }

private:
    float cardX(int i) const;
    std::vector<UpgradeId> options_;
    std::vector<int> nextLevels_;
    float t_ = 0.0f;
    int hover_ = 0;
};
